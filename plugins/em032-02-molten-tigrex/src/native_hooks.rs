//! GU 1.4. Site numbers are the C/ARM bridge ABI, not a dense list of detours.
use core::ffi::c_void;

const SITES: [u32; 6] = [0xe37570, 0x723d4, 0x4a24f8, 0x70028, 0xe1e90c, 0x69c258];
const PSL: usize = 3;
const TIGREX_TABLE: u32 = 0x17bf818;
const PSL_SLOT: usize = 75;
unsafe extern "C" {
    static molten_boundary_entries: [u32; SITES.len()];
    static mut mt_originals: [u32; SITES.len()];
}
core::arch::global_asm!(include_str!("native_hooks.S"),options(raw));

// Only called for the live 0x0220, sub-kind 2 actor in on_create. At main
// 0f44c0a spawn.rs gives it a permanent per-species copy with get_dti at 5.
// The same table is reused across actors and quests. Never patch the parent.
pub(super) unsafe fn bind_psl(actor: u32) -> bool {
    let base = forge::mem::text_addr();
    let parent = (base + TIGREX_TABLE) as *const u32;
    let table = unsafe { (actor as *const *mut u32).read() };
    if table.is_null() || table.cast_const() == parent {
        return false;
    }
    unsafe {
        if table.add(5).read() == parent.add(5).read() {
            return false;
        }
        let slot = table.add(PSL_SLOT);
        let handler = molten_boundary_entries[PSL];
        let original = core::ptr::addr_of_mut!(mt_originals).cast::<u32>().add(PSL);
        let expected = base + SITES[PSL];
        let current = slot.read();
        if current == handler {
            return original.read() == expected;
        }
        if current != expected || original.read() != 0 {
            return false;
        }
        original.write(current);
        // Publish only after mt_originals[3] is visible to the ARM bridge.
        core::sync::atomic::AtomicU32::from_ptr(slot)
            .store(handler, core::sync::atomic::Ordering::Release);
    }
    true
}

pub(super) fn install() -> bool {
    for (i, offset) in SITES.into_iter().enumerate() {
        if i == PSL {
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
