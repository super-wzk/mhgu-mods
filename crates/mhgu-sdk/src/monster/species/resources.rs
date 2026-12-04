//! Source paths within a GU enemy ARC, without a filename extension.
use core::ffi::CStr;

#[derive(Clone, Copy)]
#[repr(u8)]
pub enum ResourceSlot {
    Model = 0,
    TailModel = 1,
    ExtraModel = 2,
    ModelProperties = 3,
    Motion0 = 4,
    Motion1,
    Motion2,
    Motion3,
    Motion4,
    Motion5,
    Motion6,
    CameraMotion,
    SoundCall,
    SoundBank,
    SoundPointsCommon,
    SoundPointsUnique,
    EffectCommon,
    EffectUnique,
    EffectMotion0,
    EffectMotion1,
    EffectMotion2,
    EffectMotion3,
    EffectMotion4,
    EffectMotion5,
    EffectMotion6,
    Shell,
    Attack,
    ExtraAttack,
    HitSize,
    ExtraHitSize,
    Body,
    CameraBody,
    BaseParameters,
    Tuning,
    Parts,
    Commands = 37,
    Hyper,
    HyperG,
    AreaLink,
    AreaEat,
    MapInfo,
    AreaSelect,
    AreaPatrol,
    OptionalMotion,
    Carve0,
    Carve1,
    Carve2,
    Carve3,
    Carve4,
}

pub struct Resource {
    pub slot: ResourceSlot,
    pub path: &'static CStr,
}

/// A resident content module provides its own resources and quest metadata.
pub struct CustomSpecies {
    pub resources: &'static [Resource],
    pub name: &'static CStr,
    pub icon: SpeciesIcon,
    pub hunter_rank_points: u16,
    /// Enable GU's hunter awareness and escape checks for this species.
    pub alerts_hunters: bool,
}

/// Species icon shown in quest counters, target lock-on, and monster records.
pub enum SpeciesIcon {
    /// Zero-based GU monster atlas tile.
    Atlas(u32),
    /// One-based EXT icon byte (197–255) and a resident, extensionless GU TEX path.
    Texture { code: u8, path: &'static CStr },
}

#[derive(Clone, PartialEq, Eq)]
#[repr(C)]
#[doc(hidden)]
pub struct ResourceKeys {
    pub paths: [u32; 51],
    pub present: [u32; 2],
}

impl ResourceKeys {
    pub(super) fn compile(resources: &[Resource]) -> Option<Self> {
        let mut keys = Self {
            paths: [0; 51],
            present: [0; 2],
        };
        for resource in resources {
            let slot = resource.slot as usize;
            let mask = 1 << (slot % 32);
            let path = resource.path.to_bytes();
            if path.is_empty()
                || path.len() >= 64
                || !path.is_ascii()
                || path.contains(&b'/')
                || keys.present[slot / 32] & mask != 0
            {
                return None;
            }
            let mut crc = u32::MAX;
            for &b in path {
                crc ^= u32::from(b);
                for _ in 0..8 {
                    crc = (crc >> 1) ^ (0xedb88320 & 0u32.wrapping_sub(crc & 1));
                }
            }
            keys.paths[slot] = crc;
            keys.present[slot / 32] |= mask;
        }
        Some(keys)
    }
}
