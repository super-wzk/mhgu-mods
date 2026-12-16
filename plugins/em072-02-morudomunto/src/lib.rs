#![no_std]
extern crate alloc;
use core::sync::atomic::{AtomicBool, Ordering};
use mhgu_sdk::{
    monster::{
        ActionDecision, ActionId, BehaviorEvent, MonsterKind, MonsterSelector, TransitionMode,
        behavior::BehaviorHooks,
        context::MonsterContext,
        species::{
            MonsterBase, ResourceSource, SpeciesDefinition, SpeciesIcon,
        },
    },
    scene::Scene,
    sound::bgm,
};

mod names;
mod native_hooks;
mod projectiles;
mod resources;
mod rewards;
mod spikes;

const KIND: MonsterKind = MonsterKind(0x248);

unsafe extern "C" {
    static mut g_main_base: u32;
    fn moru_birth(actor: u32, stamp: u32, slot: i32) -> i32;
    fn moru_tick(actor: u32, stamp: u32, slot: i32, local: u32, alive: u32) -> u32;
    fn moru_accepts(group: u32, slot: u32) -> u32;
    fn moru_area_changed(actor: u32);
    fn moru_request(actor: u32, group: u32, slot: u32, mode: u32) -> u32;
}

#[unsafe(no_mangle)]
#[inline(never)]
extern "C" fn moru_current_quest() -> u32 {
    match Scene::current() {
        Some(Scene::Quest(quest)) => quest.number() as u32,
        _ => 0,
    }
}

fn identity(ctx: &MonsterContext<'_>) -> (u32, i32) {
    let spawn = ctx.spawn();
    (
        u32::from(spawn.set_id) | (u32::from(spawn.revision) << 16),
        ctx.roster_slot().map_or(-1, |n| n as i32),
    )
}

extern "C" fn created(ctx: &mut MonsterContext<'_>) {
    if ctx.kind() != KIND || ctx.sub_kind() != 2 {
        return;
    }
    if !spikes::bind() {
        forge::log::prelude::error!("moru: particle release service unavailable");
    }
    projectiles::preload();
    let (stamp, slot) = identity(ctx);
    if unsafe { moru_birth(ctx.actor_address(), stamp, slot) } == 0 {
        forge::log::prelude::error!("moru: CommonLarge vtable binding failed");
    }
}

unsafe extern "C" fn spawned(ctx: &mut MonsterContext<'_>) {
    if ctx.kind() != KIND || ctx.sub_kind() != 2 {
        return;
    }
    let id = ctx.spawn();
    if let Some(Scene::Quest(q)) = Scene::current() {
        let slot = q.find_spawn(id).map(|m| m.local_slot());
        forge::log::prelude::info!(
            "Moru CL03 quest={} actor={:x} spawn={}/{} slot={:?} local={}",
            q.number(),
            ctx.actor_address(),
            id.set_id,
            id.revision,
            slot,
            ctx.locally_owned()
        );
    }
}

#[inline(never)]
unsafe extern "C" fn request(
    ctx: &mut MonsterContext<'_>,
    requested: ActionId,
    mode: TransitionMode,
) -> ActionDecision {
    let plan = unsafe {
        moru_request(
            ctx.actor_address(),
            requested.group.into(),
            requested.slot.into(),
            mode as u32,
        )
    };
    if plan == 0x1_0000 {
        return ActionDecision::Block;
    }
    let action = ActionId::new((plan >> 8) as u8, plan as u8);
    if action == requested {
        ActionDecision::Native
    } else {
        ActionDecision::Replace { action, mode }
    }
}

unsafe extern "C" fn tick(ctx: &mut MonsterContext<'_>, action: ActionId) {
    let (stamp, slot) = identity(ctx);
    let done = unsafe {
        moru_tick(
            ctx.actor_address(),
            stamp,
            slot,
            ctx.locally_owned().into(),
            (ctx.health().0 > 0).into(),
        )
    };
    if done != 0 && ctx.current_action() == action {
        ctx.resume_into_next_action(|next| {
            unsafe { moru_accepts(next.group.into(), next.slot.into()) != 0 }
        });
    }
}

