//! Four-monster water content rendezvous with `mhgu-water-runtime.nro`.
//!
//! Owns no `SWIM` controller, no `WaterSwim`, no `WaterQuestAccess`, and no
//! `guest_runtime` static tables. All water rules, maps, quest readiness,
//! surface queries, and shared hook chains flow through `mhgu-water-api`.
use core::{
    ffi::{c_char, c_void},
    sync::atomic::{AtomicBool, AtomicU32, Ordering},
};
use mhgu_sdk::{
    monster::context::MonsterContext,
    quest::{QuestManager, UnlockDecision},
    weapon::controller,
};
use mhgu_water_api::{
    CAP_CAMERA_ROUTER, CAP_CORE, CAP_PARTICLE_OBSERVE, CAP_SHARED_DISPATCH, CAP_SHELL_ROUTER,
    CAP_SURFACE_QUERY, CAP_WORLD_ORIGIN, MapDesc, QUEST_FLAG_GIANT_CAMERA,
    QUEST_FLAG_GIANT_HURT_RECOVERY, QUEST_FLAG_NO_PALICO, QuestHandle, QuestRuleDesc,
    WaterEnvKind, WaterEquipPolicy, WaterMotionBank, WaterRuntime,
    transitional_bridge::{GuestFn, find_bridge},
};

#[repr(C)]
struct ContentCpuBridge {
    register_shared_hook: unsafe extern "C" fn(u32, u32, GuestFn) -> i32,
    shared_next_tramp: unsafe extern "C" fn(u32, u32) -> Option<GuestFn>,
    call_shared_next: unsafe extern "C" fn(u32, u32, *mut c_void),
    alloc_cpu_stub: unsafe extern "C" fn(*const c_char, GuestFn) -> u32,
    call_tramp: unsafe extern "C" fn(*const c_void, *mut c_void),
    guest_lookup: unsafe extern "C" fn(u32) -> Option<GuestFn>,
    guest_original: unsafe extern "C" fn(*mut c_void, u32),
    guest_rt_dispatch: unsafe extern "C" fn(*mut c_void),
    guest_alloc: unsafe extern "C" fn(u32) -> u32,
    guest_log: unsafe extern "C" fn(*const c_char),
}

unsafe extern "C" {
    fn water_content_bind_bridge(bridge: *const ContentCpuBridge);
    fn abyssal_monster_bind_vtable(actor: u32) -> bool;
}

const REQUIRED_CAPS: u64 = CAP_CORE
    | CAP_SHARED_DISPATCH
    | CAP_SHELL_ROUTER
    | CAP_SURFACE_QUERY
    | CAP_CAMERA_ROUTER
    | CAP_WORLD_ORIGIN
    | CAP_PARTICLE_OBSERVE;

static CONNECTED: AtomicBool = AtomicBool::new(false);
static RENDEZVOUS_DONE: AtomicBool = AtomicBool::new(false);
static UNLOCK_GUARD_INSTALLED: AtomicBool = AtomicBool::new(false);
static FIVE_WAVE_ENABLED: AtomicBool = AtomicBool::new(false);

pub(super) fn five_wave_enabled() -> bool {
    FIVE_WAVE_ENABLED.load(Ordering::Acquire)
}

// Quest handles returned by mhgu-water-runtime (0 = not registered).
static HANDLE_ABYSSAL: AtomicU32 = AtomicU32::new(0);
static HANDLE_CEADEUS: AtomicU32 = AtomicU32::new(0);
static HANDLE_GOLDBEARD: AtomicU32 = AtomicU32::new(0);
static HANDLE_DIRE: AtomicU32 = AtomicU32::new(0);

static mut CACHED_RUNTIME: Option<WaterRuntime> = None;

pub(super) fn runtime() -> Option<WaterRuntime> {
    unsafe { CACHED_RUNTIME }
}

/// Fail-closed counter guard when `mhgu-water-runtime.nro` is missing or incompatible.
/// Once connected to the runtime, returns `Native` so the runtime's authoritative
/// readiness table governs these four quests.
extern "C" fn missing_runtime_unlock_guard(quest_number: u32) -> UnlockDecision {
    if !CONNECTED.load(Ordering::Acquire)
        && matches!(quest_number, 10011582 | 10011586 | 10011583 | 10011584)
    {
        return UnlockDecision::Locked;
    }
    UnlockDecision::Native
}

