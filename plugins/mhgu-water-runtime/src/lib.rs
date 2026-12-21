//! Standalone water-combat framework runtime (`mhgu-water-runtime.nro`).
//!
//! Owns the single `SWIM` HCM1 controller, `WaterSwim` (R1), `WaterQuestAccess`
//! (R2), the 13 shared hook dispatch chains (R3), the 4 shell/music resource
//! routers (R4), the 2 cutscene camera routers (`0x1C4AC` LR=`0x21B08`,
//! `0x1E95C`), `guest_runtime.o`, and `arm_cpu_bridge.o`.
//!
//! Contains zero monster-specific controllers, species IDs, or hardcoded quest
//! IDs. When loaded without any water content plugin, publishes its service and
//! installs no global GU hooks.
#![no_std]

use core::{
    ffi::{CStr, c_char, c_void},
    sync::atomic::{AtomicBool, AtomicI32, AtomicUsize, Ordering},
};
use mhgu_sdk::{
    particle,
    quest::{QuestManager, UnlockDecision},
    service,
    stage::{LANGUAGE_SLOTS, MapId, StageManager},
    weapon::{
        EquippedWeapon,
        controller::{self, CameraLens, ControllerGroup, ExitReason, HunterController},
        registry::WeaponRegistry,
        style::Input,
    },
};
use mhgu_water_api::{
    CAP_CAMERA_ROUTER, CAP_CORE, CAP_PARTICLE_OBSERVE, CAP_SHARED_DISPATCH, CAP_SHELL_ROUTER,
    CAP_SURFACE_QUERY, CAP_WORLD_ORIGIN, CameraObserverFn, MapDesc, MapReadyCallback,
    MusicProviderDesc, ParticleReleaseFn, QUEST_FLAG_GIANT_CAMERA, QUEST_FLAG_GIANT_HURT_RECOVERY,
    QUEST_FLAG_NO_PALICO, QuestExitFn, QuestRuleDesc, QuestSnapshot, ShellProviderFn, ShellResult,
    ShellStatus, SurfaceSample, WATER_API_MAGIC, WATER_API_MAJOR, WATER_API_MINOR, WaterEnvKind,
    WaterEquipPolicy, WaterError, WaterMotionBank, WaterRuntimeApi, WorldOriginProviderFn,
    transitional_bridge::{
        BRIDGE_MAGIC, BRIDGE_MAJOR, BRIDGE_MINOR, GuestFn, WaterCpuBridgeApi, publish_bridge,
    },
};

const MAIN: u32 = 0x200000;

unsafe extern "C" {
    fn hunter_sites_match() -> bool;
    fn water_shared_preflight() -> bool;
    fn water_guest_preflight() -> bool;
    fn abyssal_hunter_install() -> bool;
    fn abyssal_quest_access_install() -> bool;
    fn water_shared_sites_install() -> bool;
    fn swim_matches(actor: u32) -> bool;
    fn swim_select(actor: u32, value: &mut u16) -> u32;
    fn swim_enter(actor: u32, peer: bool, value: u16) -> bool;
    fn swim_resume(actor: u32, peer: bool, value: u16) -> bool;
    fn swim_update(actor: u32, input: &Input) -> u32;
    fn swim_exit(actor: u32, reason: ExitReason);
    fn swim_keep(actor: u32, group: u16, slot: u16) -> bool;
    fn swim_row(actor: u32, index: u32) -> *const [u32; 14];
    fn swim_factor(actor: u32, contact: u32) -> f32;
    fn swim_lens(actor: u32, elapsed: f32, lens: &mut CameraLens);
    fn swim_offset(actor: u32, elapsed: f32, eye: *const [f32; 3]) -> f32;
    fn swim_yaw(actor: u32) -> i32;
    fn abyssal_hunter_particle_released(unit: u32);
    fn water_rt_surface_query(point: *const f32, floor: *mut f32) -> i32;
    fn water_rt_ballista_loading() -> bool;

    fn water_shared_register(role: u32, layer: u32, cb: GuestFn) -> i32;
    fn water_shared_next_tramp(role: u32, layer: u32) -> Option<GuestFn>;
    fn water_shared_call_next(role: u32, layer: u32, cpu: *mut c_void);

    fn mhgu_guest_register(name: *const c_char, cb: GuestFn) -> u32;
    fn mhgu_guest_call_tramp(target: *const c_void, cpu: *mut c_void);
    fn mhgu_guest_lookup(pc: u32) -> Option<GuestFn>;
    fn mhgu_guest_original(cpu: *mut c_void, pc: u32);
    fn mhgu_guest_rt_dispatch(cpu: *mut c_void);
    fn mhgu_guest_alloc(bytes: u32) -> u32;
    fn mhgu_guest_log_str(text: *const c_char);
}

static WATER: ControllerGroup = ControllerGroup {
    matches: Some(swim_matches),
    select: Some(swim_select),
    ..ControllerGroup::new(u32::from_le_bytes(*b"M062"), 10)
};

