//! Shared quest-board row render hook (`0x61225C`) dispatching to both
//! custom stage carrier lookup and weapon icon room-draw tracking.

#[forge::hook(offset = 0x61225c)]
unsafe fn quest_board_row(panel: u32, mode: u32, index: u32, quests: u32, page: u32) -> u32 {
    let quest = quests.wrapping_add(index.wrapping_mul(10328));
    unsafe {
        crate::stage::with_board_row_carrier(index, quests, || {
            crate::weapon::icon::with_quest_board_draw(panel, quest, || {
                original!(panel, mode, index, quests, page)
            })
        })
    }
}

pub(super) fn install(base: u32) {
    forge::install_hook!(base, quest_board_row);
}
