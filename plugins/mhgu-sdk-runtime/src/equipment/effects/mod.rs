//! Equipment effect template registry, preset store, built-in GU native templates,
//! and runtime lifecycle dispatch (`EEF1`).

#[cfg_attr(not(target_arch = "arm"), allow(dead_code))]
#[cfg(any(test, all(target_arch = "arm", target_endian = "little")))]
pub(super) mod schema;

#[cfg(all(target_arch = "arm", target_endian = "little"))]
mod builtin;
#[cfg(all(target_arch = "arm", target_endian = "little"))]
mod runtime;
#[cfg(all(target_arch = "arm", target_endian = "little"))]
pub(crate) use runtime::*;