unsafe extern "C" fn event(ctx: &mut MonsterContext<'_>, event: BehaviorEvent) {
    if matches!(event, BehaviorEvent::AreaChanged { .. }) {
        unsafe { moru_area_changed(ctx.actor_address()) };
    }
}

static SELECTOR: MonsterSelector = MonsterSelector::for_species(KIND);
static HOOKS: BehaviorHooks = BehaviorHooks {
    on_spawn: Some(spawned),
    on_action_request: Some(request),
    on_action_tick: Some(tick),
    on_event: Some(event),
    ..BehaviorHooks::EMPTY
};

static REGISTERED: AtomicBool = AtomicBool::new(false);
static SPECIES: SpeciesDefinition = SpeciesDefinition {
    id: KIND,
    base: MonsterBase::CommonLarge,
    resources: ResourceSource::Native {
        base: MonsterKind(0x48),
        overrides: resources::RESOURCES,
    },
    name: names::NAME,
    icon: SpeciesIcon::Texture {
        code: 6006,
        path: c"GUI\\moru\\species\\em072_02",
    },
    hunter_rank_points: None,
    alerts_hunters: None,
    on_create: Some(created),
};
static DEFINITION: mhgu_sdk::monster::MonsterDefinition = mhgu_sdk::monster::MonsterDefinition {
    entities: &[mhgu_sdk::monster::MonsterEntity {
        selector: SELECTOR,
        hooks: Some(&HOOKS),
        ..mhgu_sdk::monster::MonsterEntity::new(&SPECIES)
    }],
    ..mhgu_sdk::monster::MonsterDefinition::DEFAULT
};

// QST4 runs before manifest evaluation. Defer success and all unrelated quests to GU.
extern "C" fn quest_guard(id: u32) -> mhgu_sdk::quest::UnlockDecision {
    use mhgu_sdk::quest::UnlockDecision;
    if matches!(id, 10011585) && !REGISTERED.load(Ordering::Acquire) {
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
    if REGISTERED.load(Ordering::Acquire) {
        return;
    }
    if let Err(error) = mhgu_sdk::monster::register(&DEFINITION) {
        forge::log::prelude::error!("moru species: {error:?}");
        return;
    }
    if rewards::register().is_err() {
        forge::log::prelude::error!("moru capture/part rewards unavailable");
        return;
    }
    if !native_hooks::install() {
        forge::log::prelude::error!("moru native callbacks unavailable");
        return;
    }
    if !bind_bgm() { return; }
    forge::log::prelude::info!("Moru 0248 CommonLarge ready (2 global hooks, 6 private slots)");
    REGISTERED.store(true, Ordering::Release);
}

extern "C" fn moru_track(_: u16) -> u32 { 0x09e9 }

fn bind_bgm() -> bool {
    if !bgm::register(KIND, c"sound\\bgm\\battle\\bgm_moru", moru_track) {
        forge::log::prelude::error!("Moru 0248 BBG1 registration failed");
        return false;
    }
    true
}


#[allow(clippy::not_unsafe_ptr_arg_deref)]
#[forge::entry]
fn start() {
    forge::log::prelude::info!(concat!("MORU_SRC_", env!("MORU_SOURCE_FINGERPRINT"), "_END"));
    unsafe {
        g_main_base = forge::mem::text_addr();
    }
    mhgu_sdk::monster::when_ready(bind);
}

#[unsafe(no_mangle)]
extern "C" fn moru_sinf(x: f32) -> f32 {
    libm::sinf(x)
}
#[unsafe(no_mangle)]
extern "C" fn moru_cosf(x: f32) -> f32 {
    libm::cosf(x)
}
#[unsafe(no_mangle)]
extern "C" fn moru_atan2f(y: f32, x: f32) -> f32 {
    libm::atan2f(y, x)
}
#[unsafe(no_mangle)]
extern "C" fn moru_floorf(x: f32) -> f32 {
    libm::floorf(x)
}
