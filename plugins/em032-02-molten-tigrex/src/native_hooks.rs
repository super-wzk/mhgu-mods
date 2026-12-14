//! GU 1.4. Site numbers are the C/ARM bridge ABI, not a dense list of detours.
use core::ffi::c_void;

const SITES: [u32; 6] = [0, 0, 0, 0, 0, 0x69c258];
unsafe extern "C" {
    static molten_boundary_entries: [u32; SITES.len()];
    static mut mt_originals: [u32; SITES.len()];
}
core::arch::global_asm!(include_str!("native_hooks.S"),options(raw));

pub(super) fn install() -> bool {
    for (i, offset) in SITES.into_iter().enumerate() {
        if offset == 0 {
            continue;
        }
        let mut original = core::ptr::null();
        unsafe {
            forge::sys::hook::forge_hook_create(
                (forge::mem::text_addr() + offset) as *const c_void,
                molten_boundary_entries[i] as *const c_void,
                &mut original,
            );
            if original.is_null() {
                forge::log::prelude::error!("molten: no continuation at {offset:x}");
                return false;
            }
            core::ptr::addr_of_mut!(mt_originals).cast::<u32>().add(i).write(original as u32);
        }
    }
    true
}
