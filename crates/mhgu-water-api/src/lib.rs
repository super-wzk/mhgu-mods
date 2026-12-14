//! Thin, versioned `no_std` interface declarations and client wrappers for
//! `mhgu-water-runtime.nro`.
//!
//! This crate contains no static hook tables, no process-level gameplay state,
//! and no copy of `mhgu-sdk-runtime`. All cross-NRO structs use fixed `repr(C)`
//! layouts and explicit error codes; floating-point coordinates cross the ABI
//! by pointer only.
#![no_std]

use core::{
    ffi::{CStr, c_char, c_void},
    marker::PhantomData,
};

pub const WATER_API_NAME: &CStr = c"mhgu::WaterRuntimeV1";
pub const WATER_API_MAGIC: u32 = u32::from_le_bytes(*b"WRT1");
pub const WATER_API_MAJOR: u16 = 1;
pub const WATER_API_MINOR: u16 = 0;

pub const WATER_STARTUP_NAME: &CStr = c"mhgu::WaterRuntimeV1Startup";
pub const WATER_STARTUP_MAGIC: u32 = u32::from_le_bytes(*b"WRS1");

pub const CAP_CORE: u64 = 1 << 0;
pub const CAP_SHARED_DISPATCH: u64 = 1 << 1;
pub const CAP_SHELL_ROUTER: u64 = 1 << 2;
pub const CAP_MUSIC_ROUTER: u64 = 1 << 3;
pub const CAP_SURFACE_QUERY: u64 = 1 << 4;
pub const CAP_CAMERA_ROUTER: u64 = 1 << 5;
pub const CAP_WORLD_ORIGIN: u64 = 1 << 6;
pub const CAP_PARTICLE_OBSERVE: u64 = 1 << 7;

pub const QUEST_FLAG_NO_PALICO: u32 = 1 << 0;
pub const QUEST_FLAG_GIANT_CAMERA: u32 = 1 << 1;
pub const QUEST_FLAG_GIANT_HURT_RECOVERY: u32 = 1 << 2;

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(i32)]
pub enum WaterError {
    Ok = 0,
    ServiceUnavailable = -1,
    VersionMismatch = -2,
    InvalidArgument = -3,
    Conflict = -4,
    CapacityFull = -5,
    DependencyFailed = -6,
    NotOnGameThread = -7,
}

