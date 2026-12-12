#![no_std]
use core::sync::atomic::{AtomicBool, Ordering};
use mhgu_sdk::{monster::{MonsterKind, context::MonsterContext, species::{self, SpeciesDefinition, SpeciesManager, SpeciesIcon, ResourceSource}}, stage};
mod native_hooks;
mod resources;
mod rewards;
mod names;
const KIND: MonsterKind = MonsterKind(0x220);
unsafe extern "C" {
    static mut g_main_base: u32;
    fn mt_created(actor:u32);
}
#[unsafe(no_mangle)]
extern "C" fn mt_note(event:u32, a:u32, b:u32, c:u32, d:u32) {
    match event {
        0 => forge::log::prelude::info!("Molten spawn id={a:x} variant={b} actor={c:x}"),
        1 => forge::log::prelude::info!("Molten act={a}:{b} phase={c} motion={d:x}"),
        2 => forge::log::prelude::info!("Molten rock motion={a:x} terrain={b} private={c} posted={d}"),
        3 => forge::log::prelude::info!("Molten shell family={a:x} kind={b} init={c}"),
        4 => forge::log::prelude::info!("Molten patrol map={a} area={b} emc={c}/{d}"),
        5 => forge::log::prelude::info!("Molten area_act row={a} donor=27 count={b} bound={c} move1={d}"),
        6 => forge::log::prelude::info!("Molten patrol route={a} point={b} mode={c} alert={d}"),
        7 => forge::log::prelude::info!("Lucent area_act row={a} donor=31 count={b} bound={c} move1={d}"),
        _ => (),
    }
}
extern "C" fn created(ctx: &mut MonsterContext<'_>) {
    mt_note(0,ctx.kind().0.into(),ctx.sub_kind().into(),ctx.actor_address(),0);
    if ctx.kind()==KIND && ctx.sub_kind()==2 {
        let actor = ctx.actor_address();
        unsafe { mt_created(actor) };
        if !unsafe { native_hooks::bind_psl(actor) } {
            forge::log::prelude::error!("molten: private PSL slot 75 mismatch, actor={actor:x}");
        }
    }
}
static REGISTERED: AtomicBool = AtomicBool::new(false);
extern "C" fn bind() {
    if REGISTERED.load(Ordering::Acquire) { return; }
    let Some(manager)=SpeciesManager::current() else { return; };
    let definition=SpeciesDefinition {
        resources: ResourceSource::Native { base: MonsterKind(0x20), overrides: resources::RESOURCES },
        name: names::NAME,
        icon: SpeciesIcon::Texture { code:6400, path:c"GUI\\molten\\species\\em032_02" },
        on_create: Some(created),
        ..SpeciesDefinition::variant_of(KIND,MonsterKind(0x20))
    };
    if let Err(error)=manager.register(&definition) {
        forge::log::prelude::error!("molten species: {error:?}"); return;
    }
    if rewards::register() != 0 {
        forge::log::prelude::error!("molten capture/part rewards unavailable"); return;
    }
    if !native_hooks::install() { return; }
    REGISTERED.store(true,Ordering::Release);
}
extern "C" fn bind_stage() {
    if let Some(manager)=stage::StageManager::current() {
        let mut names=[Some(c"Tower Summit");9]; names[7]=Some(c"古塔之顶");names[8]=Some(c"古塔之顶");
        if let Err(error)=manager.register(stage::MapId(64),2,names) {
            forge::log::prelude::error!("molten tower: {error:?}");
            return;
        }
    }
}
#[allow(clippy::not_unsafe_ptr_arg_deref)]
#[forge::entry]
fn start() {
    forge::log::prelude::info!(concat!("MOLTEN_SRC_", env!("MOLTEN_SOURCE_FINGERPRINT"), "_END"));
    unsafe { g_main_base=forge::mem::text_addr(); }
    stage::when_ready(bind_stage);
    species::when_ready(bind);
}
