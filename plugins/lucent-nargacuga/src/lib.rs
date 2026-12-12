#![no_std]

extern crate alloc;
use core::sync::atomic::{AtomicBool, Ordering};
use mhgu_sdk::{monster::{MonsterKind, context::MonsterContext, species::{self, SpeciesDefinition, SpeciesManager, SpeciesIcon, ResourceSource}, world::{WorldCapsuleSweep, WorldShellAttack}}, stage};
mod effects;
mod native_hooks;
mod resources;
mod rewards;
mod names;
const KIND: MonsterKind = MonsterKind(0x225);
unsafe extern "C" {
    static mut g_main_base: u32;
    fn lc_part_scale(scale: &mut f32);
}

extern "C" fn part_scale(ctx: &MonsterContext<'_>, mut native: f32) -> f32 {
    if ctx.sub_kind() == 2 {
        unsafe { lc_part_scale(&mut native) };
    }
    native
}
/// GU 6FB14 initializes +B5F0 packed and +B5F5 sub-kind. Read them; do not
/// fabricate the native constructor's variant state or compare wrapped vtables.
#[unsafe(no_mangle)]
extern "C" fn lc_sdk_scope(actor: u32) -> i32 {
    let Some(ctx) = (unsafe { MonsterContext::from_raw(actor) }) else { return 0; };
    i32::from(ctx.kind() == KIND && ctx.sub_kind() == 2)
}
extern "C" fn created(ctx: &mut MonsterContext<'_>) {
    if ctx.kind()!=KIND || ctx.sub_kind()!=2 {
        forge::log::prelude::error!("lucent: native initialization identity mismatch");
    }
}
static REGISTERED: AtomicBool = AtomicBool::new(false);
extern "C" fn bind() {
    if REGISTERED.load(Ordering::Acquire) { return; }
    let Some(manager)=SpeciesManager::current() else { return; };
    let definition=SpeciesDefinition {
        resources: ResourceSource::Native { base: MonsterKind(0x25), overrides: resources::RESOURCES },
        name: names::NAME,
        icon: SpeciesIcon::Texture { code:6000, path:c"GUI\\lucent\\species\\em037_02" },
        on_create: Some(created),
        ..SpeciesDefinition::variant_of(KIND,MonsterKind(0x25))
    };
    if let Err(error)=manager.register(&definition) {
        forge::log::prelude::error!("lucent species: {error:?}"); return;
    }
    if rewards::register() != 0 {
        forge::log::prelude::error!("lucent capture/part rewards unavailable"); return;
    }
    if !mhgu_sdk::monster::ailments::register_part_scale(KIND, part_scale) {
        forge::log::prelude::error!("lucent: SDK part scale registration unavailable");
    }
    if !native_hooks::install() { return; }
    REGISTERED.store(true,Ordering::Release);
}
extern "C" fn bind_stage() {
    if let Some(manager)=stage::StageManager::current() {
        let mut names=[Some(c"Tower (Night)");9]; names[7]=Some(c"古塔（夜晚）");names[8]=Some(c"古塔（夜晚）");
        if let Err(error)=manager.register(stage::MapId(60),2,names) {
            forge::log::prelude::error!("lucent tower: {error:?}");
            return;
        }
    }
}
// Each native spike retains one SDK attack ID across collision passes.
#[unsafe(no_mangle)]
unsafe extern "C" fn lc_world_attack_spawn(owner: u32, hts: u32, row: &[u8; 56]) -> u32 {
    let Some(ctx) = (unsafe { MonsterContext::from_raw(owner) }) else { return 0; };
    let attack = WorldShellAttack {
        row: *row,
        hts,
        group: 0,
        targets: 31,
        monster_reaction: 2, // MT023 applies only to the monster receiver.
    };
    unsafe { ctx.spawn_world_shell_attack(&attack) }.unwrap_or(0)
}

#[unsafe(no_mangle)]
unsafe extern "C" fn lc_world_attack_sweep(owner: u32, id: u32, sweep: &WorldCapsuleSweep) -> i32 {
    let Some(ctx) = (unsafe { MonsterContext::from_raw(owner) }) else { return 0; };
    i32::from(ctx.sweep_world_attack(id, sweep))
}

#[unsafe(no_mangle)]
unsafe extern "C" fn lc_world_attack_contact(owner: u32, id: u32) -> i32 {
    unsafe { MonsterContext::from_raw(owner) }
        .and_then(|ctx| ctx.world_attack_contact(id))
        .map_or(-1, i32::from)
}

#[unsafe(no_mangle)]
unsafe extern "C" fn lc_world_attack_cancel(owner: u32, id: u32) {
    if let Some(mut ctx) = unsafe { MonsterContext::from_raw(owner) } {
        ctx.cancel_world_attack(id);
    }
}

#[allow(clippy::not_unsafe_ptr_arg_deref)]
#[forge::entry]
fn start() {
    forge::log::prelude::info!(concat!("LUCENT_SRC_", env!("LUCENT_SOURCE_FINGERPRINT"), "_END"));
    unsafe { g_main_base=forge::mem::text_addr(); }
    stage::when_ready(bind_stage);
    species::when_ready(bind);
}
