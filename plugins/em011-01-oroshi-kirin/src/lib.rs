#![no_std]
use core::sync::atomic::{AtomicBool, Ordering};
use mhgu_sdk::{monster::{MonsterKind, context::MonsterContext, species::{self, SpeciesDefinition, SpeciesManager, SpeciesIcon, ResourceSource}}};
mod native_hooks;
mod resources;
mod rewards;
mod names;
const KIND: MonsterKind = MonsterKind(0x10b);
unsafe extern "C" {
    static mut g_main_base: u32;
    fn oroshi_created(actor:u32);
    fn oroshi_retired(actor:u32);
}
extern "C" fn created(ctx: &mut MonsterContext<'_>) {
    forge::log::prelude::info!("Oroshi spawn {:x}",ctx.kind().0);
    if ctx.kind()==KIND && ctx.sub_kind()==1 {
        unsafe { oroshi_created(ctx.actor_address()) };
    }
}
static REGISTERED: AtomicBool = AtomicBool::new(false);
extern "C" fn bind() {
    if REGISTERED.load(Ordering::Acquire) { return; }
    let Some(manager)=SpeciesManager::current() else { return; };
    let definition=SpeciesDefinition {
        resources: ResourceSource::Native { base: MonsterKind(0x0b), overrides: resources::RESOURCES },
        name: names::NAME,
        icon: SpeciesIcon::Texture { code:6007, path:c"GUI\\oroshi\\species\\em011_01" },
        on_create: Some(created),
        ..SpeciesDefinition::variant_of(KIND,MonsterKind(0x0b))
    };
    if let Err(error)=manager.register(&definition) {
        forge::log::prelude::error!("oroshi species: {error:?}"); return;
    }
    if rewards::register() != 0 {
        forge::log::prelude::error!("oroshi part rewards unavailable"); return;
    }
    if !unsafe { species::observe_retirement(KIND,oroshi_retired) } || !native_hooks::install() {
        forge::log::prelude::error!("Oroshi native callbacks unavailable");return;
    }
    forge::log::prelude::info!("Oroshi 010B ready, 9 native callbacks");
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
