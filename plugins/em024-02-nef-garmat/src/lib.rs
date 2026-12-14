#![no_std]
extern crate alloc;

mod names;
mod native_hooks;
mod resources;
mod rewards;
mod shells;

use core::sync::atomic::{AtomicBool, Ordering};
use mhgu_sdk::{
    monster::{
        ActionDecision, ActionId, BehaviorEvent, MonsterKind, MonsterSelector, TransitionMode,
        behavior::{self, BehaviorHooks, BehaviorRegistry},
        context::MonsterContext,
        hit,
        species::{
            self, MonsterBase, ResourceSource, SpeciesDefinition, SpeciesIcon, SpeciesManager,
        },
    },
    scene::{self, Scene},
    sound::bgm::{self, BgmManager, BgmTrack},
};

const KIND: MonsterKind = MonsterKind(0x218);
const SOURCE_FINGERPRINT: &str = env!("NEF_SOURCE_FINGERPRINT");

unsafe extern "C" {
    static mut g_main_base: u32;
    fn nef_created(actor: u32) -> i32;
    fn nef_on_spawn(actor: u32, set_id: u32, revision: u32, area: u8);
    fn nef_on_area(actor: u32, area: u8);
    fn nef_action_request(actor: u32, group: u8, slot: u8) -> u32;
    fn nef_is_raised(actor: u32) -> u8;
    fn nef_retire_if_absent(active_actor: u32);
}

#[unsafe(no_mangle)]
extern "C" fn nef_floorf(x: f32) -> f32 {
    libm::floorf(x)
}
#[unsafe(no_mangle)]
extern "C" fn nef_sinf(x: f32) -> f32 {
    libm::sinf(x)
}
#[unsafe(no_mangle)]
extern "C" fn nef_cosf(x: f32) -> f32 {
    libm::cosf(x)
}
#[unsafe(no_mangle)]
extern "C" fn nef_powf(x: f32, y: f32) -> f32 {
    libm::powf(x, y)
}
#[unsafe(no_mangle)]
extern "C" fn nef_atan2f(y: f32, x: f32) -> f32 {
    libm::atan2f(y, x)
}

#[unsafe(no_mangle)]
extern "C" fn nef_scene_is_quest() -> u8 {
    u8::from(matches!(Scene::current(), Some(Scene::Quest(_))))
}

static SPECIES: SpeciesDefinition = SpeciesDefinition {
    id: KIND,
    base: MonsterBase::CommonLarge,
    resources: ResourceSource::Native {
        base: MonsterKind(0x18),
        overrides: resources::RESOURCES,
    },
    name: names::NAME,
    icon: SpeciesIcon::Texture {
        code: 6100,
        path: c"GUI\\nef\\species\\em024_02",
    },
    hunter_rank_points: None,
    alerts_hunters: None,
    on_create: Some(created),
};

static SELECTOR: MonsterSelector = MonsterSelector::for_species(KIND);
static HOOKS: BehaviorHooks = BehaviorHooks {
    on_spawn: Some(on_spawn),
    on_think: None,
    on_action_request: Some(on_action_request),
    on_action_tick: None,
    on_event: Some(on_event),
};

extern "C" fn attack_rate_bonus(ctx: &MonsterContext<'_>) -> f32 {
    if unsafe { nef_is_raised(ctx.actor_address()) } != 0 {
        ctx.attack_rate() * 0.2
    } else {
        0.0
    }
}

extern "C" fn created(ctx: &mut MonsterContext<'_>) {
    if unsafe { nef_created(ctx.actor_address()) } == 0 {
        forge::log::prelude::error!("nef: CommonLarge private vtable binding failed");
    }
}

unsafe extern "C" fn on_spawn(ctx: &mut MonsterContext<'_>) {
    let sp = ctx.spawn();
    unsafe {
        nef_on_spawn(
            ctx.actor_address(),
            u32::from(sp.set_id),
            u32::from(sp.revision),
            ctx.character().area(),
        )
    };
}

