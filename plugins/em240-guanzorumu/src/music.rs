//! Exact MHF-Z `sub_81077516` BGM state machine for Normal Guanzorumu (`em240_00`) on Map 91 (`m75d`):
//! - Pre-encounter (`REQ_WAIT_INTRO`, `clip 180` on throne): `NO_OVERRIDE` -> plays Map 91 ambient (`696` `s_m091_00`).
//! - Phase 1 (`6:1` `REQ_INTRO` `clip 147` -> Phase 1 combat): `691` (`s_mhf098is`); if hunter leaves/carts and re-enters Area 1: `692` (`s_mhf098`).
//! - Phase 2 (`6:2` `REQ_AWAKEN` `clip 148` -> Phase 2 combat): `693` (`s_mhf099is`); if hunter leaves/carts and re-enters Area 1: `694` (`s_mhf099`).
//! - Slain / destroyed: `NO_OVERRIDE` so GU's native quest-clear fanfare owns fades & victory music.

use super::*;
use core::sync::atomic::{AtomicU32, Ordering};
use mhgu_sdk::sound::bgm;

static TRACK: AtomicU32 = AtomicU32::new(bgm::NO_OVERRIDE);

extern "C" fn select(_set_id: u16) -> u32 {
    TRACK.load(Ordering::Relaxed)
}

pub fn register() {
    if !bgm::register(port::SPECIES, c"sound\\bgm\\em\\bgm_em240_00", select) {
        forge::log::prelude::error!("em240 BBG1 registration failed");
    }
}

pub fn clear() {
    TRACK.store(bgm::NO_OVERRIDE, Ordering::Relaxed);
}

#[derive(Default)]
pub(crate) struct Score {
    p1_started: bool,
    p1_reentry: bool,
    p2_started: bool,
    p2_reentry: bool,
}

impl Controller {
    pub(crate) fn update_bgm(&mut self, ctx: &MonsterContext<'_>, slain: bool) {
        if slain || ctx.health().0 == 0 {
            clear();
            return;
        }
        if !ctx.in_active_area() {
            if self.phase >= 1 || self.clip == 148 {
                if self.score.p2_started {
                    self.score.p2_reentry = true;
                }
            } else if self.score.p1_started {
                self.score.p1_reentry = true;
            }
            clear();
            return;
        }
        // Pre-intro waiting on the throne (`REQ_WAIT_INTRO`, before `REQ_OPENING` `6:1`) keeps Map 91 ambient (`696`).
        if self.request == ai::REQ_WAIT_INTRO
            || (!self.intro_done && self.request != ai::REQ_OPENING && self.phase == 0)
        {
            clear();
            return;
        }
        let track = if self.request == ai::REQ_AWAKEN || self.clip == 148 || self.phase >= 1 {
            if self.score.p2_reentry {
                694
            } else {
                self.score.p2_started = true;
                693
            }
        } else if self.score.p1_reentry {
            692
        } else {
            self.score.p1_started = true;
            691
        };
        TRACK.store(track, Ordering::Relaxed);
    }
}
