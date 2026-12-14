#![no_std]

use core::{
    ffi::c_char,
    sync::atomic::{AtomicBool, AtomicU16, AtomicU32, Ordering},
};
use mhgu_sdk::{
    monster::{
        ActionDecision, ActionId, BehaviorEvent, MonsterKind, MonsterSelector, TransitionMode,
        behavior::{self, BehaviorHooks, BehaviorRegistry},
        context::MonsterContext,
        species::{
            self, MonsterBase, ResourceSource, SpeciesDefinition, SpeciesIcon, SpeciesManager,
            SpeciesName,
        },
    },
    scene::{self, Scene},
    sound::bgm::{self, BattleBgmDecision, BgmManager, BgmTrack, RawDecision, TrackHandle},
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
const BGM_BATTLE_SEQ: u16 = 0x09e0;
const BGM_TOWER_SEQ: u16 = 0x09e1;

const RVA_SRESOURCE_SINGLETON: u32 = 0x2126a64;
const RVA_RSTQR_DTI: u32 = 0x2125d40;
const RVA_RESOURCE_RELEASE: u32 = 0x887660;
const LOAD_SYNC: u32 = 1;
const RES_READY: u32 = 1;
const RES_FAILED_OR_CANCELED: u32 = 0x50;

static REGISTERED: AtomicBool = AtomicBool::new(false);
static BEHAVIOR_READY: AtomicBool = AtomicBool::new(false);
static BGM_READY: AtomicBool = AtomicBool::new(false);
static BATTLE_HANDLE: AtomicU16 = AtomicU16::new(0);
static TOWER_HANDLE: AtomicU16 = AtomicU16::new(0);
static TOWER_PUBLISHED: AtomicBool = AtomicBool::new(false);

static SELECTOR: MonsterSelector = MonsterSelector::for_species(YAMA);
static HOOKS: BehaviorHooks = BehaviorHooks {
    on_spawn: Some(on_spawn),
    on_think: None,
    on_action_request: Some(on_action_request),
    on_action_tick: None,
    on_event: Some(on_event),
};

fn preload_tower_handle() {
    if let Some(handle) = TrackHandle::from_raw(TOWER_HANDLE.load(Ordering::Acquire))
        && let Some(bgm) = BgmManager::current()
    {
        bgm.preload(handle);
    }
}

/// Game-thread-only helper called from `0x4E656C` (default battle BGM exit).
/// Ensures the shared SDK `BGM1` audio table has published `0x09E1` BEFORE
/// emitting its virtual sequence ID, holding zero resource references itself.
pub(crate) extern "C" fn yama_default_bgm_select(original_id: u32) -> u32 {
    if unsafe { native::yama_bgm_quest() } == 0 {
        return original_id;
    }
    let Some(handle) = TrackHandle::from_raw(TOWER_HANDLE.load(Ordering::Acquire)) else {
        return original_id;
    };
    if !TOWER_PUBLISHED.load(Ordering::Acquire) {
        if !mhgu_sdk::service::on_game_thread() {
            return original_id;
        }
        let base = forge::mem::text_addr();
        let mgr = unsafe { *((base + RVA_SRESOURCE_SINGLETON) as *const u32) };
        if mgr < 0x10000 {
            return original_id;
        }
        let vt = unsafe { *(mgr as *const *const u32) };
        if vt.is_null() {
            return original_id;
        }
        let load: unsafe extern "C" fn(u32, u32, *const c_char, u32) -> u32 =
            unsafe { core::mem::transmute(*vt.add(12)) };
        let res = unsafe { load(mgr, base + RVA_RSTQR_DTI, BGM_STQR_PATH.as_ptr(), LOAD_SYNC) };
        if res == 0 {
            return original_id;
        }
        let flags = unsafe { AtomicU32::from_ptr((res + 80) as *mut u32) }.load(Ordering::Acquire);
        let ready = flags & (RES_READY | RES_FAILED_OR_CANCELED) == RES_READY;
        let release: unsafe extern "C" fn(u32) =
            unsafe { core::mem::transmute(base + RVA_RESOURCE_RELEASE) };
        unsafe { release(res) };
        if !ready {
            return original_id;
        }
        let Some(bgm) = BgmManager::current() else {
            return original_id;
        };
        // SDK's cached_res is now guaranteed RES_READY; preload() atomically publishes AUDIO_RES[idx].
        bgm.preload(handle);
        TOWER_PUBLISHED.store(true, Ordering::Release);
    }
    u32::from(handle.virtual_sequence())
}

extern "C" fn yama_bgm_selector(kind: MonsterKind, _slot: u16) -> RawDecision {
    if kind == YAMA
        && unsafe { native::yama_bgm_quest() } != 0
        && let Some(handle) = TrackHandle::from_raw(BATTLE_HANDLE.load(Ordering::Acquire))
    {
        return BattleBgmDecision::Track(handle).to_raw();
    }
    BattleBgmDecision::Native.to_raw()
}

extern "C" fn bind_bgm() {
    if BGM_READY.load(Ordering::Acquire) {
        return;
    }
    let Some(bgm) = BgmManager::current() else {
        return;
    };
    let battle = match bgm.register_track(BgmTrack::new(BGM_STQR_PATH, BGM_BATTLE_SEQ)) {
        Ok(h) => h,
        Err(err) => {
            forge::log::prelude::error!("yama-tsukami: battle BGM track failed: {err:?}");
            return;
        }
    };
    let tower = match bgm.register_track(BgmTrack::new(BGM_STQR_PATH, BGM_TOWER_SEQ)) {
        Ok(h) => h,
        Err(err) => {
            forge::log::prelude::error!("yama-tsukami: tower BGM track failed: {err:?}");
            return;
        }
    };
    BATTLE_HANDLE.store(battle.virtual_sequence(), Ordering::Release);
    TOWER_HANDLE.store(tower.virtual_sequence(), Ordering::Release);
    if let Err(err) = bgm.register_selector(YAMA, yama_bgm_selector) {
        forge::log::prelude::error!("yama-tsukami: battle BGM selector failed: {err:?}");
        return;
    }
    BGM_READY.store(true, Ordering::Release);
    forge::log::prelude::info!(
        "yama-tsukami: SDK BGM1 bound battle={:#x} (0x09e0) tower={:#x} (0x09e1)",
        battle.virtual_sequence(),
        tower.virtual_sequence()
    );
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
    preload_tower_handle();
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

unsafe extern "C" fn on_event(_ctx: &mut MonsterContext<'_>, event: BehaviorEvent) {
    if let BehaviorEvent::Spawned = event {
        preload_tower_handle();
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
        preload_tower_handle();
    } else {
        unsafe { native::m1_retire_all() };
    }
}

#[forge::entry]
fn start() {
    stage::when_ready(register_tower);
    species::when_ready(register_species);
    behavior::when_ready(bind_behavior);
    bgm::when_ready(bind_bgm);
    scene::when_ready(scene_check);
}
