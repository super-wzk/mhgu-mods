#![no_std]
extern crate alloc;
use core::sync::atomic::{AtomicBool, Ordering};
use mhgu_sdk::{
    monster::{
        ActionDecision, ActionId, BehaviorEvent, MonsterKind, MonsterSelector, TransitionMode,
        behavior::{BehaviorHooks, BehaviorRegistry},
        context::MonsterContext,
        species::{
            self, MonsterBase, ResourceSource, SpeciesDefinition, SpeciesIcon, SpeciesManager,
        },
    },
    scene::Scene,
    sound::bgm::{self, BgmManager, BgmTrack},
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
extern "C" fn bind() {
    if REGISTERED.load(Ordering::Acquire) {
        return;
    }
    let Some(manager) = SpeciesManager::current() else {
        return;
    };
    let definition = SpeciesDefinition {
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
    if let Err(error) = manager.register(&definition) {
        forge::log::prelude::error!("moru species: {error:?}");
        return;
    }
    if rewards::register() != 0 {
        forge::log::prelude::error!("moru capture/part rewards unavailable");
        return;
    }
    if let Some(registry) = BehaviorRegistry::current() {
        if registry.register_hooks(&SELECTOR, &HOOKS).is_err() {
            forge::log::prelude::error!("moru CommonLarge behavior unavailable");
            return;
        }
    } else {
        forge::log::prelude::error!("moru BehaviorRegistry unavailable");
        return;
    }
    if !native_hooks::install() {
        forge::log::prelude::error!("moru native callbacks unavailable");
        return;
    }
    forge::log::prelude::info!("Moru 0248 CommonLarge ready (2 global hooks, 6 private slots)");
    REGISTERED.store(true, Ordering::Release);
}

static BGM_REGISTERED: AtomicBool = AtomicBool::new(false);
extern "C" fn bind_bgm() {
    if BGM_REGISTERED.load(Ordering::Acquire) {
        return;
    }
    let Some(bgm) = BgmManager::current() else {
        return;
    };
    let track = BgmTrack::new(c"sound\\bgm\\battle\\bgm_moru", 0x09e9);
    match bgm.register_species(KIND, track) {
        Ok(handle) => {
            forge::log::prelude::info!(
                "Moru 0248 battle BGM bound (virtual seq={:#x})",
                handle.virtual_sequence()
            );
            BGM_REGISTERED.store(true, Ordering::Release);
        }
        Err(error) => {
            forge::log::prelude::error!("moru battle BGM registration failed: {error:?}");
        }
    }
}

#[allow(clippy::not_unsafe_ptr_arg_deref)]
#[forge::entry]
fn start() {
    forge::log::prelude::info!(concat!("MORU_SRC_", env!("MORU_SOURCE_FINGERPRINT"), "_END"));
    unsafe {
        g_main_base = forge::mem::text_addr();
    }
    species::when_ready(bind);
    bgm::when_ready(bind_bgm);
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
