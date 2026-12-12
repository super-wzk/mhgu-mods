//! Temporary action ownership for a single quest hunter.
use crate::service;

const SERVICE: service::Endpoint<Service> =
    service::Endpoint::new(c"mhgu::HunterActionHandoffV1", *b"HAH1");

/// The original GU function passed to a callback is valid for that call only.
/// Dispatch callbacks may return `style::PASS` to request native dispatch.
#[repr(C)]
pub struct Handler {
    pub group: u16,
    pub slot: u16,
    /// Private network action group, normalized by the handler before GU decodes it.
    pub packet_group: u16,
    /// Test whether the local hunter should enter the temporary controller.
    pub poll: unsafe extern "C" fn(actor: u32),
    pub dispatch: unsafe extern "C" fn(actor: u32, original: u32) -> u32,
    pub weapon_dispatch: unsafe extern "C" fn(actor: u32, original: u32) -> u32,
    pub pack: unsafe extern "C" fn(packet: u32, actor: u32, flags: u32, original: u32) -> u32,
    pub owns_packet: unsafe extern "C" fn(actor: u32, group: u16, slot: u16) -> bool,
    pub unpack: unsafe extern "C" fn(packet: u32, actor: u32, original: u32) -> u32,
    pub peer_departure: unsafe extern "C" fn(actor: u32),
    pub destroy: unsafe extern "C" fn(actor: u32),
    /// Native consumers shared by the active controller and weapon styles.
    /// Bit 32 indicates that the returned low word is the final result.
    pub shared_call: unsafe extern "C" fn(
        site: u32, original: u32, r0: u32, r1: u32, r2: u32, r3: u32,
    ) -> u64,
}

#[doc(hidden)]
#[repr(C)]
pub struct Service {
    pub register: unsafe extern "C" fn(&'static Handler) -> bool,
    pub begin: unsafe extern "C" fn(&'static Handler, u32) -> bool,
    pub commit: unsafe extern "C" fn(&'static Handler, u32) -> bool,
    pub release: unsafe extern "C" fn(&'static Handler, u32),
}

/// # Safety
/// Call from the provider's Forge initialization on the game thread.
#[doc(hidden)]
pub unsafe fn publish(api: &'static Service) -> bool {
    unsafe { SERVICE.publish(api) }
}

service::startup_queue!(
    SERVICE,
    c"mhgu::HunterActionHandoffStartupV1",
    b"HAS1",
    "Run setup once the handoff service has installed its GU hooks.",
    "# Safety\nCall on the Forge initialization thread after installing the provider."
);

impl Handler {
    /// # Safety
    /// Register once on the game thread. The content NRO must stay loaded.
    pub unsafe fn register(&'static self) -> bool {
        unsafe { SERVICE.find_on_game_thread().is_some_and(|api| (api.register)(self)) }
    }

    /// Reserve only the registered action for the local hunter. Input and
    /// packet ownership start at commit, after the content has started playback.
    ///
    /// # Safety
    /// The actor must be live. Release the reservation if entry fails.
    pub unsafe fn begin(&'static self, actor: u32) -> bool {
        unsafe { SERVICE.find_on_game_thread().is_some_and(|api| (api.begin)(self, actor)) }
    }

    /// # Safety
    /// Call on the game thread after GU accepted the action and playback began.
    /// Peers may commit from the unpack callback for their own packet.
    pub unsafe fn commit(&'static self, actor: u32) -> bool {
        unsafe { SERVICE.find_on_game_thread().is_some_and(|api| (api.commit)(self, actor)) }
    }

    /// # Safety
    /// Call on the game thread when leaving the temporary controller.
    pub unsafe fn release(&'static self, actor: u32) {
        if let Some(api) = unsafe { SERVICE.find_on_game_thread() } {
            unsafe { (api.release)(self, actor) };
        }
    }
}
