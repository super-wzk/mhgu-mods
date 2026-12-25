//! Optional per-instance customization, stat resolution, and detail-panel rows for independent weapons.
use super::{Element, trade};
use core::ffi::c_char;

/// Fixed per-instance byte payload persisted in character save V3 when non-zero.
pub const MAX_PARAMS: usize = 8;
pub type CustomParams = [u8; MAX_PARAMS];

/// Maximum number of smithy customization rows queried per independent weapon.
pub const MAX_OPTIONS: usize = 32;

/// Mutable per-instance effective weapon stats passed to [`ResolveStatsFn`].
///
/// The runtime seeds all fields from the weapon's registered base definition and upgrade level
/// before invoking the callback, then clamps/validates any edits before applying them.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(C)]
pub struct EffectiveWeaponStats {
    /// Effective display/base attack power (clamped to `>= 0`).
    pub attack: i16,
    /// Effective primary/secondary element or status magnitudes (clamped to `>= 0`; zeroed if element is `NONE`).
    pub element_values: [i16; 2],
    /// Effective primary/secondary GU element/status IDs (`0..=9`).
    pub elements: [Element; 2],
    /// Effective weapon defense bonus.
    pub defense: u8,
    /// Effective weapon affinity percentage (clamped to `-100..=100`).
    pub affinity: i8,
    /// Effective decoration slot count (clamped to `0..=3`).
    pub slots: u8,
    /// Effective GU `kireajiData` sharpness table row (`0..164`).
    pub sharpness_type: u8,
    /// Effective GU sharpness gauge level (`0..=12`, limit = `150 + 25 * level`).
    pub sharpness_level: u8,
    /// When true, `sharpness` overrides the table curve (must be non-decreasing with `sharpness[6] == 450`).
    pub use_custom_sharpness: bool,
    /// Optional seven-band cumulative sharpness curve (red..purple, final entry 450).
    pub sharpness: [u16; 7],
}

impl EffectiveWeaponStats {
    pub const EMPTY: Self = Self {
        attack: 0,
        element_values: [0; 2],
        elements: [Element::NONE; 2],
        defense: 0,
        affinity: 0,
        slots: 0,
        sharpness_type: 0,
        sharpness_level: 0,
        use_custom_sharpness: false,
        sharpness: [0; 7],
    };
}

/// Extra weapon detail-panel entries rendered using GU's native melee weapon slots.
///
/// All string pointers must remain valid NUL-terminated UTF-8 strings (static storage).
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct PanelInfo {
    /// Text for GU group 2 part 39/40 (same slot as phial / shelling type). Null hides the row.
    pub primary: *const c_char,
    /// Text for GU group 2 part 50/51 (same slot as Gunlance shelling LV label). Null hides the row.
    pub secondary_label: *const c_char,
    /// Non-negative number for GU group 2 part 52, or negative to hide the numeric field.
    pub secondary_value: i32,
    /// Optional line(s) appended after the weapon's base description on page 5. Null keeps base text.
    pub details_suffix: *const c_char,
}

impl PanelInfo {
    pub const EMPTY: Self = Self {
        primary: core::ptr::null(),
        secondary_label: core::ptr::null(),
        secondary_value: -1,
        details_suffix: core::ptr::null(),
    };
}

unsafe impl Sync for PanelInfo {}

/// One selectable customization entry projected into GU's smithy Equipment Upgrade menu.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(C)]
pub struct CustomizationOption {
    /// Row label shown in the smithy upgrade list (static NUL-terminated UTF-8).
    pub label: *const c_char,
    /// Zenny cost (0 for free).
    pub zenny: u32,
    /// Up to four optional material requirements (`Material::EMPTY` for unused slots).
    pub materials: [trade::Material; 4],
    /// Resulting per-instance payload if applied. All zeros clears custom parameters.
    pub next_params: CustomParams,
    /// True when this option matches the weapon's current state (shown dimmed / unselectable).
    pub active: bool,
}

impl CustomizationOption {
    /// Begin a named smithy submenu. Put a header before the first offer and
    /// each subsequent group (up to three). Empty groups are disabled.
    /// The reserved price is outside GU's legal range, so older WCM2 runtimes
    /// discard the header and continue displaying the offers as a flat list.
    pub const fn section(label: &'static core::ffi::CStr) -> Self {
        Self {
            label: label.as_ptr(),
            zenny: u32::MAX,
            ..Self::EMPTY
        }
    }

    pub fn is_section(&self) -> bool {
        self.zenny == u32::MAX
            && !self.label.is_null()
            && *self
                == Self {
                    label: self.label,
                    zenny: u32::MAX,
                    ..Self::EMPTY
                }
    }

    pub const EMPTY: Self = Self {
        label: core::ptr::null(),
        zenny: 0,
        materials: [trade::Material::EMPTY; 4],
        next_params: [0; MAX_PARAMS],
        active: false,
    };
}

unsafe impl Sync for CustomizationOption {}

/// Extra weapon detail-panel entries rendered using GU's native melee weapon slots.
/// Return `true` when `out` was populated.
pub type PanelFn = unsafe extern "C" fn(
    equipment_id: u16,
    upgrade: u16,
    params: *const CustomParams,
    out: *mut PanelInfo,
) -> bool;

