#![no_std]
use core::sync::atomic::{AtomicBool, Ordering};
use mhgu_sdk::{monster::{MonsterKind, context::MonsterContext, species::{self, SpeciesDefinition, SpeciesManager, SpeciesIcon, ResourceSource}, projectile}, stage};
mod native_hooks;
mod resources;
mod rewards;
mod names;
const KIND: MonsterKind = MonsterKind(0x225);
unsafe extern "C" {
    static mut g_main_base: u32;
    fn lc_projectile_before(manager: u32);
    fn lc_projectile_after(manager: u32);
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
    if !projectile::register(&projectile::Provider {
        species: KIND,
        before: projectile_before,
        after: projectile_after,
    }) {
        forge::log::prelude::error!("lucent projectile service unavailable");
        return;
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
extern "C" fn projectile_before(manager: u32) {
    unsafe { lc_projectile_before(manager) }
}

extern "C" fn projectile_after(manager: u32) {
    unsafe { lc_projectile_after(manager) }
}

#[unsafe(no_mangle)]
unsafe extern "C" fn lc_projectile_submit(owner: u32, sweeps: *const projectile::Sweep, count: usize) -> i32 {
    let sweeps = unsafe { core::slice::from_raw_parts(sweeps, count) };
    i32::from(unsafe { projectile::submit(owner, sweeps) })
}

#[unsafe(no_mangle)]
extern "C" fn lc_projectile_result(owner: u32, id: u32, generation: u32) -> i32 {
    projectile::result(owner, id, generation).map_or(-1, i32::from)
}

#[unsafe(no_mangle)]
extern "C" fn lc_projectile_release(owner: u32) -> i32 {
    i32::from(projectile::release(owner))
}

#[allow(clippy::not_unsafe_ptr_arg_deref)]
#[forge::entry]
fn start() {
    forge::log::prelude::info!(concat!("LUCENT_SRC_", env!("LUCENT_SOURCE_FINGERPRINT"), "_END"));
    unsafe { g_main_base=forge::mem::text_addr(); }
    stage::when_ready(bind_stage);
    species::when_ready(bind);
}
