#![no_std]
use core::sync::atomic::{AtomicBool, Ordering};
use mhgu_sdk::monster::{ActionId,BehaviorEvent,MonsterSelector,MonsterKind,
    behavior::{BehaviorHooks,BehaviorRegistry},context::MonsterContext,
    species::{self,MonsterBase,SpeciesDefinition,SpeciesManager,SpeciesIcon,ResourceSource}};
mod resources;
mod rewards;
mod names;
mod scripts;
mod ice;
const KIND: MonsterKind = MonsterKind(0x10b);
const HOST: MonsterKind = MonsterKind(0x0b);
static SELECTOR:MonsterSelector=MonsterSelector::for_species(KIND);
static HOOKS:BehaviorHooks=BehaviorHooks{
    on_spawn: Some(spawned),on_action_tick:Some(tick),on_event:Some(event),
    ..BehaviorHooks::EMPTY
};
unsafe extern "C" {
    static mut g_main_base: u32;
    fn oroshi_create(actor:u32,stamp:u32,slot:i32);
    fn oroshi_spawn(actor:u32);
    fn oroshi_area(actor:u32);
    fn oroshi_horn(actor:u32);
    fn oroshi_accepts(group:u32,slot:u32)->u32;
    fn oroshi_tick(actor:u32,stamp:u32,slot:i32,local:u32,alive:u32)->u32;
}
fn key(ctx:&MonsterContext<'_>)->(u32,i32){
    let id=ctx.spawn();
    (u32::from(id.set_id)|(u32::from(id.revision)<<16),ctx.roster_slot().map_or(-1,|i|i as i32))
}
extern "C" fn created(ctx:&mut MonsterContext<'_>){
    if ctx.kind()!=KIND{return}
    let (stamp,slot)=key(ctx);
    unsafe{oroshi_create(ctx.actor_address(),stamp,slot)}
    ice::prepare();
}
unsafe extern "C" fn spawned(ctx:&mut MonsterContext<'_>){
    unsafe{oroshi_spawn(ctx.actor_address())}
}
unsafe extern "C" fn event(ctx:&mut MonsterContext<'_>,ev:BehaviorEvent){
    match ev{
        BehaviorEvent::PartThresholdCrossed{part:0}=>unsafe{oroshi_horn(ctx.actor_address())},
        BehaviorEvent::AreaChanged{..}=>unsafe{oroshi_area(ctx.actor_address())},
        _=>{}
    }
}
unsafe extern "C" fn tick(ctx:&mut MonsterContext<'_>,action:ActionId){
    let (stamp,slot)=key(ctx);
    let local=ctx.locally_owned();
    let done=unsafe{oroshi_tick(ctx.actor_address(),stamp,slot,local.into(),(ctx.health().0>0).into())};
    if done!=0 && ctx.current_action()==action {
        ctx.resume_into_next_action(|next|unsafe{oroshi_accepts(next.group.into(),next.slot.into())!=0});
    }
}
static REGISTERED: AtomicBool = AtomicBool::new(false);
extern "C" fn bind() {
    if REGISTERED.load(Ordering::Acquire) { return; }
    let Some(manager)=SpeciesManager::current() else { return; };
    let definition=SpeciesDefinition {
        id: KIND,
        base: MonsterBase::CommonLarge,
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
    let Some(registry)=BehaviorRegistry::current()else{return};
    if registry.register_emc_overlay(&scripts::OVERLAY).is_err()
        || registry.register_hooks(&SELECTOR,&HOOKS).is_err(){
        forge::log::prelude::error!("Oroshi CommonLarge registration failed");return
    }
    forge::log::prelude::info!("Oroshi CommonLarge 010B ready");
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
