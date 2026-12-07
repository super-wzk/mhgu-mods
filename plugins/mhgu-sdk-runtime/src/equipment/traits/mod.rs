//! Equipment combat/stat trait template registry, preset store, built-in GU native
//! traits (`mhgu:*`), and lazy combat/stat hooks (`ETR1` / `ETS1`).

#[cfg(all(target_arch = "arm", target_endian = "little"))]
mod builtin;
#[cfg(all(target_arch = "arm", target_endian = "little"))]
mod runtime;
#[cfg(all(target_arch = "arm", target_endian = "little"))]
pub(crate) use runtime::*;
