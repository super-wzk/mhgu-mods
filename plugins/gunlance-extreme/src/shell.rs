//! Use GU's ammunition storage and Wyvern Fire timer.
use crate::{native, program, read, write};
use mhgu_sdk::weapon::style::{action, hunter};

const AMMO: u32 = 11138;
const MAX_AMMO: u32 = 11140;
const COOLDOWN: u32 = 13096;
pub unsafe fn ammo(actor: u32) -> u8 {
    unsafe { read(actor, AMMO) }
}

pub unsafe fn capacity(actor: u32) -> u8 {
    unsafe { read(actor, MAX_AMMO) }
}

pub unsafe fn sync_ammo(actor: u32, count: u8) {
    unsafe { write(actor, AMMO, count.min(capacity(actor))) };
}

pub unsafe fn can_reload(actor: u32) -> bool {
    unsafe { ammo(actor) < capacity(actor) }
}

pub unsafe fn reload(actor: u32, full: bool) {
    unsafe {
        let add = if full { capacity(actor) } else { 1 };
        native!(0x2ad4f4, actor, u32::from(add));
    }
}

pub unsafe fn cooled(actor: u32) -> bool {
    unsafe { cooldown(actor) <= 0. }
}

pub unsafe fn cooldown(actor: u32) -> f32 {
    unsafe { read(actor, COOLDOWN) }
}

pub unsafe fn artillery_expert(actor: u32) -> bool {
    [175, 287]
        .into_iter()
        .any(|id| unsafe { hunter::has_skill(actor, id) })
}

// GU skillData entries 268 and 286 include Recoil Down +2 (Stonefist).
pub(super) unsafe fn reduced_recoil(actor: u32, include_first_tier: bool) -> bool {
    unsafe {
        (include_first_tier && hunter::has_skill(actor, 104))
            || [102, 103, 268, 286].into_iter().any(|id| hunter::has_skill(actor, id))
    }
}

pub(super) unsafe fn set_wyvern_cooldown(actor: u32, duration: f32) {
    unsafe {
        // 81206C9A truncates after each independent modifier.
        let mut ticks = (duration * 0.5) as u16;
        if artillery_expert(actor) {
            ticks = (f32::from(ticks) * program::WYVERN_COOLDOWN_STRONG_REDUCTION) as u16;
        }
        if hunter::has_skill(actor, 176) {
            ticks = (f32::from(ticks) * program::WYVERN_COOLDOWN_WEAK_REDUCTION) as u16;
        }
        write(actor, COOLDOWN, 2. * f32::from(ticks));
    }
}

// AA Flare's final native action fires in phase 0. After GU has queued the
// shot, use the same timer as Extreme's regular Wyvern Fire.
#[forge::hook(offset = 0x11b0244)]
unsafe fn aa_flare(actor: u32) -> u32 {
    let starting = unsafe {
        crate::active(actor)
            && matches!(action::current(actor), (action::GROUP, 135..=137))
            && read::<u8>(actor, 5) == 0
    };
    let result = original!(actor);
    if starting && unsafe { read::<u8>(actor, 5) == 1 } {
        unsafe { set_wyvern_cooldown(actor, program::timer(program::WYVERN_COOLDOWN)) };
    }
    result
}

pub fn install() {
    forge::install_hook!(forge::mem::text_addr(), aa_flare);
}

pub unsafe fn shell_type(actor: u32) -> u32 {
    unsafe { native!(0x27c708, actor, 27) % 3 }
}

pub unsafe fn consume(actor: u32, limit: u8) -> u8 {
    unsafe {
        let count = ammo(actor).min(limit);
        if count != 0 {
            native!(0x2ad4f4, actor, (-i32::from(count)) as u32);
        }
        count
    }
}
