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
        behavior::BehaviorHooks,
        context::MonsterContext,
        species::{
            MonsterBase, ResourceSource, SpeciesDefinition, SpeciesIcon,
        },
    },
    scene::{self, Scene},
    sound::bgm,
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
static DEFINITION: mhgu_sdk::monster::MonsterDefinition = mhgu_sdk::monster::MonsterDefinition {
    entities: &[mhgu_sdk::monster::MonsterEntity {
        selector: SELECTOR,
        hooks: Some(&HOOKS),
        attack_rate_bonus: Some(attack_rate_bonus),
        ..mhgu_sdk::monster::MonsterEntity::new(&SPECIES)
    }],
    ..mhgu_sdk::monster::MonsterDefinition::DEFAULT
};

// QST4 runs before manifest evaluation. Defer success and all unrelated quests to GU.
extern "C" fn quest_guard(id: u32) -> mhgu_sdk::quest::UnlockDecision {
    use mhgu_sdk::quest::UnlockDecision;
    if matches!(id, 10010295) && !READY.load(Ordering::Acquire) {
        UnlockDecision::Locked
    } else {
        UnlockDecision::Native
    }
}

extern "C" fn register() {
    if !mhgu_sdk::quest::QuestManager::current().is_some_and(|m| m.register_unlock(quest_guard).is_ok()) {
        forge::log::prelude::error!("QST4 registration failed");
        return;
    }
    if READY.load(Ordering::Acquire) {
        return;
    }
    unsafe { g_main_base = forge::mem::text_addr() };
    if !native_hooks::install() {
        return;
    }
    if let Err(err) = mhgu_sdk::monster::register(&DEFINITION) {
        forge::log::prelude::error!("nef: species register failed: {err:?}");
        return;
    }
    if let Err(err) = rewards::register() {
        forge::log::prelude::error!("nef: rewards failed: {err:?}");
        return;
    }
    if !bind_bgm() { return; }
    READY.store(true, Ordering::Release);
    forge::log::prelude::info!(
        "em024-02-nef-garmat CL08 CommonLarge ready (10 global hooks, 6 private vtable slots, SDK BBG1, XR Nando3 A05, src={SOURCE_FINGERPRINT})"
    );
}

extern "C" fn nef_track(_: u16) -> u32 { 0x09f3 }

fn bind_bgm() -> bool {
    if !bgm::register(KIND, c"sound\\bgm\\battle\\bgm_nef", nef_track) {
        forge::log::prelude::error!("Nef 0218 BBG1 registration failed");
        return false;
    }
    true
}

extern "C" fn scene_check() {
    if !matches!(Scene::current(), Some(Scene::Quest(_))) {
        unsafe { nef_retire_if_absent(0) };
    }
}

#[forge::entry]
fn main() {
    mhgu_sdk::monster::when_ready(register);
    scene::when_ready(scene_check);
}