impl WaterError {
    pub const fn from_code(code: i32) -> Result<(), Self> {
        match code {
            0 => Ok(()),
            -1 => Err(Self::ServiceUnavailable),
            -2 => Err(Self::VersionMismatch),
            -3 => Err(Self::InvalidArgument),
            -4 => Err(Self::Conflict),
            -5 => Err(Self::CapacityFull),
            -6 => Err(Self::DependencyFailed),
            -7 => Err(Self::NotOnGameThread),
            _ => Err(Self::ServiceUnavailable),
        }
    }
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum WaterEnvKind {
    None = 0,
    Ruins = 1,
    TaintedSea = 2,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum WaterEquipPolicy {
    Swim12 = 1,
    ShoreAndSwim = 2,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum WaterMotionBank {
    Sw07 = 1,
    SwCe = 2,
    Sw14 = 3,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(transparent)]
pub struct QuestHandle(pub u32);

#[repr(C)]
#[derive(Clone, Copy)]
pub struct MapDesc {
    pub map_id: u8,
    pub area_count: u8,
    pub _pad: [u8; 2],
    pub names: [*const c_char; 9],
}

impl MapDesc {
    pub const fn new(map_id: u8, area_count: u8, names: [Option<&'static CStr>; 9]) -> Self {
        let mut raw = [core::ptr::null(); 9];
        let mut i = 0;
        while i < 9 {
            if let Some(s) = names[i] {
                raw[i] = s.as_ptr();
            }
            i += 1;
        }
        Self {
            map_id,
            area_count,
            _pad: [0; 2],
            names: raw,
        }
    }
}

pub type MapReadyCallback = extern "C" fn(map_id: u8, ok: bool);

#[repr(C)]
#[derive(Clone, Copy)]
pub struct QuestRuleDesc {
    pub quest_id: u32,
    pub species_id: u32,
    pub map_id: u8,
    pub stage_mode: u8,
    pub env_kind: u8,
    pub start_area: u8,
    pub equip_policy: u8,
    pub motion_bank: u8,
    pub _pad: [u8; 2],
    pub flags: u32,
}

#[repr(C)]
#[derive(Clone, Copy, Debug, Default)]
pub struct QuestSnapshot {
    pub active: u8,
    pub env_kind: u8,
    pub map_id: u8,
    pub stage_mode: u8,
    pub quest_id: u32,
    pub species_id: u32,
    pub flags: u32,
}

#[repr(C)]
#[derive(Clone, Copy, Debug, Default)]
pub struct SurfaceSample {
    /// `-1` unknown, `0` water, `1` dry land.
    pub kind: i32,
    pub floor_y: f32,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u32)]
pub enum ShellStatus {
    Unclaimed = 0,
    Pending = 1,
    Ready = 2,
}

#[repr(C)]
#[derive(Clone, Copy, Debug, Default)]
pub struct ShellResult {
    pub status: u32,
    pub root: u32,
}

pub type ShellProviderFn =
    unsafe extern "C" fn(actor: u32, family: u32, request: u32, out: *mut ShellResult);
pub type MusicTrackSelectFn = unsafe extern "C" fn(boss: u32) -> u32;
pub type WorldOriginProviderFn = unsafe extern "C" fn(parent: u32, child: u32) -> u32;
pub type CameraObserverFn = unsafe extern "C" fn(camera: u32, reset: u32);
pub type ParticleReleaseFn = unsafe extern "C" fn(unit: u32);
pub type QuestExitFn = unsafe extern "C" fn();

#[repr(C)]
#[derive(Clone, Copy)]
pub struct MusicProviderDesc {
    pub priority: u32,
    pub quest_id: u32,
    pub quest_id_alt: u32,
    pub species_id: u32,
    pub min_track_id: u32,
    pub max_track_id: u32,
    pub resource_hash: u32,
    pub type_hash: u32,
    pub select_track: Option<MusicTrackSelectFn>,
}

#[repr(C)]
pub struct WaterRuntimeApi {
    pub magic: u32,
    pub major: u16,
    pub minor: u16,
    pub size: u32,
    pub capabilities: u64,
    pub activate_core: unsafe extern "C" fn() -> i32,
    pub register_map: unsafe extern "C" fn(*const MapDesc, Option<MapReadyCallback>) -> i32,
    pub map_ready: unsafe extern "C" fn(u8) -> bool,
    pub register_quest: unsafe extern "C" fn(*const QuestRuleDesc, *mut u32) -> i32,
    pub set_quest_ready: unsafe extern "C" fn(u32, bool) -> i32,
    pub is_quest_ready: unsafe extern "C" fn(u32) -> bool,
    pub active_quest_snapshot: unsafe extern "C" fn(*mut QuestSnapshot) -> i32,
    pub query_surface: unsafe extern "C" fn(*const [f32; 3], *mut SurfaceSample) -> i32,
    pub is_ballista_loading: unsafe extern "C" fn() -> bool,
    pub register_shell_provider: unsafe extern "C" fn(u32, ShellProviderFn) -> i32,
    pub register_music_provider: unsafe extern "C" fn(*const MusicProviderDesc) -> i32,
    pub register_world_origin_provider: unsafe extern "C" fn(u32, WorldOriginProviderFn) -> i32,
    pub register_camera_observer: unsafe extern "C" fn(u32, CameraObserverFn) -> i32,
    pub register_particle_release_observer: unsafe extern "C" fn(u32, ParticleReleaseFn) -> i32,
    pub register_quest_exit_observer: unsafe extern "C" fn(QuestExitFn) -> i32,
}

#[repr(C)]
pub struct WaterStartupQueue {
    pub enqueue: extern "C" fn(extern "C" fn()),
    pub drain: extern "C" fn(),
}

#[cfg(all(target_arch = "arm", target_endian = "little"))]
mod client {
    use super::*;
    use core::sync::atomic::{AtomicUsize, Ordering};
    use mhgu_sdk::service;

    const MAX_WAITING: usize = 16;
    static mut WAITING: [Option<extern "C" fn()>; MAX_WAITING] = [None; MAX_WAITING];
    static WAITING_LEN: AtomicUsize = AtomicUsize::new(0);

    extern "C" fn local_enqueue(init: extern "C" fn()) {
        let len = WAITING_LEN.load(Ordering::Acquire);
        if len >= MAX_WAITING {
            return;
        }
        unsafe {
            for i in 0..len {
                if WAITING[i].map(|f| f as usize) == Some(init as usize) {
                    return;
                }
            }
            WAITING[len] = Some(init);
        }
        WAITING_LEN.store(len + 1, Ordering::Release);
    }

    extern "C" fn local_drain() {
        let len = WAITING_LEN.swap(0, Ordering::AcqRel);
        for i in 0..len {
            let cb = unsafe { WAITING[i].take() };
            if let Some(f) = cb {
                f();
            }
        }
    }

    static LOCAL_STARTUP: WaterStartupQueue = WaterStartupQueue {
        enqueue: local_enqueue,
        drain: local_drain,
    };

    /// Game-thread handle to `mhgu-water-runtime.nro`.
    #[derive(Clone, Copy)]
    pub struct WaterRuntime(&'static WaterRuntimeApi, PhantomData<*const ()>);

    impl WaterRuntime {
        /// Acquire the version-checked water runtime service on GU's game thread.
        pub fn current() -> Option<Self> {
            let api = unsafe {
                service::find_on_game_thread::<WaterRuntimeApi>(WATER_API_NAME, WATER_API_MAGIC)
            }?;
            if api.magic != WATER_API_MAGIC
                || api.major != WATER_API_MAJOR
                || (api.size as usize) < core::mem::size_of::<WaterRuntimeApi>()
            {
                return None;
            }
            Some(Self(api, PhantomData))
        }

        pub fn raw(&self) -> &'static WaterRuntimeApi {
            self.0
        }

        pub fn capabilities(&self) -> u64 {
            self.0.capabilities
        }

        pub fn activate_core(&self) -> Result<(), WaterError> {
            WaterError::from_code(unsafe { (self.0.activate_core)() })
        }

        pub fn register_map(
            &self,
            desc: &MapDesc,
            on_ready: Option<MapReadyCallback>,
        ) -> Result<(), WaterError> {
            WaterError::from_code(unsafe { (self.0.register_map)(desc, on_ready) })
        }

        pub fn map_ready(&self, map_id: u8) -> bool {
            unsafe { (self.0.map_ready)(map_id) }
        }

        pub fn register_quest(&self, desc: &QuestRuleDesc) -> Result<QuestHandle, WaterError> {
            let mut handle = 0u32;
            WaterError::from_code(unsafe { (self.0.register_quest)(desc, &mut handle) })?;
            Ok(QuestHandle(handle))
        }

        pub fn set_quest_ready(&self, handle: QuestHandle, ready: bool) -> Result<(), WaterError> {
            WaterError::from_code(unsafe { (self.0.set_quest_ready)(handle.0, ready) })
        }

        pub fn is_quest_ready(&self, quest_id: u32) -> bool {
            unsafe { (self.0.is_quest_ready)(quest_id) }
        }

        pub fn active_quest_snapshot(&self) -> Result<QuestSnapshot, WaterError> {
            let mut snap = QuestSnapshot::default();
            WaterError::from_code(unsafe { (self.0.active_quest_snapshot)(&mut snap) })?;
            Ok(snap)
        }

        pub fn query_surface(&self, point: &[f32; 3]) -> Result<SurfaceSample, WaterError> {
            let mut sample = SurfaceSample::default();
            WaterError::from_code(unsafe { (self.0.query_surface)(point, &mut sample) })?;
            Ok(sample)
        }

        pub fn is_ballista_loading(&self) -> bool {
            unsafe { (self.0.is_ballista_loading)() }
        }

        pub fn register_shell_provider(
            &self,
            priority: u32,
            cb: ShellProviderFn,
        ) -> Result<(), WaterError> {
            WaterError::from_code(unsafe { (self.0.register_shell_provider)(priority, cb) })
        }

        pub fn register_music_provider(&self, desc: &MusicProviderDesc) -> Result<(), WaterError> {
            WaterError::from_code(unsafe { (self.0.register_music_provider)(desc) })
        }

        pub fn register_world_origin_provider(
            &self,
            priority: u32,
            cb: WorldOriginProviderFn,
        ) -> Result<(), WaterError> {
            WaterError::from_code(unsafe { (self.0.register_world_origin_provider)(priority, cb) })
        }

        pub fn register_camera_observer(
            &self,
            priority: u32,
            cb: CameraObserverFn,
        ) -> Result<(), WaterError> {
            WaterError::from_code(unsafe { (self.0.register_camera_observer)(priority, cb) })
        }

        pub fn register_particle_release_observer(
            &self,
            priority: u32,
            cb: ParticleReleaseFn,
        ) -> Result<(), WaterError> {
            WaterError::from_code(unsafe {
                (self.0.register_particle_release_observer)(priority, cb)
            })
        }

        pub fn register_quest_exit_observer(&self, cb: QuestExitFn) -> Result<(), WaterError> {
            WaterError::from_code(unsafe { (self.0.register_quest_exit_observer)(cb) })
        }
    }

    /// Run `init` on GU's game startup thread once `mhgu-water-runtime.nro` is published.
    /// Works regardless of NRO load order.
    pub fn when_ready(init: extern "C" fn()) {
        if !service::on_game_thread() {
            return;
        }
        if WaterRuntime::current().is_some() {
            init();
            return;
        }
        unsafe {
            if let Some(q) =
                service::find::<WaterStartupQueue>(WATER_STARTUP_NAME, WATER_STARTUP_MAGIC)
            {
                (q.enqueue)(init);
            } else if service::publish(WATER_STARTUP_NAME, WATER_STARTUP_MAGIC, &LOCAL_STARTUP) {
                (LOCAL_STARTUP.enqueue)(init);
            }
        }
    }

    /// Provider-only: publish `WaterRuntimeApi` and drain any waiting content callbacks.
    #[doc(hidden)]
    pub unsafe fn publish_runtime(api: &'static WaterRuntimeApi) -> bool {
        if !service::on_game_thread() {
            return false;
        }
        let ok = unsafe { service::publish(WATER_API_NAME, WATER_API_MAGIC, api) };
        if ok {
            if let Some(q) = unsafe {
                service::find::<WaterStartupQueue>(WATER_STARTUP_NAME, WATER_STARTUP_MAGIC)
            } {
                (q.drain)();
            }
        }
        ok
    }
}

#[cfg(all(target_arch = "arm", target_endian = "little"))]
pub use client::*;

/// Internal version-locked bridge for transitional 3U C controllers.
///
/// Not part of the stable public water-monster API: never exposes arbitrary-address
/// hooking (`set_hook`). Shared hooks are addressed strictly by fixed [`SharedHookRole`]
/// and [`SharedHookLayer`].
#[doc(hidden)]
pub mod transitional_bridge {
    use super::*;

    pub const BRIDGE_NAME: &CStr = c"mhgu::WaterCpuBridgeV1";
    pub const BRIDGE_MAGIC: u32 = u32::from_le_bytes(*b"WCB1");
    pub const BRIDGE_MAJOR: u16 = 1;
    pub const BRIDGE_MINOR: u16 = 1;

    #[derive(Clone, Copy, Debug, PartialEq, Eq)]
    #[repr(u32)]
    pub enum SharedHookRole {
        IntroConsumer = 0,     // 0x0149C0
        ImpactCamera = 1,      // 0x022350
        FxDestroy = 2,         // 0x04201C
        ReactionComplete = 3,  // 0x075224
        AiDecision = 4,        // 0x082DDC
        TargetCommand = 5,     // 0x0862CC
        MonsterDamage = 6,     // 0x097DDC
        BootstrapMotion = 7,   // 0x0AFDA4
        SlopeOrientation = 8,  // 0x0BE010
        TargetRefresh = 9,     // 0x0C46C8
        HunterMain = 10,       // 0x29B8E8
        ShellTick = 11,        // 0x3FBCB4
        SoundCommand = 12,     // 0x4D74F8
        ShellBind = 13,        // 0x4A1C84
    }

    pub const SHARED_ROLE_COUNT: usize = 14;

    #[derive(Clone, Copy, Debug, PartialEq, Eq)]
    #[repr(u32)]
    pub enum SharedHookLayer {
        Dire = 0,
        Ceadeus = 1,
        Abyssal = 2,
        Swim = 3,
    }

    pub type GuestFn = unsafe extern "C" fn(*mut c_void);

    #[repr(C)]
    pub struct WaterCpuBridgeApi {
        pub magic: u32,
        pub major: u16,
        pub minor: u16,
        pub size: u32,
        pub register_shared_hook: unsafe extern "C" fn(u32, u32, GuestFn) -> i32,
        pub shared_next_tramp: unsafe extern "C" fn(u32, u32) -> Option<GuestFn>,
        pub call_shared_next: unsafe extern "C" fn(u32, u32, *mut c_void),
        pub alloc_cpu_stub: unsafe extern "C" fn(*const c_char, GuestFn) -> u32,
        pub call_tramp: unsafe extern "C" fn(*const c_void, *mut c_void),
        pub guest_lookup: unsafe extern "C" fn(u32) -> Option<GuestFn>,
        pub guest_original: unsafe extern "C" fn(*mut c_void, u32),
        pub guest_rt_dispatch: unsafe extern "C" fn(*mut c_void),
        pub guest_alloc: unsafe extern "C" fn(u32) -> u32,
        pub guest_log: unsafe extern "C" fn(*const c_char),
    }

    #[cfg(all(target_arch = "arm", target_endian = "little"))]
    pub fn find_bridge() -> Option<&'static WaterCpuBridgeApi> {
        let api = unsafe {
            mhgu_sdk::service::find_on_game_thread::<WaterCpuBridgeApi>(BRIDGE_NAME, BRIDGE_MAGIC)
        }?;
        if api.magic != BRIDGE_MAGIC
            || api.major != BRIDGE_MAJOR
            || (api.size as usize) < core::mem::size_of::<WaterCpuBridgeApi>()
        {
            return None;
        }
        Some(api)
    }

    #[cfg(all(target_arch = "arm", target_endian = "little"))]
    pub unsafe fn publish_bridge(api: &'static WaterCpuBridgeApi) -> bool {
        if !mhgu_sdk::service::on_game_thread() {
            return false;
        }
        unsafe { mhgu_sdk::service::publish(BRIDGE_NAME, BRIDGE_MAGIC, api) }
    }
}
