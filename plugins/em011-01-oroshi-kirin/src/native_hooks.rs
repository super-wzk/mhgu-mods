//! GU 1.4. Indices are shared with native_hooks.S and oroshi_boundary_dispatch.
use core::{ffi::c_void, sync::atomic::{AtomicU32, Ordering}};
use mhgu_sdk::monster::{MonsterKind, species::SpeciesManager};

unsafe extern "C" {
    static oroshi_boundary_entries: [u32; 9];
    static mut oroshi_originals: [u32; 9];
    fn oroshi_retired(actor: u32);
}
core::arch::global_asm!(include_str!("native_hooks.S"), options(raw));

static PRIVATE: AtomicU32 = AtomicU32::new(0);
static DTOR: [AtomicU32; 2] = [const { AtomicU32::new(0) }; 2];

// Both GU destructors call the common base directly. Tail-call the selected
// original once with its caller's registers, LR and stack, even for delete.
unsafe extern "C" fn cleanup(actor: u32, slot: usize) -> u32 {
    unsafe { oroshi_retired(actor) };
    DTOR[slot].load(Ordering::Acquire)
}
macro_rules! destructor {
    ($fn:ident, $slot:literal) => {
        #[unsafe(naked)]
        unsafe extern "C" fn $fn() {
            core::arch::naked_asm!(
                "push {{r0-r3,r12,lr}}",
                "mov r1, #{slot}",
                "bl {cleanup}",
                "str r0, [sp, #16]",
                "pop {{r0-r3,r12,lr}}",
                "bx r12",
                slot = const $slot, cleanup = sym cleanup,
            )
        }
    };
}
destructor!(destroy, 0);
destructor!(delete, 1);

// The two shell functions are shared in larger packs. Install only on the
// first actual spawn in the audited five-species subset, after registration.
// Tuple: bridge index, GU RVA and the two original instructions.
const DIRECT: [(usize, u32, u32, u32); 7] = [
    (0, 0x48c388, 0xe92d4010, 0xe1a0e000),
    (1, 0x48c4f0, 0xe92d41f0, 0xe24dd008),
    (2, 0xd707ec, 0xe92d4ff0, 0xe28db01c),
    (4, 0xd71e54, 0xe92d4070, 0xe1a04000),
    (5, 0xd748d4, 0xe92d41f0, 0xed2d8b02),
    (6, 0xd7049c, 0xe92d4830, 0xe1a04000),
    (8, 0x3fbcb4, 0xe92d4010, 0xe1a04000),
];

fn supported_profile() -> bool {
    let Some(manager) = SpeciesManager::current() else { return false };
    (1..=0x0fff).all(|kind| {
        matches!(kind, 0x010b | 0x0213 | 0x0313 | 0x0220 | 0x0225)
            || !manager.is_registered(MonsterKind(kind))
    })
}

pub(super) unsafe fn bind_actor(actor: u32) -> bool {
    let base = forge::mem::text_addr();
    let address = unsafe { (actor as *const u32).read() };
    let host = base + 0x17a6810;
    if address == 0 || address == host { return false; }
    let table = address as *mut u32;
    let targets = unsafe { [
        destroy as *const () as u32, delete as *const () as u32,
        oroshi_boundary_entries[7], oroshi_boundary_entries[3],
    ] };
    let slots = [0usize, 1, 75, 78];
    let current = slots.map(|slot| unsafe { table.add(slot).read() });
    let bound = PRIVATE.load(Ordering::Acquire);
    if bound != 0 { return address == bound && current == targets; }
    let expected = [0xd70170, 0xd70174, 0x70028, 0x6fe48].map(|rva| base + rva);
    if current != expected || unsafe { table.add(5).read() } == base + 0xd76fc4 {
        return false;
    }
    // spawn.rs inserts its private Descriptor pointer before the ABI prefix.
    let descriptor = unsafe { table.sub(3).read() } as *const u32;
    if descriptor.is_null() || unsafe { descriptor.add(8).read() != address
        || descriptor.add(9).read() != host } || !supported_profile() {
        return false;
    }
    for (_, rva, first, second) in DIRECT {
        if unsafe { ((base + rva) as *const [u32; 2]).read_volatile() } != [first, second] {
            forge::log::prelude::error!("Oroshi: GU entry occupied {rva:x}");
            return false;
        }
    }
    for (i, rva, _, _) in DIRECT {
        let mut original = core::ptr::null();
        unsafe {
            forge::sys::hook::forge_hook_create(
                (base + rva) as *const c_void,
                oroshi_boundary_entries[i] as *const c_void, &mut original);
            if original.is_null() { return false; }
            oroshi_originals[i] = original as u32;
        }
    }
    DTOR[0].store(current[0], Ordering::Release);
    DTOR[1].store(current[1], Ordering::Release);
    unsafe {
        oroshi_originals[7] = current[2];
        oroshi_originals[3] = current[3];
        for (slot, target) in slots.into_iter().zip(targets) {
            table.add(slot).write(target);
        }
    }
    PRIVATE.store(address, Ordering::Release);
    true
}

// Ask GU's live roster before dereferencing an old shell owner. A roster miss
// alone is not destruction. A recycled address with a new identity is rejected.
#[unsafe(no_mangle)]
unsafe extern "C" fn oroshi_identity(actor: u32, stamp: *mut u32) -> i32 {
    let base = forge::mem::text_addr();
    let roster = unsafe { ((base + 0x1851fe0) as *const u32).read() };
    if roster == 0 || actor == 0 { return -1; }
    let Some(index) = (0..10usize).find(|&i| unsafe {
        ((roster + 28) as *const u32).add(i).read() == actor
    }) else { return -1 };
    if unsafe { (actor as *const u32).read() } != PRIVATE.load(Ordering::Acquire) {
        return -2;
    }
    let Some(ctx) = (unsafe { mhgu_sdk::monster::context::MonsterContext::from_raw(actor) })
        else { return -2 };
    if ctx.kind() != super::KIND || ctx.base_kind() != 11 || ctx.sub_kind() != 1 || ctx.roster_slot() != Some(index) {
        return -2;
    }
    let id = ctx.spawn();
    unsafe { stamp.write(u32::from(id.set_id) | (u32::from(id.revision) << 16)) };
    index as i32
}
