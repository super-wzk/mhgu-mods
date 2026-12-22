//! Adapted from the supplied composite kit. Both GU outer hit paths
//! have their own stack argument count and consume the native result.
use super::{read, write};
use core::cell::UnsafeCell;
const ELEM_BITS: [u32; 5] = [0x10, 0x20, 0x200, 0x40, 0x80];
const ELEM_ALL_MASK: u32 = 0x2f0;
const ELEM_SKIP_MASK: u32 = 0x00208000;
enum CompositeKind {
    Okiko,
    Flame,
}
impl CompositeKind {
    const fn ratios(&self) -> [u16; 5] {
        match self { Self::Okiko => [80, 0, 0, 80, 40], Self::Flame => [70,0,0,0,70] }
    }
    const fn mask(&self) -> u32 {
        match self { Self::Okiko => 0x10 | 0x40 | 0x80, Self::Flame => 0x10 | 0x80 }
    }
    const fn primary_bit(&self) -> u32 {
        0x10
    }
}
unsafe fn is_player(actor: u32) -> bool {
    if actor == 0 {
        return false;
    }
    let vtbl = unsafe { read::<u32>(actor, 0) };
    if vtbl == 0 {
        return false;
    }
    let fn_ptr = unsafe { read::<u32>(vtbl, 0x1b4) };
    if fn_ptr == 0 {
        return false;
    }
    let f: unsafe extern "C" fn(u32, u32) -> u32 = unsafe { core::mem::transmute(fn_ptr) };
    unsafe { f(actor, 0x300) == 1 }
}

/// Resolve the attacker `uPlayer`'s equipped weapon composite element from a hit object.
unsafe fn composite_for_hit(hit: u32) -> Option<CompositeKind> {
    if hit == 0 {
        return None;
    }
    // Skip early-exit / non-damage hits (verified at 0x176af4..0x176b50 & 0x173a4c..0x173aac).
    if unsafe { read::<u8>(hit, 0x3a) } == 0x42 {
        return None;
    }
    if unsafe { read::<u8>(hit, 0x6d) } != 1 {
        return None;
    }
    if unsafe { read::<u16>(hit, 0x50) } == 0 {
        return None;
    }
    let orig_mask = unsafe { read::<u32>(hit, 0x48) };
    if (orig_mask & ELEM_SKIP_MASK) != 0 || (orig_mask & ELEM_ALL_MASK) != ELEM_BITS[0] {
        return None;
    }

    // Attacker actor pointer (verified at 0x176b58..0x176b98 & 0x173ab4..0x173adc).
    let actor = if unsafe { read::<u8>(hit, 0x10) } == 0 {
        unsafe { read::<u32>(hit, 0x0c) }
    } else if unsafe { read::<u8>(hit, 0x6e) } == 0 {
        unsafe { read::<u32>(hit, 0x70) }
    } else {
        0
    };
    if !unsafe { is_player(actor) } {
        return None;
    }

    // Player equipment manager at `*(u32*)(actor + 0x13c4) + 4`, slot 0 via `0xdf814`.

    let cat = super::weapon(actor);
    if cat == 0 || cat & super::SILVER != 0 {
        return None;
    }
    if cat & super::FLAME != 0 {
        let projectile = unsafe { read::<u8>(hit, 0x10) } != 0;
        // Only this bow and HBG are ranged. The HBG loads just one
        // elemental round (Fire 1). Keep the fire-only mask gate above.
        if projectile != matches!(cat & 31, 11 | 17) {return None;}
        return Some(CompositeKind::Flame);
    }
    // Preserve fixed gunlance explosions and unrelated player-owned
    // shells. Only the bow can supply a ranged carrier for this set.
    if unsafe { read::<u8>(hit, 0x10) } != 0 && cat != 17 {
        return None;
    }
    Some(CompositeKind::Okiko)
}
unsafe fn gui_set_text(panel: u32, group: u32, part: u32, cstr: *const u8) {
    let f: unsafe extern "C" fn(u32, u32, u32, *const u8) =
        unsafe { core::mem::transmute(forge::mem::text_addr() + 0x56e808) };
    unsafe { f(panel, group, part, cstr) };
}

