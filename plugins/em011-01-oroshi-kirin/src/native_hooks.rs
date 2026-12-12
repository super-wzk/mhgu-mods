//! GU functions only. Reuse the Lucent ARM bridge including stacked arguments.
use core::ffi::c_void;

pub const SITES:[u32;9]=[0x48c388,0x48c4f0,0xd707ec,0x6ff74,0xd71e54,0xd748d4,0xd7049c,0x70028,0x3fbcb4];
unsafe extern "C" {
    static oroshi_boundary_entries:[u32;9];
    static mut oroshi_originals:[u32;9];
}
core::arch::global_asm!(include_str!("native_hooks.S"),options(raw));
pub(super) fn install() -> bool {
    for (i,offset) in SITES.into_iter().enumerate() {
        let mut original = core::ptr::null();
        unsafe {
            if matches!(offset,0x48c4f0|0x6ff74|0x70028|0x3fbcb4) {
                original=mhgu_sdk::monster::species::shared_entry(offset,oroshi_boundary_entries[i]) as *const c_void;
            } else {forge::sys::hook::forge_hook_create(
                (forge::mem::text_addr()+offset) as *const c_void,
                oroshi_boundary_entries[i] as *const c_void, &mut original); }
            if original.is_null() {
                forge::log::prelude::error!("oroshi: no continuation at {offset:x}");
                return false;
            }
            core::ptr::addr_of_mut!(oroshi_originals).cast::<u32>().add(i).write(original as u32);
        }
    }
    true
}