unsafe extern "C" fn on_action_request(
    ctx: &mut MonsterContext<'_>,
    requested: ActionId,
    mode: TransitionMode,
) -> ActionDecision {
    let plan = unsafe { nef_action_request(ctx.actor_address(), requested.group, requested.slot) };
    let action = ActionId::new((plan >> 8) as u8, plan as u8);
    if action == requested {
        ActionDecision::Native
    } else {
        ActionDecision::Replace { action, mode }
    }
}

unsafe extern "C" fn on_event(ctx: &mut MonsterContext<'_>, event: BehaviorEvent) {
    match event {
        BehaviorEvent::AreaChanged { to, .. } => {
            unsafe { nef_on_area(ctx.actor_address(), to) };
        }
        BehaviorEvent::Spawned => {
            let sp = ctx.spawn();
            unsafe {
                nef_on_spawn(
                    ctx.actor_address(),
                    u32::from(sp.set_id),
                    u32::from(sp.revision),
                    ctx.character().area(),
                )
            };
        }
        BehaviorEvent::PartThresholdCrossed { .. } => {}
    }
}

static READY: AtomicBool = AtomicBool::new(false);
static BEHAVIOR_READY: AtomicBool = AtomicBool::new(false);
static BGM_READY: AtomicBool = AtomicBool::new(false);

extern "C" fn bind_behavior() {
    if BEHAVIOR_READY.load(Ordering::Acquire) {
        return;
    }
    let Some(reg) = BehaviorRegistry::current() else {
        return;
    };
    if let Err(err) = reg.register_hooks(&SELECTOR, &HOOKS) {
        forge::log::prelude::error!("nef: register_hooks failed: {err:?}");
        return;
    }
    if !hit::register_attack_rate_bonus(KIND, attack_rate_bonus) {
        forge::log::prelude::error!("nef: register_attack_rate_bonus failed");
    }
    BEHAVIOR_READY.store(true, Ordering::Release);
}

extern "C" fn register() {
    if READY.load(Ordering::Acquire) {
        return;
    }
    let Some(manager) = SpeciesManager::current() else {
        return;
    };
    unsafe { g_main_base = forge::mem::text_addr() };
    if !native_hooks::install() {
        return;
    }
    if let Err(err) = manager.register(&SPECIES) {
        forge::log::prelude::error!("nef: species register failed: {err:?}");
        return;
    }
    if let Err(err) = rewards::register() {
        forge::log::prelude::error!("nef: rewards failed: {err:?}");
        return;
    }
    bind_behavior();
    READY.store(true, Ordering::Release);
    forge::log::prelude::info!(
        "em024-02-nef-garmat CL08 CommonLarge ready (10 global hooks, 6 private vtable slots, SDK BattleBgm, XR Nando3 A05, src={SOURCE_FINGERPRINT})"
    );
}

extern "C" fn bind_bgm() {
    if BGM_READY.load(Ordering::Acquire) {
        return;
    }
    let Some(bgm) = BgmManager::current() else {
        return;
    };
    let track = BgmTrack::new(c"sound\\bgm\\battle\\bgm_nef", 0x09f3);
    match bgm.register_species(KIND, track) {
        Ok(handle) => {
            forge::log::prelude::info!(
                "Nef 0218 battle BGM bound via SDK (virtual seq={:#x})",
                handle.virtual_sequence()
            );
            BGM_READY.store(true, Ordering::Release);
        }
        Err(err) => {
            forge::log::prelude::error!("nef battle BGM registration failed: {err:?}");
        }
    }
}

extern "C" fn scene_check() {
    if !matches!(Scene::current(), Some(Scene::Quest(_))) {
        unsafe { nef_retire_if_absent(0) };
    }
}

#[forge::entry]
fn main() {
    species::when_ready(register);
    behavior::when_ready(bind_behavior);
    bgm::when_ready(bind_bgm);
    scene::when_ready(scene_check);
}