// ============================================================================
// 5. Active Hit State Machine (Multi-Element Damage + Dominant-Element VFX)
// ============================================================================

#[derive(Clone, Copy)]
struct ActiveHit {
    active: bool,
    mgr: u32,
    target: u32,
    hit: u32,
    orig_mask: u32,
    ratios: [u16; 5],
    next_idx: usize,
    best_bit: u32,
    best_score: u32,
}

impl ActiveHit {
    const fn empty() -> Self {
        Self {
            active: false,
            mgr: 0,
            target: 0,
            hit: 0,
            orig_mask: 0,
            ratios: [0; 5],
            next_idx: 0,
            best_bit: 0,
            best_score: 0,
        }
    }
}

struct SyncCell<T>(UnsafeCell<T>);
unsafe impl<T> Sync for SyncCell<T> {}

static ACTIVE_HIT: SyncCell<ActiveHit> = SyncCell(UnsafeCell::new(ActiveHit::empty()));

struct HitGuard {
    prev: ActiveHit,
    hit: u32,
    orig_mask: u32,
    armed: bool,
}

impl HitGuard {
    #[inline]
    unsafe fn enter(mgr: u32, hit: u32, target: u32) -> Self {
        let prev = unsafe { *ACTIVE_HIT.0.get() };
        if let Some(kind) = unsafe { composite_for_hit(hit) } {
            let orig_mask = unsafe { read::<u32>(hit, 0x48) };
            let comp_mask = (orig_mask & !ELEM_ALL_MASK) | kind.mask();
            unsafe {
                write::<u32>(hit, 0x48, comp_mask);
                *ACTIVE_HIT.0.get() = ActiveHit {
                    active: true,
                    mgr,
                    target,
                    hit,
                    orig_mask,
                    ratios: kind.ratios(),
                    next_idx: 0,
                    best_bit: kind.primary_bit(),
                    best_score: 0,
                };
            }
            Self {
                prev,
                hit,
                orig_mask,
                armed: true,
            }
        } else {
            unsafe {
                *ACTIVE_HIT.0.get() = ActiveHit::empty();
            }
            Self {
                prev,
                hit: 0,
                orig_mask: 0,
                armed: false,
            }
        }
    }
}

impl Drop for HitGuard {
    #[inline]
    fn drop(&mut self) {
        if self.armed {
            unsafe {
                write::<u32>(self.hit, 0x48, self.orig_mask);
            }
        }
        unsafe {
            *ACTIVE_HIT.0.get() = self.prev;
        }
    }
}

// ============================================================================
// 6. Combat Hooks (`hit_main`, `hit_alt`, `hitzone_elem_pass`)
// ============================================================================

/// Primary melee/weapon hit resolution (`0x176ad0`, 8 integer args: `r0..r3` + 4 stack u32s).
#[forge::hook(offset = 0x176ad0)]
unsafe fn hit_main(a0: u32, hit: u32, a2: u32, a3: u32, a4: u32, a5: u32, a6: u32, a7: u32) -> u32 {
    if !mhgu_sdk::service::on_game_thread() {
        return original!(a0, hit, a2, a3, a4, a5, a6, a7);
    }
    let _guard = unsafe { HitGuard::enter(a0, hit, a2) };
    original!(a0, hit, a2, a3, a4, a5, a6, a7)
}

/// Alternate hit resolution (`0x173a24`, 7 integer args: `r0..r3` + 3 stack u32s).
#[forge::hook(offset = 0x173a24)]
unsafe fn hit_alt(a0: u32, hit: u32, a2: u32, a3: u32, a4: u32, a5: u32, a6: u32) -> u32 {
    if !mhgu_sdk::service::on_game_thread() {
        return original!(a0, hit, a2, a3, a4, a5, a6);
    }
    let _guard = unsafe { HitGuard::enter(a0, hit, a2) };
    original!(a0, hit, a2, a3, a4, a5, a6)
}

