//! GU 1.4 quest-counter query and unlock hook (`0x3d7e90`).
use alloc::vec::Vec;
use core::sync::atomic::{AtomicBool, AtomicU32, Ordering};
use mhgu_sdk::{
    quest::{self, UnlockCallback, UnlockDecision},
    sync::Shared,
};

static UNLOCK_CALLBACKS: Shared<Vec<UnlockCallback>> = Shared::new(Vec::new());
static HOOK_INSTALLED: AtomicBool = AtomicBool::new(false);
static BYPASS_HOOK: AtomicBool = AtomicBool::new(false);
static ACTIVE_SCRIPT: AtomicU32 = AtomicU32::new(0);

// The GU counter asks its unlock script about the quest ID. Registered plugins
// may override a quest's availability or fall back to GU's native check.
#[forge::hook(offset = 0x3d7e90)]
unsafe fn quest_open(script: u32, answer: u32, number: u32) -> u32 {
    if BYPASS_HOOK.load(Ordering::Acquire) {
        return original!(script, answer, number);
    }
    let previous = ACTIVE_SCRIPT.swap(script, Ordering::AcqRel);
    let decision = UNLOCK_CALLBACKS.with(|callbacks| {
        callbacks
            .iter()
            .map(|cb| cb(number))
            .find(|decision| !matches!(decision, UnlockDecision::Native))
            .unwrap_or(UnlockDecision::Native)
    });
    ACTIVE_SCRIPT.store(previous, Ordering::Release);
    match decision {
        UnlockDecision::Native => original!(script, answer, number),
        UnlockDecision::Unlocked => {
            unsafe {
                *(answer as *mut u8) = 1;
            }
            0
        }
        UnlockDecision::Locked => {
            unsafe {
                *(answer as *mut u8) = 0;
            }
            0
        }
    }
}

unsafe extern "C" fn register_unlock(callback: UnlockCallback) -> i32 {
    if !mhgu_sdk::service::on_game_thread() {
        return 1;
    }
    UNLOCK_CALLBACKS.with(|callbacks| {
        if !callbacks
            .iter()
            .any(|&existing| existing as usize == callback as usize)
        {
            callbacks.push(callback);
        }
    });
    if !HOOK_INSTALLED.swap(true, Ordering::AcqRel) {
        forge::install_hook!(forge::mem::text_addr(), quest_open);
    }
    0
}

unsafe extern "C" fn is_unlocked(number: u32) -> i32 {
    if !mhgu_sdk::service::on_game_thread() {
        return -1;
    }
    let base = forge::mem::text_addr();
    let script = match ACTIVE_SCRIPT.load(Ordering::Acquire) {
        0 => unsafe { *((base + 0x188c4c8) as *const u32) },
        active => active,
    };
    if script == 0 {
        return -1;
    }
    let mut answer: u8 = 0;
    let prev = BYPASS_HOOK.swap(true, Ordering::AcqRel);
    let query: unsafe extern "C" fn(u32, u32, u32) -> u32 =
        unsafe { core::mem::transmute(base + 0x3d7e90) };
    unsafe { query(script, &mut answer as *mut u8 as u32, number) };
    BYPASS_HOOK.store(prev, Ordering::Release);
    i32::from(answer != 0)
}

pub(crate) fn install() {
    static SERVICE: quest::Service = quest::Service {
        register_unlock,
        is_unlocked,
    };
    unsafe {
        quest::publish(&SERVICE);
    }
}
