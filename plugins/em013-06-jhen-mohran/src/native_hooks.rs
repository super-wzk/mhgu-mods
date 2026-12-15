//! The assembly table indexes are shared with jhen_boundary_dispatch.
//! Global hooks: 61 sites (removed #2/#7 -> BBG1, #31/#32/#59/#72 passthrough,
//! #30 folded into #29 @ 0x29b65c entry, #45 folded into #29/#61 to avoid 0x2e846c->0x18192c bypass,
//! #62 -> PUR1 particle::observe_release, #65/#66/#67/#69 -> MWS1).
//! Species private vtable slots (MonsterBase::CommonLarge): 8 slots (1, 6, 118, 125, 132, 187, 188, 213).
use core::ffi::c_void;

unsafe extern "C" {
    static jhen_boundary_entries: [u32; 92];
    fn jhen_line_accept(actor: u32) -> u32;
    fn jhen_line_hold(actor: u32) -> u32;
    fn jhen_model_opacity(); // Address only. C and GU use the ARM VFP ABI.
    static jhen_replays: [u32; 87];
    static mut jhen_resume: [u32; 87];
    static mut jhen_originals: [u32; 87];
}
core::arch::global_asm!(include_str!("native_hooks.S"), options(raw));

const RVA_COMMON_LARGE_VTABLE: u32 = 0x1734d44;
const RVA_FATALIS_VTABLE: u32 = 0x17acaf4;

// (bridge, RVA, first two words of the GU 1.4 entry)
const SITES: [(usize, u32, u32, u32); 61] = [
    (91, 0x500a18, 0xe1a05000, 0xe3a07000),
    (40, 0x26934, 0xe92d4ff0, 0xe28db01c),
    (53, 0x8c9c98, 0xe1a03000, 0xe59101e0),
    (90, 0x2d9d34, 0xe3020520, 0xe1a05004),
    (89, 0x2154, 0xe2811008, 0xe5801000),
    (0, 0x58a68, 0xe1a05001, 0xe1a04000),
    (1, 0x68318, 0xe1a05001, 0xe1a01002),
    (5, 0x55bb7c, 0xe1a01004, 0xe8bd4070),
    (18, 0x82de4, 0xe1a04000, 0xe3a05000),
    (19, 0xbf350, 0xe7b51000, 0xe5d105bc),
    (20, 0xbe018, 0xe24dd004, 0xed2d8b0c),
    (21, 0x98e4c, 0xe28dd004, 0xe8bd4ff0),
    (22, 0x72d44, 0xe3010420, 0xe7980000),
    (23, 0x723dc, 0xe30103c4, 0xe7940000),
    (24, 0x4a18b4, 0xe92d4830, 0xe1a04000),
    (25, 0x3aeab8, 0xe92d4bf0, 0xe1a07000),
    (26, 0x1de3c, 0xe1a05004, 0xe5f50230),
    (27, 0x149c8, 0xed2d8b0e, 0xe24dd010),
    (28, 0x1e964, 0xe5940234, 0xe3500000),
    (29, 0x29b65c, 0xe92d4830, 0xe1a04000),
    (33, 0x61baa0, 0xe92d4ff0, 0xe28db01c),
    (34, 0x61cacc, 0xed900a1c, 0xed911a00),
    (35, 0x61bde8, 0xe92d4c70, 0xe28db010),
    (36, 0x4d7504, 0xe5d23001, 0xe3530001),
    (37, 0x950f50, 0xe92d47f0, 0xed2d8b0e),
    (38, 0x2e8b04, 0xe92d4c10, 0xe28db008),
    (39, 0x24e5c, 0xed2d8b10, 0xe24dd010),
    (43, 0x2806e8, 0xe301047c, 0xe0845000),
    (44, 0x29fec4, 0xed2d8b02, 0xe24dd058),
    (46, 0x2e9728, 0xe24dd020, 0xe1a04000),
    (47, 0x2807a8, 0xe30114a8, 0xe7901001),
    (48, 0x2e9204, 0xed2d8b0a, 0xe24dd078),
    (49, 0x299f60, 0xe92d41f0, 0xe1a08000),
    (50, 0x954a68, 0xe92d4ff0, 0xe24dd004),
    (54, 0x53d554, 0xe92d4830, 0xe1a04000),
    (55, 0x923650, 0xe92d4ff0, 0xe28db01c),
    (56, 0x923420, 0xe92d4830, 0xe1a04000),
    (57, 0x94e250, 0xe92d4010, 0xe1a04000),
    (58, 0x60ebc8, 0xed2d8b08, 0xe24dd020),
    (60, 0x2e8c24, 0xe92d4c70, 0xe28db010),
    (61, 0x181934, 0xe1a06001, 0xe1a07000),
    (63, 0x22358, 0xe1a04000, 0xe5d40a09),
    (64, 0x48c418, 0xebf31950, 0xe5840000),
    (68, 0x4a2368, 0xe301036c, 0xe7940000),
    (70, 0x500064, 0xe24dd004, 0xed2d8b04),
    (71, 0x1813bc, 0xe92d41f0, 0xe24dd010),
    (73, 0x5024a4, 0xe3a0a000, 0xe30011a2),
    (74, 0x494074, 0xe1a04000, 0xe3010370),
    (75, 0x492a74, 0xe1a08001, 0xe1a05000),
    (76, 0x492dbc, 0xed2d8b10, 0xe24dd0f0),
    (77, 0x503b90, 0x1a000001, 0xe3a00000),
    (78, 0x503bb8, 0xe1b210b1, 0xe3811004),
    (80, 0x97df4, 0xe1a0a009, 0xe7ba6000),
    (81, 0x171350, 0xe92d4ff0, 0xe24dd004),
    (82, 0x2c461c, 0xe92d47f0, 0xe24dd008),
    (83, 0x2819a0, 0xe1a05000, 0xe1a04001),
    (84, 0x466124, 0xe92d4bf0, 0xe28db018),
    (85, 0x2d9ad8, 0xe92d4070, 0xe24dd008),
    (86, 0x2aa10c, 0xe92d4070, 0xe24dd008),
    (87, 0x494180, 0xe59f01a4, 0xe79f2000),
    (88, 0x494288, 0xe59f00a4, 0xe79f2000),
];

