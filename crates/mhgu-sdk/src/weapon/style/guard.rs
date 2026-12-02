//! A style's response to an incoming guardable hit and GU's confirmed recoil.

#[derive(Default)]
#[repr(C)]
pub struct GuardResult {
    /// Invulnerability to grant when GU confirms the block, in motion frames.
    pub invulnerability: f32,
    /// Native recoil tier. Tier zero prevents chip damage.
    pub recoil: u32,
    /// Minimum effective power for sharpness loss on ordinary hits, or
    /// [`Self::NO_SHARPNESS_COST`] to waive the cost for every accepted hit.
    pub sharpness_power: u32,
    /// Called once for each settled in-place block while its action is active.
    pub on_block: Option<unsafe extern "C" fn(u32)>,
}

impl GuardResult {
    /// Waive sharpness loss on a precise block, including Guard Up hits.
    pub const NO_SHARPNESS_COST: u32 = 0x8000_0000;
}

#[repr(u32)]
pub enum Decision {
    Native,
    Reject,
    Precise,
    /// Block in the registered style's private action without GU recoil or costs.
    InPlace,
}

/// Fill the result for a precise or in-place block.
/// For in-place blocks the policy can be queried during both collision and
/// damage settlement. Use `GuardResult::on_block` to record a confirmed hit.
pub type Policy = unsafe extern "C" fn(u32, *mut GuardResult) -> Decision;

#[cfg(all(target_arch = "arm", target_endian = "little"))]
mod sharpness {
    use crate::service;
    const NAME: &core::ffi::CStr = c"mhgu::SharpnessPolicyV1";
    const MAGIC: u32 = u32::from_le_bytes(*b"SHP1");

    /// Return true to waive this GU sharpness loss for the selected style.
    pub type SharpnessPolicy = unsafe extern "C" fn(u32) -> bool;

    #[doc(hidden)]
    #[repr(transparent)]
    pub struct SharpnessService(pub extern "C" fn(u32, SharpnessPolicy) -> bool);

    /// # Safety
    /// Publish during registry initialization on the game thread.
    pub unsafe fn publish_sharpness(api: &'static SharpnessService) -> bool {
        unsafe { service::publish(NAME, MAGIC, api) }
    }

    pub fn bind_sharpness(style: u32, policy: SharpnessPolicy) -> bool {
        service::on_game_thread()
            && unsafe { service::find::<SharpnessService>(NAME, MAGIC) }
                .is_some_and(|api| (api.0)(style, policy))
    }
}

#[cfg(all(target_arch = "arm", target_endian = "little"))]
pub use sharpness::{SharpnessPolicy, SharpnessService, bind_sharpness, publish_sharpness};

pub enum Contact {
    Other,
    Monster,
}

/// Whether GU's current incoming hit names a monster (2F643C).
///
/// # Safety
/// Call on the game thread while GU still holds the local hunter's incoming hit record.
pub unsafe fn is_monster_contact(actor: u32) -> bool {
    unsafe { ((actor + 12826) as *const u16).read() != 0xffff }
}

/// Consume the precise block confirmed by GU's recoil transition.
///
/// # Safety
/// The actor must be the live local hunter during the style controller callback.
#[cfg(all(target_arch = "arm", target_endian = "little"))]
pub unsafe fn take(actor: u32) -> Option<Contact> {
    contact(unsafe { super::registry::take_guard(actor) })
}

#[cfg(all(target_arch = "arm", target_endian = "little"))]
const FOLLOWUP: &core::ffi::CStr = c"mhgu::GuardFollowupV1";
#[cfg(all(target_arch = "arm", target_endian = "little"))]
const FOLLOWUP_MAGIC: u32 = u32::from_le_bytes(*b"GFU1");

#[cfg(all(target_arch = "arm", target_endian = "little"))]
#[doc(hidden)]
#[repr(transparent)]
pub struct FollowupService(pub unsafe extern "C" fn(u32) -> u32);

#[cfg(all(target_arch = "arm", target_endian = "little"))]
#[doc(hidden)]
pub unsafe fn publish_followup(api: &'static FollowupService) -> bool {
    unsafe { crate::service::publish(FOLLOWUP, FOLLOWUP_MAGIC, api) }
}

/// Consume a confirmed block before playing a style-owned follow-up pose.
/// # Safety
/// Call for the live local hunter during its style controller update.
#[cfg(all(target_arch = "arm", target_endian = "little"))]
pub unsafe fn take_for_followup(actor: u32) -> Option<Contact> {
    unsafe {
        match crate::service::find::<FollowupService>(FOLLOWUP, FOLLOWUP_MAGIC) {
            Some(api) => contact((api.0)(actor)),
            None => take(actor),
        }
    }
}

#[cfg(all(target_arch = "arm", target_endian = "little"))]
fn contact(code: u32) -> Option<Contact> {
    match code {
        1 => Some(Contact::Other),
        2 => Some(Contact::Monster),
        _ => None,
    }
}

#[cfg(all(target_arch = "arm", target_endian = "little"))]
mod impact {
    use crate::service;
    const NAME: &core::ffi::CStr = c"mhgu::GuardImpactV1";
    const MAGIC: u32 = u32::from_le_bytes(*b"GIP1");
    #[doc(hidden)]
    #[repr(C)]
    pub struct Impact(pub unsafe extern "C" fn(u32, *mut [f32; 3]) -> bool);

