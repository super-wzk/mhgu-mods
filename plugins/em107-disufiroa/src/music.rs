//! FZ 818F8FD2 -> 818FAE0E case 18 -> 81666F8E -> 8202E2F2.
//! Only GU's BBG1 owns battle selection, fades, and quest result transitions.
use super::*;
use core::sync::atomic::{AtomicU32, Ordering};
use mhgu_sdk::sound::bgm;

static TRACK: AtomicU32 = AtomicU32::new(bgm::NO_OVERRIDE);
extern "C" fn select(_set_id: u16) -> u32 {
    TRACK.load(Ordering::Relaxed)
}
pub fn register() {
    if !bgm::register(port::SPECIES, c"sound\\bgm\\em\\bgm_em107_00", select) {
        forge::log::prelude::error!("em107 BBG1 registration failed");
    }
}
pub fn clear() {
    TRACK.store(bgm::NO_OVERRIDE, Ordering::Relaxed);
}

// The 23602 quest has a single active 107. Keep return history on the
// spawn, independent of the HUD and of how often GU polls the resolver.
#[derive(Default)]
pub(super) struct Score {
    intro: bool,
    reentry: bool,
}
impl Controller {
    pub fn score(&mut self, ctx: &MonsterContext<'_>, slain: bool, rage: bool) {
        if slain || ctx.health().0 == 0 {
            clear();
            return;
        }
        if !ctx.in_active_area() {
            if self.score.intro || self.phase == 2 {
                self.score.reentry = true;
            }
            clear();
            return;
        }
        let track = if self.request == 66 {
            540
        } else if matches!(self.clip, 131 | 143) || self.phase == 2 {
            // +1497 records the interrupted intro. +1452 changing at 950
            // must not restart a 615 which is still playing.
            if self.score.reentry || (self.phase == 2 && !self.score.intro) {
                616
            } else {
                self.score.intro = true;
                615
            }
        } else if rage {
            541
        } else {
            539
        };
        TRACK.store(track, Ordering::Relaxed);
    }
}

// 4E101C bank 3 (+6796), B6CAE0 expands each wave to 52 bytes and
// resolves request +92 to +136. Both rows must reference distinct waves
// at load time. Only rebind an already loaded private m72 bank for the
// next native area request. No retained pointer or forced stream restart.
pub fn map_music(event: bool) -> bool {
    unsafe {
        let sound = *((forge::mem::text_addr() + 0x1896f5c) as *const u32);
        if sound == 0 {
            return false;
        }
        let bank = *((sound + 6796) as *const u32);
        if bank == 0
            || AtomicU32::from_ptr((bank + 80) as *mut u32).load(Ordering::Acquire) & 0x51 != 1
            || *((bank + 104) as *const u32) != 4
            || *((bank + 140) as *const u32) != 2
        {
            return false;
        }
        let waves = *((bank + 136) as *const u32);
        let rows = *((bank + 108) as *const u32);
        if waves == 0 || rows == 0 {
            return false;
        }
        for i in 0..2u32 {
            let wave = waves + 52 * i;
            let row = rows + 140 * i;
            if *((row) as *const u16) != i as u16
                || *((wave + 20) as *const [u32; 2])
                    != [[424000, 4331200], [174700, 4319000]][i as usize]
            {
                return false;
            }
        }
        let index = u32::from(event);
        for row in [rows, rows + 140] {
            *((row + 92) as *mut u32) = index;
            *((row + 136) as *mut u32) = waves + 52 * index;
        }
    }
    true
}
