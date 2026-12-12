//! Accel Axe hit shapes (we15_hit_data00..08 + burst) and converted MHXR sound banks.
//! Author / Credit: knivesphere (Bilibili / B站ID: knivesphere)
use mhgu_sdk::{
    combat::collision::CachedHitShape,
    weapon::style::{
        action::melee::{DamageKind, MonsterReaction, Strike, StrikePower},
        sound::Bank,
    },
};

pub const SHAPE_MELEE_1: usize = 0;
pub const SHAPE_MELEE_2: usize = 1;
pub const SHAPE_MELEE_3: usize = 2;
pub const SHAPE_MELEE_4: usize = 3;
pub const SHAPE_MELEE_5: usize = 4;
pub const SHAPE_MELEE_6: usize = 5;
pub const SHAPE_MELEE_7: usize = 6;
pub const SHAPE_MELEE_8: usize = 7;
pub const SHAPE_MELEE_9: usize = 8;
pub const SHAPE_BURST: usize = 9;
pub const SHAPE_CRESCENT: usize = 10;

static SHAPES: [CachedHitShape; 11] = [
    CachedHitShape::new(cr"player\hit\xr_ax\melee_1"),
    CachedHitShape::new(cr"player\hit\xr_ax\melee_2"),
    CachedHitShape::new(cr"player\hit\xr_ax\melee_3"),
    CachedHitShape::new(cr"player\hit\xr_ax\melee_4"),
    CachedHitShape::new(cr"player\hit\xr_ax\melee_5"),
    CachedHitShape::new(cr"player\hit\xr_ax\melee_6"),
    CachedHitShape::new(cr"player\hit\xr_ax\melee_7"),
    CachedHitShape::new(cr"player\hit\xr_ax\melee_8"),
    CachedHitShape::new(cr"player\hit\xr_ax\melee_9"),
    CachedHitShape::new(cr"player\hit\xr_ax\burst"),
    CachedHitShape::new(cr"player\hit\xr_ax\crescent"),
];

static WEAPON_SE: Bank = Bank::new(cr"sound\se\pl\xr_ax\weapon");
static COMMON_SE: Bank = Bank::new(cr"sound\se\pl\xr_ax\common");

pub unsafe fn preload() {
    for s in &SHAPES {
        unsafe { s.preload() };
    }
    unsafe {
        WEAPON_SE.preload();
        COMMON_SE.preload();
        crate::fx::preload();
        crate::gauge::ART.preload();
    }
}

pub unsafe fn play_weapon_se(actor: u32, cue: u8) {
    unsafe { WEAPON_SE.play(actor, cue) };
}

pub unsafe fn play_common_se(actor: u32, cue: u8) {
    unsafe { COMMON_SE.play(actor, cue) };
}

#[allow(clippy::too_many_arguments)]
pub unsafe fn submit_strike(
    actor: u32,
    shape_idx: usize,
    motion_value: u16,
    bonus_pct: u8,
    delay: f32,
    duration: f32,
    stun: u8,
    hitstop: u8,
    is_blast: bool,
) {
    let Some(shape) = SHAPES.get(shape_idx).and_then(|s| unsafe { s.load() }) else {
        return;
    };
    let strike = Strike {
        delay,
        duration,
        power: StrikePower {
            motion: motion_value,
            bonus: bonus_pct,
        },
        damage: if is_blast {
            DamageKind::Impact
        } else {
            DamageKind::Slash
        },
        stun,
        hitstop,
        deflectable: !is_blast,
        reaction: MonsterReaction::Native,
    };
    strike.submit(actor, &shape);
}
