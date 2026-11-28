//! Retain resources referenced by SDK overlays.
use super::gu;
use alloc::collections::BTreeMap;
use core::{ffi::CStr, sync::atomic::Ordering};
use mhgu_sdk::sync::Shared;

static RESOURCES: Shared<BTreeMap<(u32, &'static CStr), u32>> = Shared::new(BTreeMap::new());

unsafe fn read(addr: u32) -> u32 {
    unsafe { (addr as *const u32).read_unaligned() }
}

pub(super) enum Load {
    Pending,
    Ready(u32),
    Missing,
}

pub(super) fn load(kind: u32, path: &'static CStr) -> Option<u32> {
    match request(kind, path) {
        Load::Ready(ptr) => Some(ptr),
        _ => None,
    }
}

pub(super) fn request(kind: u32, path: &'static CStr) -> Load {
    let base = forge::mem::text_addr();
    let cached = RESOURCES.with(|r| r.get(&(kind, path)).copied());
    let ptr = match cached {
        Some(ptr) => ptr,
        None => unsafe {
            let manager = read(base + 0x2126a64);
            if manager == 0 {
                return Load::Missing;
            }
            let load: unsafe extern "C" fn(u32, u32, *const core::ffi::c_char, u32) -> u32 =
                core::mem::transmute(read(read(manager) + 48));
            let ptr = load(manager, base + kind, path.as_ptr(), 1);
            if ptr == 0 {
                return Load::Missing;
            }
            // Keep the resource alive while native objects can use it.
            let (kept, duplicate) = RESOURCES.with(|r| match r.entry((kind, path)) {
                alloc::collections::btree_map::Entry::Vacant(slot) => (*slot.insert(ptr), false),
                alloc::collections::btree_map::Entry::Occupied(slot) => (*slot.get(), true),
            });
            if duplicate {
                gu!(0x887660, ptr);
            }
            kept
        },
    };
    let flags = unsafe { core::sync::atomic::AtomicU32::from_ptr((ptr + 80) as *mut u32) }
        .load(Ordering::Acquire);
    match flags & 0x51 {
        0 => Load::Pending,
        1 => Load::Ready(ptr),
        _ => Load::Missing,
    }
}