/// Fill up to `capacity` smithy customization options for an independent weapon instance.
/// Return the number of entries written to `out`.
pub type ListOptionsFn = unsafe extern "C" fn(
    equipment_id: u16,
    upgrade: u16,
    params: *const CustomParams,
    out: *mut CustomizationOption,
    capacity: usize,
) -> usize;

/// Mutate seeded effective stats for an independent weapon instance based on `params`.
pub type ResolveStatsFn = unsafe extern "C" fn(
    equipment_id: u16,
    upgrade: u16,
    params: *const CustomParams,
    stats: *mut EffectiveWeaponStats,
);

/// Resident callbacks provided by an independent weapon plugin.
#[derive(Clone, Copy)]
#[repr(C)]
pub struct CustomizationProvider {
    pub panel: Option<PanelFn>,
    pub list_options: Option<ListOptionsFn>,
    pub resolve_stats: Option<ResolveStatsFn>,
}

impl CustomizationProvider {
    pub const EMPTY: Self = Self {
        panel: None,
        list_options: None,
        resolve_stats: None,
    };
}

unsafe impl Sync for CustomizationProvider {}

#[cfg(all(target_arch = "arm", target_endian = "little"))]
mod runtime {
    use super::{CustomParams, CustomizationProvider};
    use crate::{
        service,
        weapon::{WeaponId, style::RegisterError},
    };
    use core::mem::MaybeUninit;

    const SERVICE: service::Endpoint<Service> =
        service::Endpoint::new(c"mhgu::WeaponCustomizationV2", *b"WCM2");

    #[doc(hidden)]
    #[repr(C)]
    pub struct Service {
        pub bind: unsafe extern "C" fn(u16, *const CustomizationProvider) -> u32,
        pub params_for_actor: unsafe extern "C" fn(u32, *mut CustomParams) -> bool,
        pub params_for_instance: unsafe extern "C" fn(u32, *mut CustomParams) -> bool,
    }

    /// # Safety
    /// Publish once on the GU game thread during SDK runtime startup.
    #[doc(hidden)]
    pub unsafe fn publish(api: &'static Service) -> bool {
        unsafe { SERVICE.publish(api) }
    }

    /// Bind a resident customization provider to a registered independent weapon type.
    pub fn bind(
        weapon: WeaponId,
        provider: &'static CustomizationProvider,
    ) -> Result<(), RegisterError> {
        let api = unsafe { SERVICE.find_on_game_thread() }.ok_or(RegisterError::Invalid)?;
        match unsafe { (api.bind)(weapon.get(), provider) } {
            0 => Ok(()),
            2 => Err(RegisterError::Conflict),
            _ => Err(RegisterError::Invalid),
        }
    }

    /// Read the per-instance custom parameters of a live hunter's equipped independent weapon.
    /// Returns `None` when the actor has no independent weapon or the service is unavailable.
    ///
    /// # Safety
    /// `actor` must be a live hunter on the GU game thread.
    pub unsafe fn params_for_actor(actor: u32) -> Option<CustomParams> {
        let api = unsafe { SERVICE.find_on_game_thread() }?;
        let mut out = MaybeUninit::uninit();
        unsafe { (api.params_for_actor)(actor, out.as_mut_ptr()).then(|| out.assume_init()) }
    }

    /// Read the per-instance custom parameters of an owned weapon instance (`0` = currently equipped).
    pub fn params_for_instance(instance_id: u32) -> Option<CustomParams> {
        let api = unsafe { SERVICE.find_on_game_thread() }?;
        let mut out = MaybeUninit::uninit();
        unsafe {
            (api.params_for_instance)(instance_id, out.as_mut_ptr()).then(|| out.assume_init())
        }
    }
}

#[cfg(all(target_arch = "arm", target_endian = "little"))]
pub use runtime::{Service, bind, params_for_actor, params_for_instance, publish};

#[cfg(test)]
mod tests {
    use super::*;
    use core::mem::{align_of, offset_of, size_of};

    #[test]
    fn section_headers_are_distinct_from_offers() {
        let header = CustomizationOption::section(c"Custom");
        assert!(header.is_section());
        assert!(header.zenny > trade::MAX_ZENNY);
        assert!(!CustomizationOption { zenny: 0, ..header }.is_section());
        assert!(
            !CustomizationOption {
                label: core::ptr::null(),
                ..header
            }
            .is_section()
        );
    }

    #[test]
    fn effective_weapon_stats_layout_matches_c_abi() {
        assert_eq!(size_of::<EffectiveWeaponStats>(), 28);
        assert_eq!(align_of::<EffectiveWeaponStats>(), 2);
        assert_eq!(offset_of!(EffectiveWeaponStats, attack), 0);
        assert_eq!(offset_of!(EffectiveWeaponStats, element_values), 2);
        assert_eq!(offset_of!(EffectiveWeaponStats, elements), 6);
        assert_eq!(offset_of!(EffectiveWeaponStats, defense), 8);
        assert_eq!(offset_of!(EffectiveWeaponStats, affinity), 9);
        assert_eq!(offset_of!(EffectiveWeaponStats, slots), 10);
        assert_eq!(offset_of!(EffectiveWeaponStats, sharpness_type), 11);
        assert_eq!(offset_of!(EffectiveWeaponStats, sharpness_level), 12);
        assert_eq!(offset_of!(EffectiveWeaponStats, use_custom_sharpness), 13);
        assert_eq!(offset_of!(EffectiveWeaponStats, sharpness), 14);
    }
}
