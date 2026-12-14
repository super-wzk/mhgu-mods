//! Retained global hooks (10 sites, plus 4 isolated CommonLarge private vtable slots).
use core::ffi::c_void;

unsafe extern "C" {
    static nef_boundary_entries: [u32; 10];
    static mut nef_originals: [u32; 10];
    static mut nef_resume: [u32; 10];
    static nef_replays: [u32; 4];
}
core::arch::global_asm!(include_str!("native_hooks.S"), options(raw));

// (bridge, RVA, first two words of the GU 1.4 entry)
const SITES: [(usize, u32, u32, u32); 10] = [
    (0, 0xc90b50, 0xe92d4ff0, 0xe28db01c),
    (1, 0x8826fc, 0xe92d4010, 0xe1a04000),
    (2, 0x327bb4, 0xe1a06001, 0xe1a01000),
    (3, 0x2f0f04, 0xe92d4ff0, 0xe24dd00c),
    (4, 0x174018, 0xe1a00009, 0xebfca747),
    (5, 0x1751a0, 0xe59d0048, 0xebfca2e5),
    (6, 0x177570, 0xe1a0300b, 0xebfc99f1),
    (7, 0x1741fc, 0xe1a00009, 0xe1a02005),
    (8, 0x1752f4, 0xe6bf2070, 0xe1a00005),
    (9, 0x177770, 0xe1a0200b, 0xe5d01008),
];

const REPLAY: [(usize, u32); 1] = [(2, 0x327bbc)];

unsafe fn save(i: usize, address: u32) {
    unsafe { core::ptr::addr_of_mut!(nef_originals).cast::<u32>().add(i).write(address) }
}

pub(super) fn install() -> bool {
    let base = forge::mem::text_addr();
    unsafe {
        for (_, rva, a, b) in SITES {
            let code = (base + rva) as *const u32;
            if code.read() != a || code.add(1).read() != b {
                forge::log::prelude::error!("nef: unexpected GU code at {rva:x}");
                return false;
            }
        }
        for (i, offset) in REPLAY {
            core::ptr::addr_of_mut!(nef_resume)
                .cast::<u32>()
                .add(i)
                .write(base + offset);
            if let Some(&replay) = nef_replays.get(i) {
                save(i, replay);
            }
        }
        for (i, rva, _, _) in SITES {
            let mut original = core::ptr::null();
            forge::sys::hook::forge_hook_create(
                (base + rva) as *const c_void,
                nef_boundary_entries[i] as *const c_void,
                &mut original,
            );
            if original.is_null() {
                forge::log::prelude::error!("nef: no continuation at {rva:x}");
                return false;
            }
            if i < 4 && nef_replays[i] == 0 {
                save(i, original as u32);
            }
        }
    }
    true
}
