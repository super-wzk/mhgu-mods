//! Custom monster battle BGM registration (`mhgu::BattleBgm`, tag `BGM1`).
//!
//! Content plugins register `.stqr` (`rSoundStreamRequest`) tracks and bind them to a
//! `MonsterKind` statically via [`BgmManager::register_species`] or dynamically via
//! [`BgmManager::register_selector`]. `mhgu-sdk-runtime` installs the shared GU 1.4
//! battle-BGM selection (`0x4E60D4`) and stream-sequence lookup (`0xB6D72C`) hooks once,
//! assigns each registered track a collision-free virtual sequence ID (`0x4000..0x4040`),
//! loads `.stqr` resources on the game thread, and serves `0xB6D72C` lookups on GU's
//! audio thread from a lock-free atomic table without querying game objects.

use crate::monster::MonsterKind;
use core::{
    ffi::{CStr, c_char},
    marker::PhantomData,
};

/// Maximum number of distinct custom BGM tracks supported simultaneously.
pub const MAX_TRACKS: usize = 64;

/// First SDK-managed virtual sequence ID emitted to GU's battle BGM selector.
/// Stays inside positive signed 15-bit range (`0x4000..0x4040`) so `i16`/`u16`/`u32`
/// consumers in GU (`0x4E3564`, `0xBF1980`) treat it as a valid non-negative sequence ID.
pub const FIRST_VIRTUAL_SEQUENCE: u16 = 0x4000;

/// Declarative reference to a battle theme entry inside a `.stqr` (`rSoundStreamRequest`) file.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct BgmTrack {
    /// Resource path relative to `romfs/nativeNX/`, using backslashes and omitting `.stqr`
    /// (for example `c"sound\\bgm\\battle\\bgm_moru"`).
    pub path: &'static CStr,
    /// Sequence ID stored inside the `.stqr` stream request table (for example `0x09e9`).
    pub sequence_id: u16,
}

impl BgmTrack {
    pub const fn new(path: &'static CStr, sequence_id: u16) -> Self {
        Self { path, sequence_id }
    }
}

/// Opaque handle to a registered custom BGM track.
#[derive(Clone, Copy, Debug, PartialEq, Eq, PartialOrd, Ord, Hash)]
#[repr(transparent)]
pub struct TrackHandle(pub(crate) u16);

impl TrackHandle {
    /// Virtual sequence ID assigned by `mhgu-sdk-runtime` (`0x4000..0x4040`).
    pub const fn virtual_sequence(self) -> u16 {
        self.0
    }

    #[doc(hidden)]
    pub const fn from_raw(raw: u16) -> Option<Self> {
        if raw >= FIRST_VIRTUAL_SEQUENCE && (raw - FIRST_VIRTUAL_SEQUENCE) < MAX_TRACKS as u16 {
            Some(Self(raw))
        } else {
            None
        }
    }
}

/// Encoded ABI return value for [`Selector`] callbacks.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(transparent)]
pub struct RawDecision(pub u32);

/// Outcome returned by a dynamic battle BGM selector on GU's game thread.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum BattleBgmDecision {
    /// Fall back to GU's native battle BGM selection (`0x4E60D4`).
    Native,
    /// Play a custom `.stqr` track previously registered with [`BgmManager::register_track`].
    Track(TrackHandle),
    /// Play a retail GU battle BGM sequence ID from the active native `.stqr`.
    NativeSequence(u16),
}

impl BattleBgmDecision {
    const KIND_NATIVE: u32 = 0;
    const KIND_TRACK: u32 = 1;
    const KIND_NATIVE_SEQUENCE: u32 = 2;

    pub const fn to_raw(self) -> RawDecision {
        match self {
            Self::Native => RawDecision(Self::KIND_NATIVE << 16),
            Self::Track(handle) => RawDecision((Self::KIND_TRACK << 16) | handle.0 as u32),
            Self::NativeSequence(seq) => {
                RawDecision((Self::KIND_NATIVE_SEQUENCE << 16) | seq as u32)
            }
        }
    }

    pub const fn from_raw(raw: RawDecision) -> Option<Self> {
        let kind = raw.0 >> 16;
        let value = (raw.0 & 0xffff) as u16;
        match kind {
            Self::KIND_NATIVE if value == 0 => Some(Self::Native),
            Self::KIND_TRACK => match TrackHandle::from_raw(value) {
                Some(handle) => Some(Self::Track(handle)),
                None => None,
            },
            Self::KIND_NATIVE_SEQUENCE => Some(Self::NativeSequence(value)),
            _ => None,
        }
    }
}