static SWIM: HunterController = HunterController {
    slot: 0x81e0,
    enter: Some(swim_enter),
    resume: Some(swim_resume),
    keep_native: Some(swim_keep),
    attack_row: Some(swim_row),
    physical_factor: Some(swim_factor),
    camera_lens: Some(swim_lens),
    camera_offset: Some(swim_offset),
    camera_yaw: Some(swim_yaw),
    ..HunterController::new(&WATER, 1, swim_update, swim_exit)
};

// ---------------------------------------------------------------------------
// Core lifecycle state
// ---------------------------------------------------------------------------
static PUBLISH_ATTEMPTED: AtomicBool = AtomicBool::new(false);
static CORE_ATTEMPTED: AtomicBool = AtomicBool::new(false);
static CORE_RESULT: AtomicI32 = AtomicI32::new(WaterError::ServiceUnavailable as i32);
static CORE_READY: AtomicBool = AtomicBool::new(false);
#[unsafe(no_mangle)]
pub extern "C" fn water_core_ready() -> bool { CORE_READY.load(Ordering::Acquire) }
static UNLOCK_REGISTERED: AtomicBool = AtomicBool::new(false);

// ---------------------------------------------------------------------------
// Map registry (up to 16 maps, deduplicated, per-map isolated readiness)
// ---------------------------------------------------------------------------
const MAX_MAPS: usize = 16;
const MAX_MAP_CALLBACKS: usize = 8;

#[derive(Clone, Copy)]
struct MapEntry {
    used: bool,
    map_id: u8,
    area_count: u8,
    names: [*const c_char; LANGUAGE_SLOTS],
    attempted: bool,
    ready: bool,
    callbacks: [Option<MapReadyCallback>; MAX_MAP_CALLBACKS],
    callback_count: usize,
}

impl MapEntry {
    const EMPTY: Self = Self {
        used: false,
        map_id: 0,
        area_count: 0,
        names: [core::ptr::null(); LANGUAGE_SLOTS],
        attempted: false,
        ready: false,
        callbacks: [None; MAX_MAP_CALLBACKS],
        callback_count: 0,
    };
}

static mut MAPS: [MapEntry; MAX_MAPS] = [MapEntry::EMPTY; MAX_MAPS];
static STAGE_FLUSH_SCHEDULED: AtomicBool = AtomicBool::new(false);

unsafe fn cstr_eq(a: *const c_char, b: *const c_char) -> bool {
    if a == b {
        return true;
    }
    if a.is_null() || b.is_null() {
        return false;
    }
    unsafe { CStr::from_ptr(a) == CStr::from_ptr(b) }
}

unsafe fn map_names_eq(
    a: &[*const c_char; LANGUAGE_SLOTS],
    b: &[*const c_char; LANGUAGE_SLOTS],
) -> bool {
    for i in 0..LANGUAGE_SLOTS {
        if !unsafe { cstr_eq(a[i], b[i]) } {
            return false;
        }
    }
    true
}

extern "C" fn flush_pending_maps() {
    STAGE_FLUSH_SCHEDULED.store(false, Ordering::Release);
    let Some(stage) = StageManager::current() else {
        return;
    };
    ensure_unlock_registered();

    for idx in 0..MAX_MAPS {
        let (map_id, area_count, raw_names) = unsafe {
            let entry = &mut MAPS[idx];
            if !entry.used || entry.attempted {
                continue;
            }
            entry.attempted = true;
            (entry.map_id, entry.area_count, entry.names)
        };

        let mut names: [Option<&CStr>; LANGUAGE_SLOTS] = [None; LANGUAGE_SLOTS];
        for i in 0..LANGUAGE_SLOTS {
            if !raw_names[i].is_null() {
                names[i] = Some(unsafe { CStr::from_ptr(raw_names[i]) });
            }
        }

        let ok = match stage.register(MapId(map_id), area_count, names) {
            Ok(()) => true,
            Err(error) => {
                forge::log::prelude::error!(
                    "mhgu-water-runtime: map {map_id} registration failed: {error:?}"
                );
                false
            }
        };

        let mut pending_cbs = [None; MAX_MAP_CALLBACKS];
        let count;
        unsafe {
            let entry = &mut MAPS[idx];
            entry.ready = ok;
            count = entry.callback_count;
            for j in 0..count {
                pending_cbs[j] = entry.callbacks[j].take();
            }
            entry.callback_count = 0;
        }
        for cb in pending_cbs.iter().take(count).flatten() {
            cb(map_id, ok);
        }
    }
}

fn is_map_ready(map_id: u8) -> bool {
    unsafe {
        for i in 0..MAX_MAPS {
            if MAPS[i].used && MAPS[i].map_id == map_id {
                return MAPS[i].ready;
            }
        }
    }
    false
}

// ---------------------------------------------------------------------------
// Quest rule & readiness registry (single source of truth for Swim,
// WaterQuestAccess, and QuestManager::register_unlock)
// ---------------------------------------------------------------------------
const MAX_QUESTS: usize = 32;

#[derive(Clone, Copy)]
struct QuestEntry {
    used: bool,
    ready: bool,
    desc: QuestRuleDesc,
}