fn install_unlock_guard() {
    if UNLOCK_GUARD_INSTALLED.swap(true, Ordering::AcqRel) {
        return;
    }
    if let Some(qm) = QuestManager::current() {
        let _ = qm.register_unlock(missing_runtime_unlock_guard);
    }
}

pub(super) fn ready(bit: u32) {
    let handle = match bit {
        1 => HANDLE_ABYSSAL.load(Ordering::Acquire),
        2 => HANDLE_CEADEUS.load(Ordering::Acquire),
        4 => HANDLE_GOLDBEARD.load(Ordering::Acquire),
        8 => HANDLE_DIRE.load(Ordering::Acquire),
        _ => 0,
    };
    if handle == 0 {
        return;
    }
    if let Some(rt) = runtime() {
        if let Err(err) = rt.set_quest_ready(QuestHandle(handle), true) {
            forge::log::prelude::error!(
                "water-content: set_quest_ready bit={bit} handle={handle} failed: {err:?}"
            );
        }
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn water_content_query_surface(point: *const [f32; 3], floor_out: *mut f32) -> i32 {
    if point.is_null() || floor_out.is_null() {
        return -1;
    }
    let Some(rt) = runtime() else {
        return -1;
    };
    match rt.query_surface(unsafe { &*point }) {
        Ok(sample) => {
            unsafe { *floor_out = sample.floor_y };
            sample.kind
        }
        Err(_) => -1,
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn water_content_is_ballista_loading() -> bool {
    runtime().is_some_and(|rt| rt.is_ballista_loading())
}

pub(super) extern "C" fn on_create(context: &mut MonsterContext<'_>) {
    super::bgm::preload_abyssal();
    let actor = context.actor_address();
    if !unsafe { abyssal_monster_bind_vtable(actor) } {
        forge::log::prelude::error!(
            "abyssal-water: CommonLarge private vtable binding failed actor={actor:#010x}; instance rejected"
        );
    }
}

extern "C" fn on_water_runtime_ready() {
    if RENDEZVOUS_DONE.swap(true, Ordering::AcqRel) {
        return;
    }
    let Some(rt) = WaterRuntime::current() else {
        forge::log::prelude::error!("water-content: mhgu-water-runtime unavailable or ABI mismatch");
        return;
    };
    if (rt.capabilities() & REQUIRED_CAPS) != REQUIRED_CAPS {
        forge::log::prelude::error!(
            "water-content: mhgu-water-runtime missing required capabilities ({:#x})",
            rt.capabilities()
        );
        return;
    }
    let Some(bridge) = find_bridge() else {
        forge::log::prelude::error!("water-content: WaterCpuBridgeV1 unavailable or ABI mismatch");
        return;
    };

    let bound = ContentCpuBridge {
        register_shared_hook: bridge.register_shared_hook,
        shared_next_tramp: bridge.shared_next_tramp,
        call_shared_next: bridge.call_shared_next,
        alloc_cpu_stub: bridge.alloc_cpu_stub,
        call_tramp: bridge.call_tramp,
        guest_lookup: bridge.guest_lookup,
        guest_original: bridge.guest_original,
        guest_rt_dispatch: bridge.guest_rt_dispatch,
        guest_alloc: bridge.guest_alloc,
        guest_log: bridge.guest_log,
    };
    unsafe {
        CACHED_RUNTIME = Some(rt);
        water_content_bind_bridge(&bound);
    }

    if let Err(err) = rt.activate_core() {
        forge::log::prelude::error!("water-content: runtime activate_core failed: {err:?}");
        return;
    }

    // Register all four active quest rules with mhgu-water-runtime (ready=false initially).
    let rules = [
        (
            &HANDLE_ABYSSAL,
            QuestRuleDesc {
                quest_id: 10011582,
                species_id: 0x022e,
                map_id: 62,
                stage_mode: 2,
                env_kind: WaterEnvKind::Ruins as u8,
                start_area: 3,
                equip_policy: WaterEquipPolicy::Swim12 as u8,
                motion_bank: WaterMotionBank::Sw07 as u8,
                _pad: [0; 2],
                flags: QUEST_FLAG_NO_PALICO,
            },
        ),
        (
            &HANDLE_CEADEUS,
            QuestRuleDesc {
                quest_id: 10011586,
                species_id: 0x043a,
                map_id: 62,
                stage_mode: 2,
                env_kind: WaterEnvKind::Ruins as u8,
                start_area: 0,
                equip_policy: WaterEquipPolicy::Swim12 as u8,
                motion_bank: WaterMotionBank::SwCe as u8,
                _pad: [0; 2],
                flags: QUEST_FLAG_NO_PALICO
                    | QUEST_FLAG_GIANT_CAMERA
                    | QUEST_FLAG_GIANT_HURT_RECOVERY,
            },
        ),
        (
            &HANDLE_GOLDBEARD,
            QuestRuleDesc {
                quest_id: 10011583,
                species_id: 0x053a,
                map_id: 62,
                stage_mode: 2,
                env_kind: WaterEnvKind::Ruins as u8,
                start_area: 3,
                equip_policy: WaterEquipPolicy::Swim12 as u8,
                motion_bank: WaterMotionBank::SwCe as u8,
                _pad: [0; 2],
                flags: QUEST_FLAG_NO_PALICO
                    | QUEST_FLAG_GIANT_CAMERA
                    | QUEST_FLAG_GIANT_HURT_RECOVERY,
            },
        ),
        (
            &HANDLE_DIRE,
            QuestRuleDesc {
                quest_id: 10011584,
                species_id: 0x050d,
                map_id: 65,
                stage_mode: 16,
                env_kind: WaterEnvKind::TaintedSea as u8,
                start_area: 0,
                equip_policy: WaterEquipPolicy::ShoreAndSwim as u8,
                motion_bank: WaterMotionBank::Sw14 as u8,
                _pad: [0; 2],
                flags: QUEST_FLAG_NO_PALICO | QUEST_FLAG_GIANT_HURT_RECOVERY,
            },
        ),
    ];

    let has_five_wave = rules
        .iter()
        .any(|(_, desc)| matches!(desc.quest_id, 11503 | 10011503));
    FIVE_WAVE_ENABLED.store(has_five_wave, Ordering::Release);

    for (slot, desc) in rules {
        match rt.register_quest(&desc) {
            Ok(handle) => slot.store(handle.0, Ordering::Release),
            Err(err) => {
                forge::log::prelude::error!(
                    "water-content: register_quest {} failed: {err:?}",
                    desc.quest_id
                );
            }
        }
    }

    CONNECTED.store(true, Ordering::Release);

    // Register Map 62 and Map 65 independently through mhgu-water-runtime.
    // Map 62 failure only closes Map 62 quests; Map 65 failure only closes Map 65.
    let ruins = MapDesc::new(
        62,
        4,
        [
            Some(c"海底遺跡"),
            Some(c"Underwater Ruin"),
            Some(c"Ruines sous-marines"),
            Some(c"Ruinas submarinas"),
            Some(c"Unterwasserruine"),
            Some(c"Rovine sommerse"),
            None,
            Some(c"海底遺跡"),
            Some(c"海底遗迹"),
        ],
    );
    if let Err(err) = rt.register_map(&ruins, Some(super::on_map62_ready)) {
        forge::log::prelude::error!("water-content: register_map 62 failed: {err:?}");
    }

    let sea = Some(c"Tainted Sea");
    let tainted = MapDesc::new(
        65,
        2,
        [
            Some(c"厄海"),
            sea,
            sea,
            sea,
            sea,
            sea,
            None,
            Some(c"厄海"),
            Some(c"厄海"),
        ],
    );
    if let Err(err) = rt.register_map(&tainted, Some(super::on_map65_ready)) {
        forge::log::prelude::error!("water-content: register_map 65 failed: {err:?}");
    }
}

extern "C" fn on_controller_ready() {
    install_unlock_guard();
    mhgu_water_api::when_ready(on_water_runtime_ready);
}

pub(super) fn start() {
    super::bgm::start();
    controller::when_ready(on_controller_ready);
}