// (bridge, CommonLarge vtable slot, GU CommonLarge RVA)
const PRIVATE: [(usize, usize, u32); 5] = [
    (8, 6, 0x0c9eb0),   // init (tail-jumps to 0xAD59C)
    (9, 1, 0x0c9e80),   // deleting dtor (calls 0xC9D98 + heap free)
    (10, 118, 0x06d6ec), // spawn (CommonLarge: bx lr)
    (13, 125, 0x06d6f4), // dispatch (CommonLarge: bx lr)
    (16, 132, 0x06bf28), // presentation (CommonLarge: bx lr)
];

unsafe fn save(i: usize, address: u32) {
    unsafe {
        core::ptr::addr_of_mut!(jhen_originals)
            .cast::<u32>()
            .add(i)
            .write(address)
    }
}

/// The SDK clones the CommonLarge vtable once per registered species.
/// Verify species identity, SDK clone isolation (neither CommonLarge parent 0x1734D44
/// nor Fatalis 0x17ACAF4, and slot 5 getDTI differs from parent), and all expected
/// CommonLarge slot originals before mutating any slot. Never capture our own bridge
/// as its continuation on repeated spawns.
pub(super) unsafe fn bind_private(actor: u32) -> bool {
    if actor < 0x10000 {
        return false;
    }
    let packed_kind = unsafe { *((actor + 0xb5f0) as *const u16) };
    if packed_kind != 0x060d && packed_kind != 0x070d && packed_kind != 0x080d {
        forge::log::prelude::error!("jhen: unexpected species {packed_kind:x}");
        return false;
    }
    let base = forge::mem::text_addr();
    let parent = (base + RVA_COMMON_LARGE_VTABLE) as *const u32;
    let table = unsafe { (actor as *const *mut u32).read() };
    if table.is_null()
        || table as u32 == base + RVA_COMMON_LARGE_VTABLE
        || table as u32 == base + RVA_FATALIS_VTABLE
    {
        forge::log::prelude::error!("jhen: actor does not own isolated CommonLarge vtable");
        return false;
    }
    unsafe {
        if table.add(5).read() == parent.add(5).read() {
            forge::log::prelude::error!("jhen: vtable slot 5 matches CommonLarge parent");
            return false;
        }
        // Check all continuations before changing the SDK species clone.
        let direct = [
            (187usize, 0x06c0a8u32, jhen_line_accept as *const () as u32),
            (188, 0x06c0b0, jhen_line_hold as *const () as u32),
            (213, 0x06c1ac, jhen_model_opacity as *const () as u32),
        ];
        for (slot, rva, target) in direct {
            let old = table.add(slot).read();
            if old != base + rva && old != target {
                forge::log::prelude::error!("jhen: slot {slot} unexpected target {old:x}");
                return false;
            }
        }
        for (i, slot, rva) in PRIVATE {
            let seen = table.add(slot).read();
            if seen != base + rva && seen != jhen_boundary_entries[i] {
                forge::log::prelude::error!("jhen: slot {slot} unexpected target {seen:x}");
                return false;
            }
        }
        for (i, slot, rva) in PRIVATE {
            if table.add(slot).read() == base + rva {
                save(i, base + rva);
                table.add(slot).write(jhen_boundary_entries[i]);
            }
        }
        for (slot, _, target) in direct {
            table.add(slot).write(target);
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
                forge::log::prelude::error!("jhen: unexpected GU code at {rva:x}");
                return false;
            }
        }
        for (i, rva, _, _) in SITES {
            if i < 87 && jhen_replays[i] != 0 {
                core::ptr::addr_of_mut!(jhen_resume)
                    .cast::<u32>()
                    .add(i)
                    .write(base + rva + 8);
                save(i, jhen_replays[i]);
            }
            let mut original = core::ptr::null();
            forge::sys::hook::forge_hook_create(
                (base + rva) as *const c_void,
                jhen_boundary_entries[i] as *const c_void,
                &mut original,
            );
            if original.is_null() {
                forge::log::prelude::error!("jhen: no continuation at {rva:x}");
                return false;
            }
            match i {
                5 => save(i, base + 0xb84114),
                21 => save(i, base + 0x9a828),
                64 => save(i, base + 0x152960),
                87 | 88 | 89 | 90 | 91 => {}
                _ if jhen_replays[i] == 0 => save(i, original as u32),
                _ => {}
            }
        }
    }
    true
}