    /// # Safety
    /// Only the registry may publish this service during game-thread initialization.
    pub unsafe fn publish_impact(api: &'static Impact) -> bool {
        unsafe { service::publish(NAME, MAGIC, api) }
    }
    /// # Safety
    /// Call inside the policy for the hunter currently resolving a guard.
    pub unsafe fn impact_position(actor: u32) -> Option<[f32; 3]> {
        let api = unsafe { service::find::<Impact>(NAME, MAGIC) }?;
        let mut position = [0.; 3];
        unsafe { (api.0)(actor, &mut position) }.then_some(position)
    }
}
#[cfg(all(target_arch = "arm", target_endian = "little"))]
pub use impact::{Impact, impact_position, publish_impact};

#[cfg(all(target_arch = "arm", target_endian = "little"))]
mod stance {
    use crate::service;
    const NAME: &core::ffi::CStr = c"mhgu::GuardStanceV1";
    const MAGIC: u32 = u32::from_le_bytes(*b"GST1");
    #[doc(hidden)]
    #[repr(C)]
    pub struct Stance(pub extern "C" fn(u32, u16) -> bool);

    /// Enable an extension weapon's ordinary guard using a cone in GU angle units.
    /// Zero disables the stance. Recoil and costs remain native.
    pub fn bind_stance(style: u32, half_angle: u16) -> bool {
        service::on_game_thread()
            && unsafe { service::find::<Stance>(NAME, MAGIC) }
                .is_some_and(|api| (api.0)(style, half_angle))
    }
    /// # Safety
    /// Publish on the game thread during registry initialization.
    #[doc(hidden)]
    pub unsafe fn publish_stance(api: &'static Stance) -> bool {
        unsafe { service::publish(NAME, MAGIC, api) }
    }
}
#[cfg(all(target_arch = "arm", target_endian = "little"))]
pub use stance::{Stance, bind_stance, publish_stance};

#[cfg(all(target_arch = "arm", target_endian = "little"))]
mod private_entry {
    use crate::service;

    const NAME: &core::ffi::CStr = c"mhgu::PrivateGuardEntryV1";
    const MAGIC: u32 = u32::from_le_bytes(*b"PGE1");

    #[doc(hidden)]
    #[repr(transparent)]
    pub struct PrivateGuardEntry(pub extern "C" fn(u32) -> bool);

    /// Reserve transitions from private actions to the ordinary guard stance
    /// for this style's controller. Native guard reactions are handled separately.
    pub fn own_private_guard_entry(style: u32) -> bool {
        service::on_game_thread()
            && unsafe { service::find::<PrivateGuardEntry>(NAME, MAGIC) }
                .is_some_and(|api| (api.0)(style))
    }

    /// # Safety
    /// Publish on the game thread during registry initialization.
    #[doc(hidden)]
    pub unsafe fn publish_private_guard_entry(api: &'static PrivateGuardEntry) -> bool {
        unsafe { service::publish(NAME, MAGIC, api) }
    }
}
#[cfg(all(target_arch = "arm", target_endian = "little"))]
pub use private_entry::{PrivateGuardEntry, own_private_guard_entry, publish_private_guard_entry};

#[cfg(all(target_arch = "arm", target_endian = "little"))]
mod in_place {
    use crate::service;

    const NAME: &core::ffi::CStr = c"mhgu::InPlaceGuardV1";
    const MAGIC: u32 = u32::from_le_bytes(*b"IPG1");

    #[repr(C)]
    pub struct InPlaceGuard {
        /// Zero leaves this action to the existing guard policy.
        pub half_angle: u16,
        /// Called on settlement with the absolute angle from the hunter's front,
        /// effective GU guard power and incoming damage. Returns chip damage.
        pub settle: unsafe extern "C" fn(u32, u16, u32, i32) -> i32,
    }

    pub type InPlacePolicy = unsafe extern "C" fn(u32) -> *const InPlaceGuard;

    #[doc(hidden)]
    #[repr(transparent)]
    pub struct InPlaceService(pub extern "C" fn(u32, InPlacePolicy) -> bool);

    /// Register a private stance that owns its recoil, chip damage and costs.
    /// The policy returns null or a static configuration for the current action.
    /// GU still applies its attack exclusions and Guard Up requirements.
    pub fn bind_in_place(style: u32, policy: InPlacePolicy) -> bool {
        service::on_game_thread()
            && unsafe { service::find::<InPlaceService>(NAME, MAGIC) }
                .is_some_and(|api| (api.0)(style, policy))
    }

    /// # Safety
    /// Publish on the game thread during registry initialization.
    #[doc(hidden)]
    pub unsafe fn publish_in_place(api: &'static InPlaceService) -> bool {
        unsafe { service::publish(NAME, MAGIC, api) }
    }
}
#[cfg(all(target_arch = "arm", target_endian = "little"))]
pub use in_place::{InPlaceGuard, InPlacePolicy, InPlaceService, bind_in_place, publish_in_place};
