//! Optional world-space shape expansion for contacts owned by a registered style.
use crate::{
    combat::collision::{attack::AttackScene, hurt::HurtScene},
    service,
};

const NAME: &core::ffi::CStr = c"mhgu::StyleWorldContactV1";
const MAGIC: u32 = u32::from_le_bytes(*b"SWC1");

/// Submit this contact's world shapes and return their count. Return zero to
/// leave the contact's original HTS expansion in place.
pub type Expand = unsafe extern "C" fn(owner: u32, hit: u32) -> u32;

/// Observe a hunter-owned world contact at the position accepted by GU's monster resolver.
pub type Impact = unsafe extern "C" fn(owner: u32, hit: u32, position: &[f32; 3]);
const IMPACT: &core::ffi::CStr = c"mhgu::WorldContactImpactV1";
const IMPACT_MAGIC: u32 = u32::from_le_bytes(*b"WCIM");

#[doc(hidden)]
#[repr(transparent)]
pub struct ImpactService(pub extern "C" fn(u32, Impact) -> bool);

/// # Safety
/// Publish once from the runtime during initialization.
#[doc(hidden)]
pub unsafe fn publish_impact(api: &'static ImpactService) -> bool {
    unsafe { service::publish(IMPACT, IMPACT_MAGIC, api) }
}

pub fn bind_impact(style: u32, callback: Impact) -> bool {
    service::on_game_thread()
        && unsafe { service::find::<ImpactService>(IMPACT, IMPACT_MAGIC) }
            .is_some_and(|api| (api.0)(style, callback))
}

#[doc(hidden)]
#[repr(C)]
pub struct Service(pub unsafe extern "C" fn(u32, Expand));

/// # Safety
/// Called once by the registry during Forge initialization.
#[doc(hidden)]
pub unsafe fn publish(api: &'static Service) -> bool {
    unsafe { service::publish(NAME, MAGIC, api) }
}

/// # Safety
/// The style and callback must belong to the calling plugin and stay loaded.
pub unsafe fn bind(id: u32, expand: Expand) -> bool {
    if service::on_game_thread()
        && let Some(api) = (unsafe { service::find::<Service>(NAME, MAGIC) })
    {
        unsafe { (api.0)(id, expand) };
        return true;
    }
    false
}

/// Report whether this expanded capsule prefers GU's highest cutting hitzone
/// among the hurt volumes it actually intersects on each monster.
pub type CutPriority = unsafe extern "C" fn(owner: u32, hit: u32) -> bool;
const CUT_NAME: &core::ffi::CStr = c"mhgu::StyleCutPriorityV1";
const CUT_MAGIC: u32 = u32::from_le_bytes(*b"SCPR");

#[doc(hidden)]
#[repr(transparent)]
pub struct CutPriorityService(pub extern "C" fn(u32, CutPriority) -> bool);

/// # Safety
/// Called once by the registry during Forge initialization.
#[doc(hidden)]
pub unsafe fn publish_cut_priority(api: &'static CutPriorityService) -> bool {
    unsafe { service::publish(CUT_NAME, CUT_MAGIC, api) }
}

pub fn bind_cut_priority(id: u32, select: CutPriority) -> bool {
    service::on_game_thread()
        && unsafe { service::find::<CutPriorityService>(CUT_NAME, CUT_MAGIC) }
            .is_some_and(|api| (api.0)(id, select))
}

/// Enqueue independently timed style contacts before GU expands the attack list.
pub type CollisionPass = unsafe extern "C" fn(manager: u32);
const PASS_NAME: &core::ffi::CStr = c"mhgu::StyleCollisionPassV1";
const PASS_MAGIC: u32 = u32::from_le_bytes(*b"SCP1");

#[doc(hidden)]
#[repr(C)]
pub struct PassService(pub unsafe extern "C" fn(u32, CollisionPass));

/// # Safety
/// Called once by the registry during Forge initialization.
#[doc(hidden)]
pub unsafe fn publish_pass(api: &'static PassService) -> bool {
    unsafe { service::publish(PASS_NAME, PASS_MAGIC, api) }
}

