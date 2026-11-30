//! Select a registered weapon model's skeletal clip at GU's part update.

use crate::service;
use core::ffi::CStr;

const NAME: &CStr = c"mhgu::WeaponPartMotion";
const MAGIC: u32 = u32::from_le_bytes(*b"WPMT");

#[derive(Clone, Copy)]
#[repr(C)]
pub struct Pose {
    /// Borrowed hunter identity for looking up the style's own state.
    pub actor: u32,
    /// Decoded hunter motion request, including the style's private requests.
    pub motion: u32,
    /// Visual drawn pose, including the hand-held phase of native sharpening.
    pub drawn: bool,
}

#[derive(Clone, Copy)]
#[repr(C)]
pub struct Clip {
    pub bank: u8,
    pub slot: u8,
}

impl Clip {
    pub const NONE: Self = Self {
        bank: u8::MAX,
        slot: 0,
    };
}

/// Local transform of the primary weapon relative to a hunter joint.
#[repr(C)]
#[derive(Clone, Copy)]
pub struct Socket {
    pub joint: u32,
    pub offset: [f32; 3],
    pub rotation: [f32; 4],
    pub scale: f32,
    /// Whether the part clip inherits the hunter's incoming motion blend.
    pub blend_motion: bool,
}

pub struct Motions {
    /// Select the parent for the displayed part frame and the hunter blend
    /// remaining. Adjacent keys attached to different joints cannot be
    /// interpolated in local space.
    pub socket: Option<extern "C" fn(Pose, f32, f32) -> Socket>,
    pub banks: &'static [&'static CStr],
    pub select: extern "C" fn(Pose) -> Clip,
}

#[doc(hidden)]
#[repr(C)]
pub struct Service(
    pub unsafe extern "C" fn(u32, *const Motions) -> bool,
    pub unsafe extern "C" fn(u32, u16, f32, f32),
);

/// Restart the linked part while GU advances the hunter's pose normally.
/// # Safety
/// Call just after starting `packed` on a live game-thread hunter.
pub unsafe fn begin_motion(actor: u32, packed: u16, blend: f32) {
    unsafe { begin_motion_with_hold(actor, packed, blend, -1.) };
}

/// Restart the linked part and hold the incoming hunter pose until this many
/// GU scene frames remain in the blend. A negative value uses native playback.
///
/// # Safety
/// Call just after starting `packed` on a live game-thread hunter.
pub unsafe fn begin_motion_with_hold(actor: u32, packed: u16, blend: f32, release_at: f32) {
    if let Some(api) = unsafe { service::find::<Service>(NAME, MAGIC) } {
        unsafe { (api.1)(actor, packed, blend, release_at) };
    }
}

/// # Safety
/// Publish once from the registry during Forge initialization.
#[doc(hidden)]
pub unsafe fn publish(api: &'static Service) -> bool {
    unsafe { service::publish(NAME, MAGIC, api) }
}

/// Install a static motion selector for a registered expansion weapon style.
pub fn bind(id: u32, motions: &'static Motions) -> bool {
    service::on_game_thread()
        && unsafe { service::find::<Service>(NAME, MAGIC) }
            .is_some_and(|api| unsafe { (api.0)(id, motions) })
}

/// Additional native weapon part, sharing its primary part's archive.
pub struct Offhand {
    pub model: &'static CStr,
    pub motions: &'static Motions,
    /// Optional second animation layer for both parts, in native clip frames.
    pub overlay: Option<extern "C" fn(Pose, bool) -> Layer>,
}

#[repr(C)]
#[derive(Clone, Copy)]
pub struct Layer {
    pub clip: Clip,
    pub frame: f32,
}

const OFFHAND: &CStr = c"mhgu::WeaponOffhand";
const OFFHAND_MAGIC: u32 = u32::from_le_bytes(*b"WOFF");
#[doc(hidden)]
#[repr(C)]
pub struct OffhandService(pub extern "C" fn(u16, &'static Offhand) -> bool);

#[doc(hidden)]
pub unsafe fn publish_offhand(api: &'static OffhandService) -> bool {
    unsafe { service::publish(OFFHAND, OFFHAND_MAGIC, api) }
}

pub fn bind_offhand(equipment: crate::weapon::EquipmentId, part: &'static Offhand) -> bool {
    service::on_game_thread()
        && unsafe { service::find::<OffhandService>(OFFHAND, OFFHAND_MAGIC) }
            .is_some_and(|api| (api.0)(equipment.get(), part))
}