impl QuestEntry {
    const EMPTY: Self = Self {
        used: false,
        ready: false,
        desc: QuestRuleDesc {
            quest_id: 0,
            species_id: 0,
            map_id: 0,
            stage_mode: 0,
            env_kind: 0,
            start_area: 0,
            equip_policy: 0,
            motion_bank: 0,
            _pad: [0; 2],
            flags: 0,
        },
    };
}

static mut QUESTS: [QuestEntry; MAX_QUESTS] = [QuestEntry::EMPTY; MAX_QUESTS];
static QUEST_COUNT: AtomicUsize = AtomicUsize::new(0);

fn quest_desc_eq(a: &QuestRuleDesc, b: &QuestRuleDesc) -> bool {
    a.quest_id == b.quest_id
        && a.species_id == b.species_id
        && a.map_id == b.map_id
        && a.stage_mode == b.stage_mode
        && a.env_kind == b.env_kind
        && a.start_area == b.start_area
        && a.equip_policy == b.equip_policy
        && a.motion_bank == b.motion_bank
        && a.flags == b.flags
}

fn find_quest(qid: u32) -> Option<QuestEntry> {
    let n = QUEST_COUNT.load(Ordering::Acquire);
    unsafe {
        for i in 0..n {
            if QUESTS[i].used && QUESTS[i].desc.quest_id == qid {
                return Some(QUESTS[i]);
            }
        }
    }
    None
}

#[inline]
fn rd32(addr: u32) -> u32 {
    if addr < 4096 {
        return 0;
    }
    unsafe { (addr as *const u32).read_unaligned() }
}

#[inline]
fn rd8(addr: u32) -> u8 {
    if addr < 4096 {
        return 0;
    }
    unsafe { (addr as *const u8).read() }
}

fn current_gu_quest_id() -> u32 {
    let q = rd32(MAIN + 0x188ae38);
    let mut id = if q != 0 { rd32(q + 0xd68) } else { 0 };
    if id == 0 {
        let q2 = rd32(MAIN + 0x188ad90);
        id = if q2 != 0 { rd32(q2 + 0xe0) } else { 0 };
    }
    id
}

// Absence of an active water quest is ambiguous during load, transfer
// and teardown. Only a matching live descriptor confirms a land quest.
#[unsafe(no_mangle)]
pub extern "C" fn water_rt_confirmed_land() -> bool {
    if !water_core_ready() || !service::on_game_thread() {
        return false;
    }
    let id = current_gu_quest_id();
    // Legacy mixed land/water quest also uses the monster callbacks on land.
    if id == 0 || id == 11503 || find_quest(id).is_some() {
        return false;
    }
    let live = rd32(MAIN + 0x188ad90);
    if live == 0 || rd32(MAIN + 0x188ca48) == 0 {
        return false;
    }
    let desc = rd32(live + 164);
    if desc == 0 || rd32(desc + 8) != id {
        return false;
    }
    // Use the logical map, never the carrier. A registered map keeps the
    // full path even when its ready flag is clear or a quest alias is used.
    let map = rd8(desc + 16);
    if map == 0 || map == 0xff {
        return false;
    }
    unsafe {
        for i in 0..MAX_MAPS {
            if MAPS[i].used && MAPS[i].map_id == map {
                return false;
            }
        }
    }
    true
}

fn current_active_water_quest() -> Option<QuestEntry> {
    let id = current_gu_quest_id();
    if id == 0 {
        return None;
    }
    let entry = find_quest(id)?;
    if !water_core_ready() || !entry.ready { return None; }
    let live = rd32(MAIN + 0x188ad90);
    let desc = if live != 0 { rd32(live + 164) } else { 0 };
    let stage = rd32(MAIN + 0x188ca48);
    if desc == 0 || stage == 0 {
        return None;
    }
    if rd32(desc + 8) != id {
        return None;
    }
    if rd8(desc + 16) != entry.desc.map_id {
        return None;
    }
    if (rd32(stage + 0x48) & 255) as u8 != entry.desc.stage_mode {
        return None;
    }
    Some(entry)
}

extern "C" fn water_quest_unlock(quest_number: u32) -> UnlockDecision {
    if let Some(entry) = find_quest(quest_number) {
        if !entry.ready || !CORE_READY.load(Ordering::Acquire) {
            return UnlockDecision::Locked;
        }
    }
    UnlockDecision::Native
}

fn ensure_unlock_registered() {
    if UNLOCK_REGISTERED.load(Ordering::Acquire) {
        return;
    }
    if let Some(qm) = QuestManager::current() {
        if qm.register_unlock(water_quest_unlock).is_ok() {
            UNLOCK_REGISTERED.store(true, Ordering::Release);
        }
    }
}

