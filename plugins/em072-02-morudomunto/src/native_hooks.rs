//! Minimal global hooks retained on CommonLarge:
//!   0: 0x12c2b0 rInsectData (33rd kinsect row, model 033)
//!   1: 0xb839a8 insectData 7-language text
use core::ffi::c_void;
unsafe extern "C" {
    static moru_boundary_entries: [u32; 2];
    static mut moru_originals: [u32; 2];
}
core::arch::global_asm!(include_str!("native_hooks.S"), options(raw));

// (bridge, RVA, first two words of the GU 1.4 entry)
const SITES: [(usize, u32, u32, u32); 2] = [
    (0, 0x12c2b0, 0xe92d41f0, 0xe24dd018),
    (1, 0xb839a8, 0xe92d41f0, 0xe24dd018),
];

unsafe fn save(i: usize, address: u32) {
    unsafe { core::ptr::addr_of_mut!(moru_originals).cast::<u32>().add(i).write(address) }
}

pub(super) fn install() -> bool {
    let base = forge::mem::text_addr();
    unsafe {
        for (_, rva, a, b) in SITES {
            let code = (base + rva) as *const u32;
            if code.read() != a || code.add(1).read() != b {
                forge::log::prelude::error!("moru: unexpected GU code at {rva:x}");
                return false;
            }
        }
        for (i, rva, _, _) in SITES {
            let mut original = core::ptr::null();
            forge::sys::hook::forge_hook_create(
                (base + rva) as *const c_void,
                moru_boundary_entries[i] as *const c_void,
                &mut original,
            );
            if original.is_null() {
                forge::log::prelude::error!("moru: no continuation at {rva:x}");
                return false;
            }
            save(i, original as u32);
        }
    }
    true
}
