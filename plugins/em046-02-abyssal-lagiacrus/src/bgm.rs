//! BBG1 selection is read-only. Camera controllers prepare their own STQR references.
use core::ffi::CStr;
use mhgu_sdk::{monster::MonsterKind, sound::bgm};
#[path = "../../quest_stqr.rs"]
mod quest_stqr;

const ABYSSAL: MonsterKind = MonsterKind(0x022e);
const CEADEUS: MonsterKind = MonsterKind(0x043a);
const GOLDBEARD: MonsterKind = MonsterKind(0x053a);
const DIRE: MonsterKind = MonsterKind(0x050d);

const PATH_ABYSSAL: &CStr = c"sound\\bgm\\battle\\bgm_em046_02";
const PATH_CEADEUS: &CStr = c"sound\\bgm\\battle\\bgm_ceadeus";
const PATH_DIRE: &CStr = c"sound\\bgm\\battle\\bgm_miralis";

static CE_BANK: quest_stqr::Bank = quest_stqr::Bank::new(PATH_CEADEUS);
static DIRE_BANK: quest_stqr::Bank = quest_stqr::Bank::new(PATH_DIRE);

unsafe extern "C" {
    fn ce_theme(kind: u32) -> u32;
}

fn ce_track(kind: MonsterKind) -> u32 {
    match unsafe { ce_theme(u32::from(kind.0)) } {
        id @ (0x09e3 | 0x09e4) => id,
        _ => bgm::NO_OVERRIDE,
    }
}

extern "C" fn ceadeus(_: u16) -> u32 { ce_track(CEADEUS) }
extern "C" fn goldbeard(_: u16) -> u32 { ce_track(GOLDBEARD) }
extern "C" fn abyssal(_: u16) -> u32 { 0x09e2 }
extern "C" fn dire(_: u16) -> u32 { 0x09e7 }

pub(super) fn prepare_ceadeus() { CE_BANK.prepare(); }
pub(super) fn prepare_dire() { DIRE_BANK.prepare(); }

#[unsafe(no_mangle)]
extern "C" fn ce_quest_bank(seq: u32) -> u32 { CE_BANK.mount(seq) }

#[unsafe(no_mangle)]
extern "C" fn ce_drop_bank() { CE_BANK.release(); }

#[unsafe(no_mangle)]
extern "C" fn dire_intro_bank() -> u32 { DIRE_BANK.track(0x09e8) }

#[unsafe(no_mangle)]
extern "C" fn dire_drop_bank() { DIRE_BANK.release(); }

use core::sync::atomic::{AtomicU32, Ordering};
static READY: AtomicU32 = AtomicU32::new(0);
pub(super) fn ready(bit: u32) -> bool { READY.load(Ordering::Acquire) & bit != 0 }

pub(super) fn bind_all() {
    for (bit, kind, path, select) in [
        (1, ABYSSAL, PATH_ABYSSAL, abyssal as extern "C" fn(u16) -> u32),
        (2, CEADEUS, PATH_CEADEUS, ceadeus),
        (4, GOLDBEARD, PATH_CEADEUS, goldbeard),
        (8, DIRE, PATH_DIRE, dire),
    ] {
        if bgm::register(kind, path, select) {
            READY.fetch_or(bit, Ordering::Release);
        } else {
            forge::log::prelude::error!("water BBG1 registration failed for {:#06x}", kind.0);
        }
    }
}
