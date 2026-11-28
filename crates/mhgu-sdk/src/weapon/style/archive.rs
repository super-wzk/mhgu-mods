//! Private archives registered with GU's resource loader.

use crate::service;
use core::ffi::CStr;

const NAME: &CStr = c"mhgu::ResourceArchiveV1";
const MAGIC: u32 = u32::from_le_bytes(*b"ARV1");

#[derive(Clone, Copy, PartialEq, Eq)]
#[repr(C)]
pub struct Route {
    /// A directory component in a resource's logical path.
    pub namespace: &'static CStr,
    /// GU archive path without an extension.
    pub archive: &'static CStr,
    /// Optional archive that must be loaded first.
    pub dependency: Option<&'static CStr>,
}

#[doc(hidden)]
#[repr(C)]
pub struct Service(pub unsafe extern "C" fn(*const Route) -> bool);

/// Register a directory route on the game thread before its first resource load.
pub fn bind(route: Route) -> bool {
    service::on_game_thread()
        && unsafe { service::find::<Service>(NAME, MAGIC) }
            .is_some_and(|api| unsafe { (api.0)(&route) })
}

/// # Safety
/// Publish once during SDK initialization on the game thread.
#[doc(hidden)]
pub unsafe fn publish(api: &'static Service) -> bool {
    unsafe { service::publish(NAME, MAGIC, api) }
}
