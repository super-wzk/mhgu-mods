//! The assembly table indexes are shared with moru_boundary_dispatch.
use core::ffi::c_void;
unsafe extern "C" {
    static moru_boundary_entries: [u32; 24];
    static mut moru_originals: [u32; 24];
}
core::arch::global_asm!(include_str!("native_hooks.S"), options(raw));

// (bridge, RVA, first two words of the GU 1.4 entry)
const SITES: [(usize, u32, u32, u32); 16] = [
    (4, 0x72d34, 0xe92d4bf0, 0xe1a08000),
    (6, 0xfc3764, 0xe92d4bf0, 0xe28db018),
    (7, 0xfb7c00, 0xe92d4bf0, 0xe28db018),
    (8, 0xfb83dc, 0xe92d41f0, 0xed2d8b02),
    (9, 0xaff40, 0xe3a02000, 0xeaffff96),
    (10, 0xb000c, 0xe92d48f0, 0xed2d8b06),
    (11, 0x3fb104, 0xe92d4ff0, 0xe28db01c),
    (12, 0x3fbb30, 0xe92d4070, 0xe1a06000),
    (13, 0x3fbed0, 0xe92d4df0, 0xe28db018),
    (14, 0x29c368, 0xe92d4bf0, 0xed2d8b06),
    (15, 0x3f97ec, 0xe92d4ff0, 0xe28db01c),
    (16, 0xfc528c, 0xe92d41f0, 0xed2d8b06),
    (17, 0x7dc2c, 0xe92d4ff0, 0xe24dd004),
    (19, 0xc24d8, 0xe92d4df0, 0xe28db018),
    (22, 0x12c2b0, 0xe92d41f0, 0xe24dd018),
    (23, 0xb839a8, 0xe92d41f0, 0xe24dd018),
];

// (bridge, primary slot, retail em072 implementation)
const PRIVATE: [(usize, usize, u32); 8] = [
    (0, 119, 0xfb199c),
    (1, 125, 0xfb28f8),
    (2, 132, 0xfc2af4),
    (3, 133, 0xfc14b4),
    (5, 107, 0x6bedc),
    (18, 78, 0x6fe48),
    (20, 0, 0xfb0474),
    (21, 1, 0xfb0568),
];

unsafe fn save(i: usize, address: u32) {
    unsafe { core::ptr::addr_of_mut!(moru_originals).cast::<u32>().add(i).write(address) }
}

/// The SDK clones this table once per species. Never write the retail table
/// or capture an already installed bridge as its own continuation.
pub(super) unsafe fn bind_private(actor: u32) -> bool {
    let base = forge::mem::text_addr();
    let table = unsafe { (actor as *const *mut u32).read() };
    if table.is_null() || table as u32 == base + 0x17eb25c {
        forge::log::prelude::error!("moru: no species vtable");
        return false;
    }
    unsafe {
        for (i, slot, rva) in PRIVATE {
            let seen = table.add(slot).read();
            if seen != base + rva && seen != moru_boundary_entries[i] {
                forge::log::prelude::error!("moru: slot {slot} unexpected target {seen:x}");
                return false;
            }
        }
        for (i, slot, rva) in PRIVATE {
            if table.add(slot).read() == base + rva {
                save(i, base + rva);
                table.add(slot).write(moru_boundary_entries[i]);
            }
        }
    }
    true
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