// ---------------------------------------------------------------------------
// Equipment checks (owned by framework, shared by WaterSwim & WaterQuestAccess)
// ---------------------------------------------------------------------------
#[unsafe(no_mangle)]
pub extern "C" fn abyssal_equipped_weapon() -> u32 {
    match WeaponRegistry::current().and_then(|registry| registry.equipped()) {
        Some(EquippedWeapon::Native(kind)) => u32::from(kind.gu_id()),
        Some(EquippedWeapon::Custom(id)) => id.style_key(),
        None => u32::MAX,
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn abyssal_water_weapon_allowed() -> bool {
    matches!(
        WeaponRegistry::current().and_then(|registry| registry.equipped()),
        Some(EquippedWeapon::Native(kind)) if matches!(kind.gu_id(), 0..=4 | 6..=12)
    )
}

#[unsafe(no_mangle)]
pub extern "C" fn dire_shore_style(key: u32) -> bool {
    matches!(key, 0x10010 | 0x10011 | 0x10012) // Magnet Spike, Tonfa, Accel Axe
}

#[unsafe(no_mangle)]
pub extern "C" fn dire_land_weapon() -> bool {
    match WeaponRegistry::current().and_then(|registry| registry.equipped()) {
        Some(EquippedWeapon::Native(kind)) => {
            mhgu_sdk::weapon::native::is_supported_native_kind(kind)
        }
        Some(EquippedWeapon::Custom(id)) => dire_shore_style(id.style_key()),
        None => false,
    }
}

// ---------------------------------------------------------------------------
// C query exports for WaterSwim.c & WaterQuestAccess.c
// ---------------------------------------------------------------------------
#[unsafe(no_mangle)]
pub extern "C" fn water_rt_quest_is_ruins(qid: u32) -> bool {
    find_quest(qid).is_some_and(|e| e.desc.env_kind == WaterEnvKind::Ruins as u8)
}

#[unsafe(no_mangle)]
pub extern "C" fn water_rt_quest_is_tainted(qid: u32) -> bool {
    find_quest(qid).is_some_and(|e| e.desc.env_kind == WaterEnvKind::TaintedSea as u8)
}

#[unsafe(no_mangle)]
pub extern "C" fn water_rt_quest_active() -> bool {
    current_active_water_quest().is_some()
}

#[unsafe(no_mangle)]
pub extern "C" fn water_rt_quest_motion_bank(qid: u32) -> u8 {
    find_quest(qid).map_or(WaterMotionBank::SwCe as u8, |e| e.desc.motion_bank)
}

#[unsafe(no_mangle)]
pub extern "C" fn water_rt_quest_giant_hurt(qid: u32) -> bool {
    find_quest(qid).is_some_and(|e| (e.desc.flags & QUEST_FLAG_GIANT_HURT_RECOVERY) != 0)
}

#[unsafe(no_mangle)]
pub extern "C" fn water_rt_species_giant_camera(species: u32) -> bool {
    let n = QUEST_COUNT.load(Ordering::Acquire);
    unsafe {
        for i in 0..n {
            let e = &QUESTS[i];
            if e.used
                && e.desc.species_id == species
                && (e.desc.flags & QUEST_FLAG_GIANT_CAMERA) != 0
            {
                return true;
            }
        }
    }
    false
}

#[unsafe(no_mangle)]
pub extern "C" fn water_rt_quest_is_registered(qid: u32) -> bool {
    find_quest(qid).is_some()
}

#[unsafe(no_mangle)]
pub extern "C" fn water_rt_quest_no_palico(qid: u32) -> bool {
    find_quest(qid).is_some_and(|e| (e.desc.flags & QUEST_FLAG_NO_PALICO) != 0)
}

#[unsafe(no_mangle)]
pub extern "C" fn water_rt_quest_allow_entry(qid: u32) -> bool {
    let Some(entry) = find_quest(qid) else {
        return false;
    };
    if !entry.ready || !CORE_READY.load(Ordering::Acquire) {
        return false;
    }
    if entry.desc.equip_policy == WaterEquipPolicy::ShoreAndSwim as u8 {
        dire_land_weapon()
    } else {
        abyssal_water_weapon_allowed()
    }
}

// ---------------------------------------------------------------------------
// Provider registries (priority-sorted, no locks held across external calls)
// ---------------------------------------------------------------------------
const MAX_PROVIDERS: usize = 16;

#[derive(Clone, Copy)]
struct ShellEntry {
    priority: u32,
    cb: Option<ShellProviderFn>,
}
static mut SHELL_PROVIDERS: [ShellEntry; MAX_PROVIDERS] = [ShellEntry {
    priority: 0,
    cb: None,
}; MAX_PROVIDERS];
static SHELL_PROVIDER_COUNT: AtomicUsize = AtomicUsize::new(0);

#[derive(Clone, Copy)]
struct WorldOriginEntry {
    priority: u32,
    cb: Option<WorldOriginProviderFn>,
}
static mut WORLD_ORIGIN_PROVIDERS: [WorldOriginEntry; MAX_PROVIDERS] = [WorldOriginEntry {
    priority: 0,
    cb: None,
}; MAX_PROVIDERS];
static WORLD_ORIGIN_COUNT: AtomicUsize = AtomicUsize::new(0);

#[derive(Clone, Copy)]
struct CameraEntry {
    priority: u32,
    cb: Option<CameraObserverFn>,
}
static mut CAMERA_OBSERVERS: [CameraEntry; MAX_PROVIDERS] = [CameraEntry {
    priority: 0,
    cb: None,
}; MAX_PROVIDERS];
static CAMERA_OBSERVER_COUNT: AtomicUsize = AtomicUsize::new(0);

#[derive(Clone, Copy)]
struct ParticleEntry {
    priority: u32,
    cb: Option<ParticleReleaseFn>,
}
static mut PARTICLE_OBSERVERS: [ParticleEntry; MAX_PROVIDERS] = [ParticleEntry {
    priority: 0,
    cb: None,
}; MAX_PROVIDERS];
static PARTICLE_OBSERVER_COUNT: AtomicUsize = AtomicUsize::new(0);

static mut QUEST_EXIT_OBSERVERS: [Option<QuestExitFn>; MAX_PROVIDERS] = [None; MAX_PROVIDERS];
static QUEST_EXIT_COUNT: AtomicUsize = AtomicUsize::new(0);

// ---------------------------------------------------------------------------
// Dispatch callbacks invoked by water_shared_sites.c, WaterSwim.c, and SDK
// ---------------------------------------------------------------------------
#[unsafe(no_mangle)]
pub extern "C" fn water_rt_select_shell(request: u32, native_root: u32) -> u32 {
    if !water_core_ready() { return native_root; }
    let family = rd32(request + 4);
    if family < 230 || family > 231 {
        return native_root;
    }
    let actor = rd32(request + 12);
    if actor == 0 {
        return native_root;
    }
    let n = SHELL_PROVIDER_COUNT.load(Ordering::Acquire);
    for i in 0..n {
        let cb = unsafe { SHELL_PROVIDERS[i].cb };
        if let Some(f) = cb {
            let mut out = ShellResult {
                status: ShellStatus::Unclaimed as u32,
                root: 0,
            };
            unsafe { f(actor, family, request, &mut out) };
            if out.status == ShellStatus::Ready as u32 {
                return out.root;
            }
            if out.status == ShellStatus::Pending as u32 {
                return 0;
            }
        }
    }
    native_root
}

#[unsafe(no_mangle)]
pub extern "C" fn water_rt_on_quest_exit() {
    let en = QUEST_EXIT_COUNT.load(Ordering::Acquire);
    for i in 0..en {
        if let Some(cb) = unsafe { QUEST_EXIT_OBSERVERS[i] } {
            unsafe { cb() };
        }
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn water_rt_world_origin(parent: u32, child: u32) -> u32 {
    let n = WORLD_ORIGIN_COUNT.load(Ordering::Acquire);
    for i in 0..n {
        if let Some(f) = unsafe { WORLD_ORIGIN_PROVIDERS[i].cb } {
            let origin = unsafe { f(parent, child) };
            if origin != 0 {
                return origin;
            }
        }
    }
    0
}

#[unsafe(no_mangle)]
pub extern "C" fn water_rt_dispatch_camera_event(camera: u32, reset: u32) {
    if !water_core_ready() { return; }
    let n = CAMERA_OBSERVER_COUNT.load(Ordering::Acquire);
    for i in 0..n {
        if let Some(f) = unsafe { CAMERA_OBSERVERS[i].cb } {
            unsafe { f(camera, reset) };
        }
    }
}

extern "C" fn runtime_particle_released(unit: u32) {
    if !water_core_ready() { return; }
    let n = PARTICLE_OBSERVER_COUNT.load(Ordering::Acquire);
    for i in 0..n {
        if let Some(f) = unsafe { PARTICLE_OBSERVERS[i].cb } {
            unsafe { f(unit) };
        }
    }
    unsafe { abyssal_hunter_particle_released(unit) };
}

// ---------------------------------------------------------------------------
// Public WaterRuntimeV1 API implementations
// ---------------------------------------------------------------------------
unsafe extern "C" fn api_activate_core() -> i32 {
    if !service::on_game_thread() {
        return WaterError::NotOnGameThread as i32;
    }
    if CORE_ATTEMPTED.swap(true, Ordering::AcqRel) {
        return CORE_RESULT.load(Ordering::Acquire);
    }
    // Registration is one-shot. All persistent callbacks defer until the release store.
    ensure_unlock_registered();
    let failed = if !UNLOCK_REGISTERED.load(Ordering::Acquire) {
        Some("quest unlock")
    } else if !unsafe { water_guest_preflight() && hunter_sites_match() && water_shared_preflight() } {
        Some("original instructions or capacity")
    } else if !particle::observe_release(runtime_particle_released) {
        Some("particle release")
    } else if !unsafe { SWIM.register() } {
        Some("SWIM")
    } else if !unsafe { abyssal_quest_access_install() } {
        Some("quest access")
    } else if !unsafe { abyssal_hunter_install() } {
        Some("hunter")
    } else if !unsafe { water_shared_sites_install() } {
        Some("shared sites")
    } else { None };
    if let Some(step) = failed {
        forge::log::prelude::error!("mhgu-water-runtime: core water initialization failed at {step}");
        CORE_RESULT.store(WaterError::DependencyFailed as i32, Ordering::Release);
        return WaterError::DependencyFailed as i32;
    }
    CORE_READY.store(true, Ordering::Release);
    CORE_RESULT.store(WaterError::Ok as i32, Ordering::Release);
    WaterError::Ok as i32
}

unsafe extern "C" fn api_register_map(
    desc: *const MapDesc,
    on_ready: Option<MapReadyCallback>,
) -> i32 {
    if !service::on_game_thread() {
        return WaterError::NotOnGameThread as i32;
    }
    if desc.is_null() {
        return WaterError::InvalidArgument as i32;
    }
    let d = unsafe { *desc };
    if d.map_id < 28 || d.map_id > 99 || d.area_count == 0 || d.area_count > 13 {
        return WaterError::InvalidArgument as i32;
    }

    let mut immediate_ready: Option<(u8, bool)> = None;

    unsafe {
        for i in 0..MAX_MAPS {
            if MAPS[i].used && MAPS[i].map_id == d.map_id {
                if MAPS[i].area_count != d.area_count || !map_names_eq(&MAPS[i].names, &d.names) {
                    return WaterError::Conflict as i32;
                }
                if let Some(cb) = on_ready {
                    if MAPS[i].attempted {
                        immediate_ready = Some((d.map_id, MAPS[i].ready));
                    } else if MAPS[i].callback_count < MAX_MAP_CALLBACKS {
                        let c = MAPS[i].callback_count;
                        MAPS[i].callbacks[c] = Some(cb);
                        MAPS[i].callback_count = c + 1;
                    } else {
                        return WaterError::CapacityFull as i32;
                    }
                }
                if let Some((mid, ok)) = immediate_ready {
                    if let Some(cb) = on_ready {
                        cb(mid, ok);
                    }
                }
                return WaterError::Ok as i32;
            }
        }

        let mut slot = None;
        for i in 0..MAX_MAPS {
            if !MAPS[i].used {
                slot = Some(i);
                break;
            }
        }
        let Some(idx) = slot else {
            return WaterError::CapacityFull as i32;
        };
        MAPS[idx] = MapEntry {
            used: true,
            map_id: d.map_id,
            area_count: d.area_count,
            names: d.names,
            attempted: false,
            ready: false,
            callbacks: [None; MAX_MAP_CALLBACKS],
            callback_count: 0,
        };
        if let Some(cb) = on_ready {
            MAPS[idx].callbacks[0] = Some(cb);
            MAPS[idx].callback_count = 1;
        }
    }

    if !STAGE_FLUSH_SCHEDULED.swap(true, Ordering::AcqRel) {
        mhgu_sdk::stage::when_ready(flush_pending_maps);
    }
    WaterError::Ok as i32
}

unsafe extern "C" fn api_map_ready(map_id: u8) -> bool {
    is_map_ready(map_id)
}

unsafe extern "C" fn api_register_quest(desc: *const QuestRuleDesc, out_handle: *mut u32) -> i32 {
    if !service::on_game_thread() {
        return WaterError::NotOnGameThread as i32;
    }
    if desc.is_null() || out_handle.is_null() {
        return WaterError::InvalidArgument as i32;
    }
    let d = unsafe { *desc };
    if d.quest_id < 10_000_000
        || d.map_id < 28
        || (d.env_kind != WaterEnvKind::Ruins as u8
            && d.env_kind != WaterEnvKind::TaintedSea as u8)
        || (d.equip_policy != WaterEquipPolicy::Swim12 as u8
            && d.equip_policy != WaterEquipPolicy::ShoreAndSwim as u8)
        || (d.motion_bank != WaterMotionBank::Sw07 as u8
            && d.motion_bank != WaterMotionBank::SwCe as u8
            && d.motion_bank != WaterMotionBank::Sw14 as u8)
    {
        return WaterError::InvalidArgument as i32;
    }

    let n = QUEST_COUNT.load(Ordering::Acquire);
    unsafe {
        for i in 0..n {
            if QUESTS[i].used && QUESTS[i].desc.quest_id == d.quest_id {
                if quest_desc_eq(&QUESTS[i].desc, &d) {
                    *out_handle = (i + 1) as u32;
                    return WaterError::Ok as i32;
                }
                return WaterError::Conflict as i32;
            }
        }
        if n >= MAX_QUESTS {
            return WaterError::CapacityFull as i32;
        }
        QUESTS[n] = QuestEntry {
            used: true,
            ready: false,
            desc: d,
        };
        QUEST_COUNT.store(n + 1, Ordering::Release);
        *out_handle = (n + 1) as u32;
    }
    WaterError::Ok as i32
}

unsafe extern "C" fn api_set_quest_ready(handle: u32, ready: bool) -> i32 {
    if !service::on_game_thread() {
        return WaterError::NotOnGameThread as i32;
    }
    let idx = handle.wrapping_sub(1) as usize;
    let n = QUEST_COUNT.load(Ordering::Acquire);
    if handle == 0 || idx >= n {
        return WaterError::InvalidArgument as i32;
    }
    unsafe {
        if !QUESTS[idx].used {
            return WaterError::InvalidArgument as i32;
        }
        if ready && (!CORE_READY.load(Ordering::Acquire) || !is_map_ready(QUESTS[idx].desc.map_id))
        {
            return WaterError::DependencyFailed as i32;
        }
        QUESTS[idx].ready = ready;
    }
    WaterError::Ok as i32
}

unsafe extern "C" fn api_is_quest_ready(quest_id: u32) -> bool {
    CORE_READY.load(Ordering::Acquire) && find_quest(quest_id).is_some_and(|e| e.ready)
}

unsafe extern "C" fn api_active_quest_snapshot(out: *mut QuestSnapshot) -> i32 {
    if out.is_null() {
        return WaterError::InvalidArgument as i32;
    }
    let snap = match current_active_water_quest() {
        Some(e) => QuestSnapshot {
            active: 1,
            env_kind: e.desc.env_kind,
            map_id: e.desc.map_id,
            stage_mode: e.desc.stage_mode,
            quest_id: e.desc.quest_id,
            species_id: e.desc.species_id,
            flags: e.desc.flags,
        },
        None => QuestSnapshot::default(),
    };
    unsafe { *out = snap };
    WaterError::Ok as i32
}

unsafe extern "C" fn api_query_surface(point: *const [f32; 3], out: *mut SurfaceSample) -> i32 {
    if point.is_null() || out.is_null() {
        return WaterError::InvalidArgument as i32;
    }
    if !CORE_READY.load(Ordering::Acquire) {
        unsafe {
            *out = SurfaceSample {
                kind: -1,
                floor_y: 0.0,
            };
        }
        return WaterError::DependencyFailed as i32;
    }
    let mut floor = 0.0f32;
    let kind = unsafe { water_rt_surface_query((*point).as_ptr(), &mut floor) };
    unsafe {
        *out = SurfaceSample {
            kind,
            floor_y: floor,
        };
    }
    WaterError::Ok as i32
}

unsafe extern "C" fn api_is_ballista_loading() -> bool {
    CORE_READY.load(Ordering::Acquire) && unsafe { water_rt_ballista_loading() }
}

unsafe extern "C" fn api_register_shell_provider(priority: u32, cb: ShellProviderFn) -> i32 {
    if !service::on_game_thread() {
        return WaterError::NotOnGameThread as i32;
    }
    let n = SHELL_PROVIDER_COUNT.load(Ordering::Acquire);
    unsafe {
        for i in 0..n {
            if SHELL_PROVIDERS[i].cb.map(|f| f as usize) == Some(cb as usize) {
                return WaterError::Ok as i32;
            }
        }
        if n >= MAX_PROVIDERS {
            return WaterError::CapacityFull as i32;
        }
        let mut pos = n;
        while pos > 0 && SHELL_PROVIDERS[pos - 1].priority > priority {
            SHELL_PROVIDERS[pos] = SHELL_PROVIDERS[pos - 1];
            pos -= 1;
        }
        SHELL_PROVIDERS[pos] = ShellEntry {
            priority,
            cb: Some(cb),
        };
        SHELL_PROVIDER_COUNT.store(n + 1, Ordering::Release);
    }
    WaterError::Ok as i32
}

unsafe extern "C" fn api_register_music_provider(_desc: *const MusicProviderDesc) -> i32 {
    // WR02: battle and event BGM routing migrated to official SDK BGM1; legacy hooks retired.
    WaterError::DependencyFailed as i32
}

unsafe extern "C" fn api_register_world_origin_provider(
    priority: u32,
    cb: WorldOriginProviderFn,
) -> i32 {
    if !service::on_game_thread() {
        return WaterError::NotOnGameThread as i32;
    }
    let n = WORLD_ORIGIN_COUNT.load(Ordering::Acquire);
    unsafe {
        for i in 0..n {
            if WORLD_ORIGIN_PROVIDERS[i].cb.map(|f| f as usize) == Some(cb as usize) {
                return WaterError::Ok as i32;
            }
        }
        if n >= MAX_PROVIDERS {
            return WaterError::CapacityFull as i32;
        }
        let mut pos = n;
        while pos > 0 && WORLD_ORIGIN_PROVIDERS[pos - 1].priority > priority {
            WORLD_ORIGIN_PROVIDERS[pos] = WORLD_ORIGIN_PROVIDERS[pos - 1];
            pos -= 1;
        }
        WORLD_ORIGIN_PROVIDERS[pos] = WorldOriginEntry {
            priority,
            cb: Some(cb),
        };
        WORLD_ORIGIN_COUNT.store(n + 1, Ordering::Release);
    }
    WaterError::Ok as i32
}

unsafe extern "C" fn api_register_camera_observer(priority: u32, cb: CameraObserverFn) -> i32 {
    if !service::on_game_thread() {
        return WaterError::NotOnGameThread as i32;
    }
    let n = CAMERA_OBSERVER_COUNT.load(Ordering::Acquire);
    unsafe {
        for i in 0..n {
            if CAMERA_OBSERVERS[i].cb.map(|f| f as usize) == Some(cb as usize) {
                return WaterError::Ok as i32;
            }
        }
        if n >= MAX_PROVIDERS {
            return WaterError::CapacityFull as i32;
        }
        let mut pos = n;
        while pos > 0 && CAMERA_OBSERVERS[pos - 1].priority > priority {
            CAMERA_OBSERVERS[pos] = CAMERA_OBSERVERS[pos - 1];
            pos -= 1;
        }
        CAMERA_OBSERVERS[pos] = CameraEntry {
            priority,
            cb: Some(cb),
        };
        CAMERA_OBSERVER_COUNT.store(n + 1, Ordering::Release);
    }
    WaterError::Ok as i32
}

unsafe extern "C" fn api_register_particle_release_observer(
    priority: u32,
    cb: ParticleReleaseFn,
) -> i32 {
    if !service::on_game_thread() {
        return WaterError::NotOnGameThread as i32;
    }
    let n = PARTICLE_OBSERVER_COUNT.load(Ordering::Acquire);
    unsafe {
        for i in 0..n {
            if PARTICLE_OBSERVERS[i].cb.map(|f| f as usize) == Some(cb as usize) {
                return WaterError::Ok as i32;
            }
        }
        if n >= MAX_PROVIDERS {
            return WaterError::CapacityFull as i32;
        }
        let mut pos = n;
        while pos > 0 && PARTICLE_OBSERVERS[pos - 1].priority > priority {
            PARTICLE_OBSERVERS[pos] = PARTICLE_OBSERVERS[pos - 1];
            pos -= 1;
        }
        PARTICLE_OBSERVERS[pos] = ParticleEntry {
            priority,
            cb: Some(cb),
        };
        PARTICLE_OBSERVER_COUNT.store(n + 1, Ordering::Release);
    }
    WaterError::Ok as i32
}

unsafe extern "C" fn api_register_quest_exit_observer(cb: QuestExitFn) -> i32 {
    if !service::on_game_thread() {
        return WaterError::NotOnGameThread as i32;
    }
    let n = QUEST_EXIT_COUNT.load(Ordering::Acquire);
    unsafe {
        for i in 0..n {
            if QUEST_EXIT_OBSERVERS[i].map(|f| f as usize) == Some(cb as usize) {
                return WaterError::Ok as i32;
            }
        }
        if n >= MAX_PROVIDERS {
            return WaterError::CapacityFull as i32;
        }
        QUEST_EXIT_OBSERVERS[n] = Some(cb);
        QUEST_EXIT_COUNT.store(n + 1, Ordering::Release);
    }
    WaterError::Ok as i32
}

// ---------------------------------------------------------------------------
// Static service tables
// ---------------------------------------------------------------------------
static RUNTIME_API: WaterRuntimeApi = WaterRuntimeApi {
    magic: WATER_API_MAGIC,
    major: WATER_API_MAJOR,
    minor: WATER_API_MINOR,
    size: core::mem::size_of::<WaterRuntimeApi>() as u32,
    capabilities: CAP_CORE
        | CAP_SHARED_DISPATCH
        | CAP_SHELL_ROUTER
        | CAP_SURFACE_QUERY
        | CAP_CAMERA_ROUTER
        | CAP_WORLD_ORIGIN
        | CAP_PARTICLE_OBSERVE,
    activate_core: api_activate_core,
    register_map: api_register_map,
    map_ready: api_map_ready,
    register_quest: api_register_quest,
    set_quest_ready: api_set_quest_ready,
    is_quest_ready: api_is_quest_ready,
    active_quest_snapshot: api_active_quest_snapshot,
    query_surface: api_query_surface,
    is_ballista_loading: api_is_ballista_loading,
    register_shell_provider: api_register_shell_provider,
    register_music_provider: api_register_music_provider,
    register_world_origin_provider: api_register_world_origin_provider,
    register_camera_observer: api_register_camera_observer,
    register_particle_release_observer: api_register_particle_release_observer,
    register_quest_exit_observer: api_register_quest_exit_observer,
};

static CPU_BRIDGE_API: WaterCpuBridgeApi = WaterCpuBridgeApi {
    magic: BRIDGE_MAGIC,
    major: BRIDGE_MAJOR,
    minor: BRIDGE_MINOR,
    size: core::mem::size_of::<WaterCpuBridgeApi>() as u32,
    register_shared_hook: water_shared_register,
    shared_next_tramp: water_shared_next_tramp,
    call_shared_next: water_shared_call_next,
    alloc_cpu_stub: mhgu_guest_register,
    call_tramp: mhgu_guest_call_tramp,
    guest_lookup: mhgu_guest_lookup,
    guest_original: mhgu_guest_original,
    guest_rt_dispatch: mhgu_guest_rt_dispatch,
    guest_alloc: mhgu_guest_alloc,
    guest_log: mhgu_guest_log_str,
};

extern "C" fn on_controller_ready() {
    if PUBLISH_ATTEMPTED.swap(true, Ordering::AcqRel) {
        return;
    }
    if !unsafe { publish_bridge(&CPU_BRIDGE_API) } {
        forge::log::prelude::error!("mhgu-water-runtime: failed to publish WaterCpuBridgeV1");
        return;
    }
    if !unsafe { mhgu_water_api::publish_runtime(&RUNTIME_API) } {
        forge::log::prelude::error!("mhgu-water-runtime: failed to publish WaterRuntimeV1");
        return;
    }
    forge::log::prelude::info!(
        "mhgu-water-runtime: published WaterRuntimeV1 (v{}.{}) + WaterCpuBridgeV1",
        WATER_API_MAJOR,
        WATER_API_MINOR
    );
}

#[forge::entry]
fn start() {
    controller::when_ready(on_controller_ready);
}