/// # Safety
/// The callback is resident and uses only current hunt actors and stable contact storage.
pub unsafe fn bind_pass(id: u32, pass: CollisionPass) -> bool {
    if service::on_game_thread()
        && let Some(api) = unsafe { service::find::<PassService>(PASS_NAME, PASS_MAGIC) }
    {
        unsafe { (api.0)(id, pass) };
        return true;
    }
    false
}

/// Observe monster hurt volumes in the active local style's collision pass.
pub type HurtPass = extern "C" fn(&HurtScene<'_>);
const HURT_NAME: &core::ffi::CStr = c"mhgu::StyleHurtPassV1";
const HURT_MAGIC: u32 = u32::from_le_bytes(*b"SHP1");

#[doc(hidden)]
#[repr(C)]
pub struct HurtService(pub extern "C" fn(u32, HurtPass) -> bool);

/// # Safety
/// Called once by the registry during Forge initialization.
#[doc(hidden)]
pub unsafe fn publish_hurt(api: &'static HurtService) -> bool {
    unsafe { service::publish(HURT_NAME, HURT_MAGIC, api) }
}

pub fn bind_hurt(id: u32, pass: HurtPass) -> bool {
    service::on_game_thread()
        && unsafe { service::find::<HurtService>(HURT_NAME, HURT_MAGIC) }
            .is_some_and(|api| (api.0)(id, pass))
}

/// Observe a collision pass for any local quest hunter. `active`
/// reports whether that hunter currently uses the observer's style.
pub type HurtObserver = extern "C" fn(&HurtScene<'_>, active: bool);
const OBSERVER_NAME: &core::ffi::CStr = c"mhgu::StyleHurtObserverV1";
const OBSERVER_MAGIC: u32 = u32::from_le_bytes(*b"SHO1");
const RESOLVED_NAME: &core::ffi::CStr = c"mhgu::StyleResolvedHurtV1";
const RESOLVED_MAGIC: u32 = u32::from_le_bytes(*b"SRH1");

#[doc(hidden)]
#[repr(transparent)]
pub struct HurtObservers(pub extern "C" fn(u32, HurtObserver) -> bool);

/// # Safety
/// Called once by the registry during Forge initialization.
#[doc(hidden)]
pub unsafe fn publish_hurt_observers(api: &'static HurtObservers) -> bool {
    unsafe { service::publish(OBSERVER_NAME, OBSERVER_MAGIC, api) }
}

pub fn observe_hurt(id: u32, observe: HurtObserver) -> bool {
    service::on_game_thread()
        && unsafe { service::find::<HurtObservers>(OBSERVER_NAME, OBSERVER_MAGIC) }
            .is_some_and(|api| (api.0)(id, observe))
}

/// # Safety
/// Called once by the registry during Forge initialization.
#[doc(hidden)]
pub unsafe fn publish_resolved_hurt(api: &'static HurtObservers) -> bool {
    unsafe { service::publish(RESOLVED_NAME, RESOLVED_MAGIC, api) }
}

/// Observe after GU clears the previous pass's damage buffers and resolves
/// contacts. Damage submitted here is available to GU's monster update.
pub fn observe_resolved_hurt(id: u32, observe: HurtObserver) -> bool {
    service::on_game_thread()
        && unsafe { service::find::<HurtObservers>(RESOLVED_NAME, RESOLVED_MAGIC) }
            .is_some_and(|api| (api.0)(id, observe))
}

/// Observe expanded attacks before GU runs its damage and invulnerability checks.
pub type AttackPass = extern "C" fn(&AttackScene<'_>);
const ATTACK_NAME: &core::ffi::CStr = c"mhgu::StyleAttackPassV1";
const ATTACK_MAGIC: u32 = u32::from_le_bytes(*b"SAP1");

#[doc(hidden)]
#[repr(C)]
pub struct AttackService(pub extern "C" fn(u32, AttackPass) -> bool);

/// # Safety
/// Called once by the registry during Forge initialization.
#[doc(hidden)]
pub unsafe fn publish_attack(api: &'static AttackService) -> bool {
    unsafe { service::publish(ATTACK_NAME, ATTACK_MAGIC, api) }
}

pub fn bind_attack(id: u32, pass: AttackPass) -> bool {
    service::on_game_thread()
        && unsafe { service::find::<AttackService>(ATTACK_NAME, ATTACK_MAGIC) }
            .is_some_and(|api| (api.0)(id, pass))
}