/// Per-element hitzone passthrough (`0x173944`: `mov r0, r2; bx lr`).
///
/// Called by MHGU in exact fixed order (Fire -> Water -> Thunder -> Ice -> Dragon) for every
/// set bit in `hit + 0x48`. Scales each active component's hitzone by its Frontier percentage
/// (`(hz * ratio + 50) / 100`) and tracks the dominant component (`max(hz * ratio)`).
///
/// On the LAST active component of the hit, disarms the state machine (leaving the 6th post-hit
/// call at `0x177f34`/`0x174834` untouched) and updates `hit + 0x48` to ONLY `best_bit` so that
/// MHGU's subsequent `hit_vfx` (`0x1798cc`) automatically plays the dominant element's hit VFX.
#[forge::hook(offset = 0x173944)]
unsafe fn hitzone_elem_pass(mgr: u32, target: u32, hz: u32) -> u32 {
    if !mhgu_sdk::service::on_game_thread() {
        return original!(mgr, target, hz);
    }
    let state = unsafe { &mut *ACTIVE_HIT.0.get() };
    if !state.active || state.mgr != mgr || state.target != target {
        return original!(mgr, target, hz);
    }

    let mut idx = state.next_idx;
    while idx < 5 && state.ratios[idx] == 0 {
        idx += 1;
    }
    if idx >= 5 {
        state.active = false;
        return original!(mgr, target, hz);
    }

    let ratio = state.ratios[idx] as u32;
    let score = hz.saturating_mul(ratio);
    let eff_hz = (score + 50) / 100;

    if score > state.best_score {
        state.best_score = score;
        state.best_bit = ELEM_BITS[idx];
    }

    state.next_idx = idx + 1;

    // Check whether another active component remains in this hit's element loop.
    let mut has_more = false;
    let mut j = state.next_idx;
    while j < 5 {
        if state.ratios[j] > 0 {
            has_more = true;
            break;
        }
        j += 1;
    }

    if !has_more {
        state.active = false;
        let vfx_mask = (state.orig_mask & !ELEM_ALL_MASK) | state.best_bit;
        unsafe { write::<u32>(state.hit, 0x48, vfx_mask) };
    }

    eff_hz
}

// ============================================================================

unsafe fn label(panel: u32, desc: u32, cat: u16) {
    if cat & super::SILVER != 0 || cat == (super::FLAME | 11) { return; }
    if panel != 0 && desc != 0 {
        unsafe {
            gui_set_text(
                panel,
                read(desc, 0),
                read::<u16>(desc, 6) as u32,
                (if cat & super::FLAME != 0 { c"炎" } else { c"炽冻" }).as_ptr().cast(),
            )
        }
    }
}
#[forge::hook(offset = 0x586574)]
unsafe fn equip_elem_ui(panel: u32, record: u32, other: u32, first: u32, second: u32) -> u32 {
    let result = original!(panel, record, other, first, second);
    let cat = unsafe { crate::gear::displayed(panel, record) };
    if cat == crate::gear::TONFA {
        crate::gear::mark_display(panel, cat);
    }
    if cat != 0 {
        unsafe { label(panel, first, cat) }
    }
    result
}
#[forge::hook(offset = 0x58801c)]
unsafe fn equip_elem_single_ui(panel: u32, record: u32, other: u32, desc: u32, slot: u32) -> u32 {
    let result = original!(panel, record, other, desc, slot);
    if slot == 0 {
        let cat = unsafe { crate::gear::displayed(panel, record) };
        if cat != 0 {
            unsafe { label(panel, desc, cat) }
        }
    }
    result
}
pub(super) fn install(base: u32) {
    forge::install_hook!(base, hit_main);
    forge::install_hook!(base, hit_alt);
    forge::install_hook!(base, hitzone_elem_pass);
    forge::install_hook!(base, equip_elem_ui);
    forge::install_hook!(base, equip_elem_single_ui);
}
