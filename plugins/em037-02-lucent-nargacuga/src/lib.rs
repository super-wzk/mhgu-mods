#![no_std]

extern crate alloc;
use mhgu_sdk::{scene::Scene, monster::{MonsterSelector,species::MonsterBase,
    behavior::{BehaviorHooks,BehaviorRegistry}}};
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
    fn cl_birth(actor:u32,stamp:u32,slot:i32)->i32;
    fn cl_tick(actor:u32,stamp:u32,slot:i32,local:u32,alive:u32)->u32;
    fn cl_accepts(group:u32,slot:u32)->u32;
    fn cl_area(actor:u32);
    fn lc_request(actor:u32,group:u32,slot:u32,mode:u32)->u32;
}
/// GU 6FB14 initializes +B5F0 packed and +B5F5 sub-kind. Read them; do not
/// fabricate the native constructor's variant state or compare wrapped vtables.
#[unsafe(no_mangle)]
extern "C" fn lc_sdk_scope(actor: u32) -> i32 {
    let Some(ctx) = (unsafe { MonsterContext::from_raw(actor) }) else { return 0; };
    i32::from(ctx.kind() == KIND && ctx.sub_kind() == 2)
}
// The service checks the GU thread. Never fall back to a loaded quest
// descriptor or carry a previous quest number across a scene transition.
#[unsafe(no_mangle)]
#[inline(never)]
extern "C" fn lc_current_quest() -> u32 {
    match Scene::current() {
        Some(Scene::Quest(quest)) => quest.number() as u32,
        _ => 0,
    }
}
extern "C" fn created(ctx: &mut MonsterContext<'_>) {
    if ctx.kind()!=KIND || ctx.sub_kind()!=2 {
        forge::log::prelude::error!("lucent: CommonLarge initialization identity mismatch");
        return;
    }
    if !effects::observe() {
        forge::log::prelude::error!("lucent: particle release service unavailable");
    }
    initialize(ctx);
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
    let plan = unsafe { lc_request(ctx.actor_address(), requested.group.into(), requested.slot.into(), mode as u32) };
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
        forge::log::prelude::info!("Lucent quest={} actor={:x} spawn={}/{} slot={:?} local={}",
            q.number(),ctx.actor_address(),id.set_id,id.revision,slot,ctx.locally_owned());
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
        id: KIND, base: MonsterBase::CommonLarge,
        hunter_rank_points: None, alerts_hunters: None,
    };
    if let Err(error)=manager.register(&definition) {
        forge::log::prelude::error!("lucent species: {error:?}"); return;
    }
    if rewards::register() != 0 {
        forge::log::prelude::error!("lucent capture/part rewards unavailable"); return;
    }
    if let Some(registry)=BehaviorRegistry::current() {
        if registry.register_hooks(&SELECTOR,&HOOKS).is_err() {
            forge::log::prelude::error!("Lucent CommonLarge behavior unavailable");
        }
    }
    if !native_hooks::install() { return; }
    REGISTERED.store(true,Ordering::Release);
}
extern "C" fn bind_stage() {
    if let Some(manager)=stage::StageManager::current() {
        let mut names=[Some(c"Tower (Night)");9]; names[7]=Some(c"古塔（夜晚）");names[8]=Some(c"古塔（夜晚）");
        if let Err(error)=manager.register(stage::MapId(50),2,names) {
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
    if let Some(ctx) = unsafe { MonsterContext::from_raw(owner) } {
        ctx.cancel_world_attack(id);
    }
}

#[allow(clippy::not_unsafe_ptr_arg_deref)]
#[forge::entry]
fn start() {
    forge::log::prelude::info!(concat!("LUCENT_SRC_", env!("LUCENT_SOURCE_FINGERPRINT"), "_END"));
    #[cfg(lucent_standalone)]
    forge::log::prelude::info!("Lucent standalone patrol owner 69C258");
    #[cfg(not(lucent_standalone))]
    forge::log::prelude::info!("Lucent joint patrol provided by Molten");
    unsafe { g_main_base=forge::mem::text_addr(); }
    stage::when_ready(bind_stage);
    species::when_ready(bind);
}
