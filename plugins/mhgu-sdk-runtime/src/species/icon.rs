//! Private quest icon bytes and GU's monster sprite renderer.
use super::DEFINITIONS;
use core::ffi::{CStr, c_void};

fn texture(tile: u32) -> Option<&'static CStr> {
    if !(196..=254).contains(&tile) {
        return None;
    }
    DEFINITIONS.with(|defs| {
        defs.values()
            .filter_map(|d| d.custom.as_ref())
            .find(|d| d.icon == tile)?
            .texture
    })
}

// EXT stores one-based bytes. GU resolves 142–186 through its Hyper table.
#[forge::hook(offset = 0x3a3178)]
unsafe fn quest_code(manager: u32, code: u32) -> u32 {
    if texture(code.wrapping_sub(1)).is_some() {
        code
    } else {
        original!(manager, code)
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
    let hyper = code >= 142 && texture(code - 1).is_none();
    forge::mem::text_addr() + if hyper { 0x613320 } else { 0x613370 }
}

#[unsafe(naked)]
unsafe extern "C" fn board_overlay() {
    core::arch::naked_asm!(
        "push {{r0, lr}}", "mov r0, r7", "bl {branch}", "mov ip, r0",
        "pop {{r0, lr}}", "bx ip", branch = sym overlay_branch,
    );
}

pub(super) fn install() {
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
