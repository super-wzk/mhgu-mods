//! MHXR conventions for GU ports. Based on knivesphere's Accel Axe implementation.
#![no_std]

#[cfg(all(target_arch = "arm", target_endian = "little"))]
pub mod effects;
pub mod input;
pub mod motion;
#[cfg(all(target_arch = "arm", target_endian = "little"))]
pub mod weapon;
