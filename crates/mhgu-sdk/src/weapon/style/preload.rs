//! Resource preparation for each controlled hunter's selected style.
use super::action::MotionBanks;
use crate::{combat::collision::CachedHitShape, service};
use core::ffi::{CStr, c_char};

const SERVICE: service::Endpoint<Service> =
    service::Endpoint::new(c"mhgu::StylePreloadV1", *b"SPL1");
const SERVICE_V2: service::Endpoint<ServiceV2> =
    service::Endpoint::new(c"mhgu::StylePreloadV2", *b"SPL2");

pub type Prepare = unsafe extern "C" fn(actor: u32);
/// Enumerate only the current hunter's required assets. Called repeatedly before
/// setup and once to bind them after setup. Keep state changes in `Prepare`.
pub type Required = unsafe extern "C" fn(&mut Resources);
type Request = unsafe extern "C" fn(u32, *const c_char) -> bool;

/// A single list serves both waiting and binding. Only the runtime creates it.
#[repr(C)]
pub struct Resources {
    actor: u32,
    request: Option<Request>,
    pending: bool,
}

impl Resources {
    pub fn actor(&self) -> u32 {
        self.actor
    }

    fn queue(&mut self, kind: u32, path: &'static CStr) -> bool {
        let Some(request) = self.request else {
            return false;
        };
        self.pending |= unsafe { request(kind, path.as_ptr()) };
        true
    }

    /// Use a representative clip to bind a bank to this hunter before dispatch.
    pub fn motion<const N: usize>(&mut self, banks: &MotionBanks<N>, group: usize, slot: u8) {
        if let Some(&path) = banks.paths.get(group)
            && !self.queue(0x2125210, path)
        {
            unsafe { banks.encode(self.actor, group, slot) };
        }
    }

    /// A weapon part has its own slots. Only cache its bank on the hunter path.
    pub fn part_motion<const N: usize>(&mut self, banks: &MotionBanks<N>, group: usize, slot: u8) {
        if let Some(&path) = banks.paths.get(group)
            && !self.queue(0x2125210, path)
        {
            unsafe { banks.preload(group, slot) };
        }
    }

    pub fn shape(&mut self, shape: &CachedHitShape) {
        if !self.queue(0x1857810, shape.path) {
            unsafe { shape.preload() };
        }
    }

    /// # Safety
    /// The runtime supplies a live quest hunter on the game thread. With no
    /// request callback, GU must already have initialized the hunter's slots.
    #[doc(hidden)]
    pub unsafe fn visit(actor: u32, required: Required, request: Option<Request>) -> bool {
        let mut resources = Self {
            actor,
            request,
            pending: false,
        };
        unsafe { required(&mut resources) };
        resources.pending
    }
}

#[doc(hidden)]
#[repr(C)]
pub struct Service(pub unsafe extern "C" fn(u32, Prepare) -> bool);

#[doc(hidden)]
#[repr(C)]
pub struct ServiceV2(pub unsafe extern "C" fn(u32, Required, Prepare) -> bool);

/// # Safety
/// Publish once from the registry during Forge initialization.
#[doc(hidden)]
pub unsafe fn publish(api: &'static Service) -> bool {
    unsafe { SERVICE.publish(api) }
}

/// # Safety
/// Publish once from the registry during Forge initialization.
#[doc(hidden)]
pub unsafe fn publish_v2(api: &'static ServiceV2) -> bool {
    unsafe { SERVICE_V2.publish(api) }
}

/// Wait for gameplay assets, bind them after GU setup, then run `prepare` once.
/// # Safety
/// Register on the game thread. Callbacks and asset paths must stay resident.
pub unsafe fn bind_with_resources(id: u32, required: Required, prepare: Prepare) -> bool {
    unsafe { SERVICE_V2.find_on_game_thread() }
        .is_some_and(|api| unsafe { (api.0)(id, required, prepare) })
}

/// Register a callback to prepare resources after native hunt setup. Queue
/// presentation resources so this callback only waits for gameplay data.
/// GU may initialize several hunters with the same style and may reinitialize one.
/// # Safety
/// Call during style registration. The callback must remain loaded.
pub unsafe fn bind(id: u32, prepare: Prepare) -> bool {
    unsafe { SERVICE.find_on_game_thread() }.is_some_and(|api| unsafe { (api.0)(id, prepare) })
}
