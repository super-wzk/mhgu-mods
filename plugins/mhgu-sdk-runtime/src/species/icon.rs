//! Extended quest icon codes (`>= 197`) and GU's monster sprite renderer.
use super::DEFINITIONS;
use core::{
    ffi::{CStr, c_void},
    sync::atomic::{AtomicBool, Ordering},
};
use mhgu_sdk::sync::Shared;

/// Temporary one-based sentinel bytes written into `rQuestData + 224..229` during
/// quest UI rendering so extended `u32` icon codes (`>= 197`) pass through GU's
/// 5-byte icon layout and `sub_3A3178` without truncation.
/// 15 slots (`241..=255`) cover up to 3 quests x 5 icons (`sub_61FC1C`).
const SENTINEL_BASE: u8 = 241;
const MAX_SENTINELS: usize = 15;

#[derive(Clone, Copy)]
struct ActiveOverrides {
    count: u8,
    codes: [u32; MAX_SENTINELS],
}

impl ActiveOverrides {
    const EMPTY: Self = Self {
        count: 0,
        codes: [0; MAX_SENTINELS],
    };
}

static ACTIVE: Shared<ActiveOverrides> = Shared::new(ActiveOverrides::EMPTY);
static TEXTURE_HOOKS: AtomicBool = AtomicBool::new(false);
static QUEST_ICON_HOOKS: AtomicBool = AtomicBool::new(false);

fn texture(tile: u32) -> Option<&'static CStr> {
    if tile < 196 {
        return None;
    }
    DEFINITIONS.with(|defs| {
        defs.values()
            .find(|d| d.data.icon == Some(tile))?
            .data
            .texture
    })
}

fn resolve_code(raw: u32) -> u32 {
    if (u32::from(SENTINEL_BASE)..=255).contains(&raw) {
        let idx = (raw - u32::from(SENTINEL_BASE)) as usize;
        let mapped = ACTIVE.with(|active| {
            if idx < usize::from(active.count) {
                Some(active.codes[idx])
            } else {
                None
            }
        });
        if let Some(code) = mapped {
            return code;
        }
    }
    raw
}

/// Temporarily project manifest-declared `icons` overrides onto `desc + 224..229`
/// for the duration of `f`, restoring the original bytes and sentinel state on return.
pub(crate) fn with_quest_icons<R>(descs: &[u32], f: impl FnOnce() -> R) -> R {
    let mut patched: [(u32, [u8; 5]); 3] = [(0, [0; 5]); 3];
    let mut patched_len = 0usize;
    let mut next = ActiveOverrides::EMPTY;

    for &desc in descs.iter().take(3) {
        if desc == 0 {
            continue;
        }
        let quest_id = unsafe { *((desc + 8) as *const u32) };
        let Some(overrides) = crate::quest::manifest_icons(quest_id) else {
            continue;
        };
        let slot_ptr = (desc + 224) as *mut [u8; 5];
        let saved = unsafe { *slot_ptr };
        let mut temp = saved;
        for (slot, ov) in overrides.into_iter().enumerate() {
            match ov {
                Some(0) => temp[slot] = 0,
                Some(code) if code <= 196 => temp[slot] = code as u8,
                Some(code) => {
                    let idx = usize::from(next.count);
                    if idx < MAX_SENTINELS {
                        next.codes[idx] = code;
                        next.count += 1;
                        temp[slot] = SENTINEL_BASE + idx as u8;
                    }
                }
                None if saved[slot] >= SENTINEL_BASE => {
                    let idx = usize::from(next.count);
                    if idx < MAX_SENTINELS {
                        next.codes[idx] = u32::from(saved[slot]);
                        next.count += 1;
                        temp[slot] = SENTINEL_BASE + idx as u8;
                    }
                }
                None => {}
            }
        }
        unsafe { *slot_ptr = temp };
        patched[patched_len] = (desc, saved);
        patched_len += 1;
    }

    if patched_len == 0 {
        return f();
    }

    let prev = ACTIVE.with(|active| {
        let old = *active;
        *active = next;
        old
    });
    let ret = f();
    ACTIVE.with(|active| *active = prev);
    for &(desc, saved) in &patched[..patched_len] {
        unsafe { *((desc + 224) as *mut [u8; 5]) = saved };
    }
    ret
}

// EXT stores one-based bytes. GU resolves 142–186 through its Hyper table.
#[forge::hook(offset = 0x3a3178)]
unsafe fn quest_code(manager: u32, code: u32) -> u32 {
    let effective = resolve_code(code);
    if effective >= 197 {
        if texture(effective - 1).is_some() {
            effective
        } else {
            0
        }
    } else {
        original!(manager, effective)
    }
}

#[forge::hook(offset = 0x56ef50)]
unsafe fn draw(panel: u32, group: u32, part: u32, tile: u32, sheets: u32) -> u32 {
    match texture(tile) {
        Some(path) => unsafe { crate::weapon::icon::draw_texture(panel, group, part, path) },
        None => original!(panel, group, part, tile, sheets),
    }
}

// 613170 tests the raw EXT byte again after drawing each quest-board sprite.
// The two original successors both consume r0 (layout) and r6 (overlay group).
extern "C" fn overlay_branch(code: u32) -> u32 {
    let effective = resolve_code(code);
    let hyper = (142..=196).contains(&effective);
    forge::mem::text_addr() + if hyper { 0x613320 } else { 0x613370 }
}

#[unsafe(naked)]
unsafe extern "C" fn board_overlay() {
    core::arch::naked_asm!(
        "push {{r0, lr}}", "mov r0, r7", "bl {branch}", "mov ip, r0",
        "pop {{r0, lr}}", "bx ip", branch = sym overlay_branch,
    );
}

#[forge::hook(offset = 0x61fc1c)]
unsafe fn quest_triple_icons(a1: u32, a2: u32, a3: u32, list: u32) -> u32 {
    if list == 0 {
        return original!(a1, a2, a3, list);
    }
    let descs = unsafe { *(list as *const [u32; 3]) };
    with_quest_icons(&descs, || original!(a1, a2, a3, list))
}

#[forge::hook(offset = 0x621680)]
unsafe fn quest_confirm_icons(a1: u32, desc: u32, a3: u32) -> u32 {
    with_quest_icons(&[desc], || original!(a1, desc, a3))
}

pub(super) fn install() {
    if TEXTURE_HOOKS.swap(true, Ordering::AcqRel) {
        return;
    }
    let base = forge::mem::text_addr();
    forge::install_hook!(base, quest_code);
    forge::install_hook!(base, draw);
    unsafe {
        forge::sys::hook::forge_hook_create(
            (base + 0x613318) as *const c_void,
            board_overlay as *const c_void,
            core::ptr::null_mut(),
        );
    }
}

pub(crate) fn ensure_quest_icon_hooks() {
    if QUEST_ICON_HOOKS.swap(true, Ordering::AcqRel) {
        return;
    }
    install();
    crate::stage::ensure_board_detail_hook();
    let base = forge::mem::text_addr();
    forge::install_hook!(base, quest_triple_icons);
    forge::install_hook!(base, quest_confirm_icons);
}
