#![no_std]
use mhgu_sdk::{scene::Scene, monster::{MonsterSelector,species::MonsterBase,
    behavior::BehaviorHooks}};
use core::sync::atomic::{AtomicBool, Ordering};
use mhgu_sdk::{monster::{MonsterKind, context::MonsterContext, species::{SpeciesDefinition, SpeciesIcon, ResourceSource}}, stage};
mod native_hooks;
mod resources;
mod rewards;
mod names;
const KIND: MonsterKind = MonsterKind(0x220);
unsafe extern "C" {
    static mut g_main_base: u32;
    fn cl_birth(actor:u32,stamp:u32,slot:i32)->i32;
    fn cl_tick(actor:u32,stamp:u32,slot:i32,local:u32,alive:u32)->u32;
    fn cl_accepts(group:u32,slot:u32)->u32;
    fn cl_area(actor:u32);
    fn mt_emc_query(actor:u32,selector:u32)->i32;
    fn mt_request(actor:u32,group:u32,slot:u32,mode:u32)->u32;
}
extern "C" fn query(ctx: &MonsterContext<'_>, selector: u8) -> i32 {
    unsafe { mt_emc_query(ctx.actor_address(), selector.into()) }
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
        initialize(ctx);
    }
}
use mhgu_sdk::monster::{ActionId,BehaviorEvent,TransitionMode,ActionDecision};
fn identity(ctx:&MonsterContext<'_>)->(u32,i32) {
    let spawn=ctx.spawn();
    (u32::from(spawn.set_id)|(u32::from(spawn.revision)<<16),ctx.roster_slot().map_or(-1,|n|n as i32))
}
fn initialize(ctx:&MonsterContext<'_>){
    let (stamp,slot)=identity(ctx);
    if unsafe{cl_birth(ctx.actor_address(),stamp,slot)}==0 {
        forge::log::prelude::error!("CommonLarge binding failed {:x}",KIND.0);
    }
}
unsafe extern "C" fn event(ctx:&mut MonsterContext<'_>,event:BehaviorEvent) {
    if matches!(event,BehaviorEvent::AreaChanged{..}){unsafe{cl_area(ctx.actor_address())}}
}
#[inline(never)]
unsafe extern "C" fn request(ctx:&mut MonsterContext<'_>, requested:ActionId, mode:TransitionMode)->ActionDecision {
    let plan = unsafe { mt_request(ctx.actor_address(), requested.group.into(), requested.slot.into(), mode as u32) };
    // A producer that already committed its final choice consumes the request.
    if plan == 0x1_0000 { return ActionDecision::Block; }
    let action = ActionId::new((plan >> 8) as u8, plan as u8);
    if action == requested {
        ActionDecision::Native
    } else {
        ActionDecision::Replace { action, mode }
    }
}
unsafe extern "C" fn tick(ctx:&mut MonsterContext<'_>,action:ActionId){
    let (stamp,slot)=identity(ctx);
    let done=unsafe{cl_tick(ctx.actor_address(),stamp,slot,ctx.locally_owned().into(),(ctx.health().0>0).into())};
    if done!=0 && ctx.current_action()==action {
        ctx.resume_into_next_action(|next|unsafe{cl_accepts(next.group.into(),next.slot.into())!=0});
    }
}
static SELECTOR: MonsterSelector=MonsterSelector::for_species(KIND);
static HOOKS: BehaviorHooks=BehaviorHooks{on_spawn:Some(spawned),on_action_request:Some(request),on_action_tick:Some(tick),on_event:Some(event),..BehaviorHooks::EMPTY};
unsafe extern "C" fn spawned(ctx:&mut MonsterContext<'_>) {
    if ctx.kind()!=KIND || ctx.sub_kind()!=2 { return; }
    let id=ctx.spawn();
    if let Some(Scene::Quest(q))=Scene::current() {
        let slot=q.find_spawn(id).map(|m|m.local_slot());
        forge::log::prelude::info!("Molten quest={} actor={:x} spawn={}/{} slot={:?} local={}",
            q.number(),ctx.actor_address(),id.set_id,id.revision,slot,ctx.locally_owned());
    }
}
static REGISTERED: AtomicBool = AtomicBool::new(false);
static SPECIES: SpeciesDefinition = SpeciesDefinition {
    resources: ResourceSource::Native { base: MonsterKind(0x20), overrides: resources::RESOURCES },
    name: names::NAME,
    icon: SpeciesIcon::Texture { code:6400, path:c"GUI\\molten\\species\\em032_02" },
    on_create: Some(created),
    id: KIND, base: MonsterBase::CommonLarge,
    hunter_rank_points: None, alerts_hunters: None,
};
static DEFINITION: mhgu_sdk::monster::MonsterDefinition = mhgu_sdk::monster::MonsterDefinition {
    entities: &[mhgu_sdk::monster::MonsterEntity {
        selector: SELECTOR,
        hooks: Some(&HOOKS),
        emc_query: Some(query),
        ..mhgu_sdk::monster::MonsterEntity::new(&SPECIES)
    }],
    ..mhgu_sdk::monster::MonsterDefinition::DEFAULT
};

// QST4 runs before manifest evaluation. Defer success and all unrelated quests to GU.
static MAP_READY: AtomicBool = AtomicBool::new(false);

extern "C" fn quest_guard(id: u32) -> mhgu_sdk::quest::UnlockDecision {
    use mhgu_sdk::quest::UnlockDecision;
    if (matches!(id, 10001065 | 10010793 | 10010794 | 10011375) && (!MAP_READY.load(Ordering::Acquire) || !REGISTERED.load(Ordering::Acquire)))
        || (id == 10011502 && !REGISTERED.load(Ordering::Acquire)) {
        UnlockDecision::Locked
    } else {
        UnlockDecision::Native
    }
}

extern "C" fn bind() {
    if !mhgu_sdk::quest::QuestManager::current().is_some_and(|m| m.register_unlock(quest_guard).is_ok()) {
        forge::log::prelude::error!("QST4 registration failed");
        return;
    }
    if REGISTERED.load(Ordering::Acquire) { return; }
    if let Err(error)=mhgu_sdk::monster::register(&DEFINITION) {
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
        if let Err(error)=manager.register(stage::MapId(54),2,names) {
            forge::log::prelude::error!("molten tower: {error:?}");
            return;
        } else {
            MAP_READY.store(true, Ordering::Release);
        }
    }
}
#[allow(clippy::not_unsafe_ptr_arg_deref)]
#[forge::entry]
fn start() {
    forge::log::prelude::info!(concat!("MOLTEN_SRC_", env!("MOLTEN_SOURCE_FINGERPRINT"), "_END"));
    unsafe { g_main_base=forge::mem::text_addr(); }
    stage::when_ready(bind_stage);
    mhgu_sdk::monster::when_ready(bind);
}
