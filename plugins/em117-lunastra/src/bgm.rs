//! Mainline 906780cd. The retail bank already contains the looped Teostra stream.
use mhgu_sdk::sound::bgm;

extern "C" fn select(_: u16) -> u32 {
    0x001b
}

pub(super) fn bind() -> bool {
    if !bgm::register(super::port::SPECIES, c"sound\\bgm\\battle\\bgm_bt", select) {
        forge::log::prelude::error!("Lunastra em117: BattleBgmV1 registration failed");
        return false;
    }
    true
}
