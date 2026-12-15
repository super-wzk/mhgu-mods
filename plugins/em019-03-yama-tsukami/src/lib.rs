#![no_std]

use core::{
    sync::atomic::{AtomicBool, Ordering},
};
use mhgu_sdk::{
    monster::{
        ActionDecision, ActionId, MonsterKind, MonsterSelector, TransitionMode,
        behavior::{self, BehaviorHooks, BehaviorRegistry},
        context::MonsterContext,
        species::{
            self, MonsterBase, ResourceSource, SpeciesDefinition, SpeciesIcon, SpeciesManager,
            SpeciesName,
        },
    },
    scene::{self, Scene},
    sound::bgm,
    stage::{self, MapId, StageManager},
};

mod effects;
mod native;
mod resources;
mod world_attack;

const SOURCE_FINGERPRINT: &str = env!("YAMA_SOURCE_FINGERPRINT");
const YAMA: MonsterKind = MonsterKind(0x0313);
const DAIMYO: MonsterKind = MonsterKind(0x0013);
const TOWER: MapId = MapId(90);

const BGM_STQR_PATH: &core::ffi::CStr = c"sound\\bgm\\battle\\bgm_fu_yama";
#[path = "../../quest_stqr.rs"]
mod quest_stqr;
static TOWER_MUSIC: quest_stqr::Bank = quest_stqr::Bank::new(BGM_STQR_PATH);

static REGISTERED: AtomicBool = AtomicBool::new(false);
static BEHAVIOR_READY: AtomicBool = AtomicBool::new(false);
static SELECTOR: MonsterSelector = MonsterSelector::for_species(YAMA);
static HOOKS: BehaviorHooks = BehaviorHooks {
    on_spawn: Some(on_spawn),
    on_think: None,
    on_action_request: Some(on_action_request),
    on_action_tick: None,
    on_event: None,
};

// r4 is the original packed kind. Only GU's map-default exit reaches this point.
extern "C" fn yama_default_bgm_select(kind: u32, map: u32) -> u32 {
    if kind == u32::from(YAMA.0) || !matches!(map, 2 | 90)
        || !mhgu_sdk::service::on_game_thread() || unsafe { native::yama_bgm_quest() } == 0 {
        return 0;
    }
    TOWER_MUSIC.mount(0x09e1)
}

extern "C" fn yama_bgm_selector(_: u16) -> u32 {
    if unsafe { native::yama_bgm_quest() } != 0 { 0x09e0 } else { bgm::NO_OVERRIDE }
}

extern "C" fn bind_bgm() {
    if !bgm::register(YAMA, BGM_STQR_PATH, yama_bgm_selector) {
        forge::log::prelude::error!("Yama 0313 BBG1 registration failed");
    }
}

extern "C" fn created(ctx: &mut MonsterContext<'_>) {
    if !REGISTERED.load(Ordering::Acquire) {
        return;
    }
    if ctx.kind() == YAMA && ctx.sub_kind() == 3 {
        if !unsafe { native::created(ctx.actor_address()) } {
            forge::log::prelude::error!("yama-tsukami: CommonLarge private vtable binding failed");
        }
    }
}

unsafe extern "C" fn on_spawn(ctx: &mut MonsterContext<'_>) {
    if unsafe { native::yama_bgm_quest() } != 0 { TOWER_MUSIC.prepare(); }
    forge::log::prelude::info!(
        "yama-tsukami: spawn species={:x} variant={} area={} hp={:?}",
        ctx.kind().0,
        ctx.sub_kind(),
        ctx.character().area(),
        ctx.health()
    );
}

unsafe extern "C" fn on_action_request(
    ctx: &mut MonsterContext<'_>,
    requested: ActionId,
    mode: TransitionMode,
) -> ActionDecision {
    match unsafe {
        native::m1_action_request(ctx.actor_address(), requested.group, requested.slot)
    } {
        0 => ActionDecision::Native,
        2 => ActionDecision::Replace {
            action: ActionId::new(0, 0),
            mode,
        },
        _ => ActionDecision::Block,
    }
}

extern "C" fn bind_behavior() {
    if BEHAVIOR_READY.load(Ordering::Acquire) {
        return;
    }
    let Some(reg) = BehaviorRegistry::current() else {
        return;
    };
    if let Err(error) = reg.register_hooks(&SELECTOR, &HOOKS) {
        forge::log::prelude::error!("yama-tsukami behavior: {error:?}");
        return;
    }
    BEHAVIOR_READY.store(true, Ordering::Release);
}

extern "C" fn register_species() {
    if REGISTERED.load(Ordering::Acquire) {
        return;
    }
    let Some(manager) = SpeciesManager::current() else {
        return;
    };
    let Some(summary) = native::install() else {
        return;
    };
    let definition = SpeciesDefinition {
        id: YAMA,
        base: MonsterBase::CommonLarge,
        resources: ResourceSource::Native {
            base: DAIMYO,
            overrides: resources::RESOURCES,
        },
        name: SpeciesName::Localized([
            Some(c"ヤマツカミ"),
            Some(c"Yama Tsukami"),
            None,
            None,
            None,
            None,
            None,
            Some(c"浮岳龍"),
            Some(c"浮岳龙"),
        ]),
        icon: SpeciesIcon::Texture {
            code: 6002,
            path: c"GUI\\yama\\species\\em019_03",
        },
        hunter_rank_points: None,
        alerts_hunters: None,
        on_create: Some(created),
    };
    if let Err(error) = manager.register(&definition) {
        forge::log::prelude::error!("yama-tsukami species: {error:?}");
        return;
    }
    bind_behavior();
    REGISTERED.store(true, Ordering::Release);
    forge::log::prelude::info!(
        "yama-tsukami: CommonLarge ready (hooks={}, private_slots=4, shared=EB01:{}/EP01:{}/EG01:{}/EC01:{}/ED01:{}, src={SOURCE_FINGERPRINT})",
        summary.installed_hooks,
        u8::from(summary.shared_bones),
        u8::from(summary.shared_part_damage),
        u8::from(summary.shared_back_ray),
        u8::from(summary.shared_back_ground),
        u8::from(summary.shared_damage_end),
    );
}

extern "C" fn register_tower() {
    if let Some(manager) = StageManager::current() {
        let names = [
            Some(c"古塔"),
            Some(c"Tower"),
            None,
            None,
            None,
            None,
            None,
            Some(c"古塔"),
            Some(c"古塔"),
        ];
        if let Err(error) = manager.register(TOWER, 8, names) {
            forge::log::prelude::error!("yama-tsukami stage: {error:?}");
        }
    }
}

extern "C" fn scene_check() {
    if matches!(Scene::current(), Some(Scene::Quest(_))) {
        if unsafe { native::yama_bgm_quest() } != 0 { TOWER_MUSIC.prepare(); }
    } else {
        unsafe { native::m1_retire_all() };
    }
}

#[forge::entry]
fn start() {
    stage::when_ready(register_tower);
    species::when_ready(register_species);
    behavior::when_ready(bind_behavior);
    mhgu_sdk::monster::when_ready(bind_bgm);
    scene::when_ready(scene_check);
}
