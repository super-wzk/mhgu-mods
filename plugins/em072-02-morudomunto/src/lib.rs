#![no_std]
use core::sync::atomic::{AtomicBool, Ordering};
use mhgu_sdk::{monster::{MonsterKind, context::MonsterContext, species::{self, SpeciesDefinition, SpeciesManager, SpeciesIcon, ResourceSource}}};
mod native_hooks;
mod spikes;
mod resources;
mod rewards;
mod names;
const KIND: MonsterKind = MonsterKind(0x248);
unsafe extern "C" {
    static mut g_main_base: u32;
    fn moru_created(actor:u32);
}
extern "C" fn created(ctx: &mut MonsterContext<'_>) {
    forge::log::prelude::info!("Moru spawn {:x}",ctx.kind().0);
    if ctx.kind()==KIND && ctx.sub_kind()==2 {
        spikes::bind();
        let actor = ctx.actor_address();
        unsafe {
            moru_created(if native_hooks::bind_private(actor) { actor } else { 0 });
        }
    }
}
static REGISTERED: AtomicBool = AtomicBool::new(false);
extern "C" fn bind() {
    if REGISTERED.load(Ordering::Acquire) { return; }
    let Some(manager)=SpeciesManager::current() else { return; };
    let definition=SpeciesDefinition {
        resources: ResourceSource::Native { base: MonsterKind(0x48), overrides: resources::RESOURCES },
        name: names::NAME,
        icon: SpeciesIcon::Texture { code:6006, path:c"GUI\\moru\\species\\em072_02" },
        on_create: Some(created),
        ..SpeciesDefinition::variant_of(KIND,MonsterKind(0x48))
    };
    if let Err(error)=manager.register(&definition) {
        forge::log::prelude::error!("moru species: {error:?}"); return;
    }
    if rewards::register() != 0 {
        forge::log::prelude::error!("moru capture/part rewards unavailable"); return;
    }
    if !native_hooks::install() {
        forge::log::prelude::error!("Moru native callbacks unavailable");return;
    }
    forge::log::prelude::info!("Moru 0248 ready, 16 GU hooks, 8 private slots");
    REGISTERED.store(true,Ordering::Release);
}
#[allow(clippy::not_unsafe_ptr_arg_deref)]
#[forge::entry]
fn start() {
    forge::log::prelude::info!(concat!("MORU_SRC_", env!("MORU_SOURCE_FINGERPRINT"), "_END"));
    unsafe { g_main_base=forge::mem::text_addr(); }
    species::when_ready(bind);
}

#[unsafe(no_mangle)] extern "C" fn moru_sinf(x:f32)->f32 {libm::sinf(x)}
#[unsafe(no_mangle)] extern "C" fn moru_cosf(x:f32)->f32 {libm::cosf(x)}
#[unsafe(no_mangle)] extern "C" fn moru_atan2f(y:f32,x:f32)->f32 {libm::atan2f(y,x)}
#[unsafe(no_mangle)] extern "C" fn moru_floorf(x:f32)->f32 {libm::floorf(x)}