/// Game-thread callback invoked from GU's battle BGM selector (`0x4E60D4`) when a registered
/// species is evaluated. Receives the packed [`MonsterKind`] and GU's monster slot index.
pub type Selector = extern "C" fn(MonsterKind, u16) -> RawDecision;

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Error {
    ServiceUnavailable,
    AlreadyRegistered,
    InvalidRegistration,
    CapacityFull,
}

#[repr(C)]
#[doc(hidden)]
pub struct TrackRegistration {
    pub path: *const c_char,
    pub sequence_id: u16,
    pub _pad: u16,
}

#[repr(C)]
#[doc(hidden)]
pub struct Service {
    pub register_track: unsafe extern "C" fn(*const TrackRegistration, *mut u16) -> i32,
    pub bind_species: extern "C" fn(MonsterKind, u16) -> i32,
    pub bind_selector: extern "C" fn(MonsterKind, Selector) -> i32,
    pub preload_track: extern "C" fn(u16),
}

const SERVICE: crate::service::Endpoint<Service> =
    crate::service::Endpoint::new(c"mhgu::BattleBgm", *b"BGM1");

crate::service::startup_queue!(
    SERVICE,
    c"mhgu::BattleBgm::Startup",
    b"BGS1",
    "Run `init` on GU's game thread once the battle BGM registration service is ready.",
    "Drain queued battle BGM callbacks after `mhgu-sdk-runtime` publishes `mhgu::BattleBgm`."
);

#[doc(hidden)]
pub unsafe fn publish(api: &'static Service) -> bool {
    unsafe { SERVICE.publish(api) }
}

/// Game-thread handle to `mhgu-sdk-runtime`'s battle BGM service.
#[derive(Clone, Copy)]
pub struct BgmManager(&'static Service, PhantomData<*const ()>);

impl BgmManager {
    /// Acquire the battle BGM manager on GU's game thread.
    pub fn current() -> Option<Self> {
        unsafe { SERVICE.find_on_game_thread() }.map(|api| Self(api, PhantomData))
    }

    /// Register a `.stqr` stream track and return its collision-free [`TrackHandle`].
    ///
    /// Re-registering the exact same `(path, sequence_id)` returns the existing handle.
    pub fn register_track(&self, track: BgmTrack) -> Result<TrackHandle, Error> {
        let reg = TrackRegistration {
            path: track.path.as_ptr(),
            sequence_id: track.sequence_id,
            _pad: 0,
        };
        let mut out = 0u16;
        match unsafe { (self.0.register_track)(&reg, &mut out) } {
            0 => TrackHandle::from_raw(out).ok_or(Error::ServiceUnavailable),
            1 => Err(Error::AlreadyRegistered),
            2 => Err(Error::InvalidRegistration),
            3 => Err(Error::CapacityFull),
            _ => Err(Error::ServiceUnavailable),
        }
    }

    /// Register `track` and bind it as the static battle BGM for `species`.
    ///
    /// Re-registering the exact same `(species, track)` is idempotent.
    pub fn register_species(
        &self,
        species: MonsterKind,
        track: BgmTrack,
    ) -> Result<TrackHandle, Error> {
        let handle = self.register_track(track)?;
        match (self.0.bind_species)(species, handle.0) {
            0 => Ok(handle),
            1 => Err(Error::AlreadyRegistered),
            2 => Err(Error::InvalidRegistration),
            _ => Err(Error::ServiceUnavailable),
        }
    }

    /// Bind a dynamic game-thread selector callback for `species` (e.g. phase- or area-dependent
    /// themes). Re-registering the exact same `(species, selector)` is idempotent.
    pub fn register_selector(
        &self,
        species: MonsterKind,
        selector: Selector,
    ) -> Result<(), Error> {
        match (self.0.bind_selector)(species, selector) {
            0 => Ok(()),
            1 => Err(Error::AlreadyRegistered),
            2 => Err(Error::InvalidRegistration),
            _ => Err(Error::ServiceUnavailable),
        }
    }

    /// Queue an asynchronous preload of `handle`'s `.stqr` resource on GU's resource loader.
    pub fn preload(&self, handle: TrackHandle) {
        (self.0.preload_track)(handle.0);
    }
}
