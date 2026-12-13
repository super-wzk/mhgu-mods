#![no_std]
use core::sync::atomic::{AtomicBool, Ordering};
use mhgu_sdk::{monster::{MonsterKind, context::MonsterContext, species::{self, MonsterBase, SpeciesDefinition, SpeciesManager, SpeciesIcon, ResourceSource}}};
mod native_hooks;
mod resources;
mod rewards;
mod names;
const KIND: MonsterKind = MonsterKind(0x10b);
const HOST: MonsterKind = MonsterKind(0x0b);
unsafe extern "C" {
    static mut g_main_base: u32;
    fn oroshi_created(actor: u32, stamp: u32, slot: i32) -> bool;
}
extern "C" fn created(ctx: &mut MonsterContext<'_>) {
    if ctx.kind() != KIND || ctx.base_kind() != 11 || ctx.sub_kind() != 1 {
        forge::log::prelude::error!("Oroshi: rejected actor identity");
        return;
    }
    let actor = ctx.actor_address();
    if !unsafe { native_hooks::bind_actor(actor) } {
        return;
    }
    let slot = ctx.roster_slot().map_or(-1, |i| i as i32);
    let id = ctx.spawn();
    let key = u32::from(id.set_id) | (u32::from(id.revision) << 16);
    if !unsafe { oroshi_created(actor, key, slot) } {
        forge::log::prelude::error!("Oroshi: actor capacity exhausted");
    }
}
static REGISTERED: AtomicBool = AtomicBool::new(false);
extern "C" fn bind() {
    if REGISTERED.load(Ordering::Acquire) { return; }
    let Some(manager)=SpeciesManager::current() else { return; };
    let definition=SpeciesDefinition {
        id: KIND,
        base: MonsterBase::Native(HOST),
        resources: ResourceSource::Native { base: HOST, overrides: resources::RESOURCES },
        name: names::NAME,
        icon: SpeciesIcon::Texture { code:6007, path:c"GUI\\oroshi\\species\\em011_01" },
        on_create: Some(created),
        hunter_rank_points: None,
        alerts_hunters: None,
    };
    if let Err(error)=manager.register(&definition) {
        forge::log::prelude::error!("oroshi species: {error:?}"); return;
    }
    if rewards::register() != 0 {
        forge::log::prelude::error!("oroshi part rewards unavailable"); return;
    }
    forge::log::prelude::info!("Oroshi 010B registered as Native Kirin, binding five GU entries on creation");
    REGISTERED.store(true,Ordering::Release);
}
#[allow(clippy::not_unsafe_ptr_arg_deref)]
#[forge::entry]
fn start() {
    forge::log::prelude::info!(concat!("OROSHI_SRC_", env!("OROSHI_SOURCE_FINGERPRINT"), "_END"));
    unsafe { g_main_base=forge::mem::text_addr(); }
    species::when_ready(bind);
}

#[unsafe(no_mangle)] extern "C" fn oroshi_sinf(x:f32)->f32 {libm::sinf(x)}
#[unsafe(no_mangle)] extern "C" fn oroshi_cosf(x:f32)->f32 {libm::cosf(x)}
