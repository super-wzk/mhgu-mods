//! 尸山血海的双手共持刀招式、1.0x 原速动作与战技「尸横遍野」（三段血刃连斩）。
//! 伤害为纯物理斩击，所有命中均按武器基础攻击力 / 10 累积出血异常。
use crate::{
    ash::{LIONS_CLAW_ID, WeaponCategory},
    equipment::Set,
    media::Media,
    moveset::{Charge, Cue, Damage, Graph, Hit, Key::*, Links, Move, Timeline, Transfer},
};
use mhgu_sdk::{
    combat::collision::CachedHitShape,
    particle, sound,
    weapon::style::{action::MotionBanks, part_motion::Socket},
};

include!("../target/assets/rivers.rs");

pub const BANK: &core::ffi::CStr = cr"player\mot\tarnished\rivers";
const HEAVY_LINKS: Links = &[(X, LIGHT_2), (Pair, CROUCH_POKE), (Skill, CORPSE_1)];
const BLOOD_ARC_FORWARD: f32 = 145.;

const fn cut(frames: (u16, u16), group: u8, motion: u16, stop: u8, bleed: u16) -> Hit {
    Hit {
        frames,
        group,
        bleed,
        damage: Damage::Cut { motion, stop },
    }
}

const fn arc(frames: (u16, u16), motion: u16, bleed: u16) -> Hit {
    Hit {
        frames,
        group: 1,
        bleed,
        damage: Damage::BloodArc {
            motion,
            stop: 0,
            radius: BLOOD_ARC_RADIUS,
            forward: BLOOD_ARC_FORWARD,
        },
    }
}

pub static SET: Set = Set {
    name: c"rivers",
    category: WeaponCategory::Katana,
    bleed: true,
    graph: Graph {
        idle: IDLE,
        walk: WALK,
        charge: Some(Charge {
            hold: CHARGED_HEAVY,
            release: HEAVY,
            full: HEAVY_CHARGE_END,
        }),
        super_armor_frames: 4,
        opening_guard: None,
        upright: &[],
        transfer: TRANSFER,
        draw: &[(X, DASH), (Pair, CROUCH_POKE), (Skill, CORPSE_1)],
        drawn: &[
            (X, LIGHT_1),
            (A, CHARGED_HEAVY),
            (Pair, CROUCH_POKE),
            (Skill, CORPSE_1),
        ],
        transitions: &[
            (IDLE, LIGHT_1, u16::MAX, 3),
            (IDLE, CHARGED_HEAVY, u16::MAX, 0),
            (IDLE, CROUCH_POKE, u16::MAX, 3),
            (IDLE, CORPSE_1, u16::MAX, 3),
            (IDLE, LIONS_CLAW, u16::MAX, 3),
            (LIGHT_1, LIGHT_2, LIGHT_1_TIME.chain + 12, 5),
            (LIGHT_2, LIGHT_3, LIGHT_2_TIME.chain + 10, 5),
            (CROUCH_POKE, LIGHT_2, CROUCH_POKE_TIME.chain + 10, 5),
            (CORPSE_1, CORPSE_2, CORPSE_1_TIME.chain + 16, 4),
            (CORPSE_2, CORPSE_3, CORPSE_2_TIME.chain + 14, 4),
        ],
        ashes: &[(LIONS_CLAW_ID, LIONS_CLAW)],
        moves: &[
            Move {
                slot: LIGHT_1,
                cost: 0,
                timeline: LIGHT_1_TIME,
                links: &[
                    (X, LIGHT_2),
                    (A, CHARGED_HEAVY),
                    (Pair, CROUCH_POKE),
                    (Skill, CORPSE_1),
                ],
                hits: &[cut(HIT_200, 0, 32, 2, 100)],
                pull: None,
            },
            Move {
                slot: LIGHT_2,
                cost: 0,
                timeline: LIGHT_2_TIME,
                links: &[
                    (X, LIGHT_3),
                    (A, CHARGED_HEAVY),
                    (Pair, CROUCH_POKE),
                    (Skill, CORPSE_1),
                ],
                hits: &[cut(HIT_210, 0, 33, 2, 100)],
                pull: None,
            },
            Move {
                slot: LIGHT_3,
                cost: 0,
                timeline: LIGHT_3_TIME,
                links: &[(Pair, CROUCH_POKE), (Skill, CORPSE_1)],
                hits: &[cut(HIT_220, 0, 36, 3, 110)],
                pull: None,
            },
            Move {
                slot: HEAVY,
                cost: 0,
                timeline: HEAVY_TIME,
                links: HEAVY_LINKS,
                hits: &[cut(HIT_300, 0, 46, 4, 120)],
                pull: None,
            },
            Move {
                slot: CHARGED_HEAVY,
                cost: 0,
                timeline: CHARGED_HEAVY_TIME,
                links: HEAVY_LINKS,
                hits: &[cut(HIT_305, 0, 68, 6, 140)],
                pull: None,
            },
            Move {
                slot: CROUCH_POKE,
                cost: 0,
                timeline: CROUCH_POKE_TIME,
                links: &[(X, LIGHT_2), (A, CHARGED_HEAVY), (Skill, CORPSE_1)],
                hits: &[cut(HIT_330, 0, 34, 2, 100)],
                pull: None,
            },
            Move {
                slot: DASH,
                cost: 0,
                timeline: DASH_TIME,
                links: &[
                    (X, LIGHT_2),
                    (A, CHARGED_HEAVY),
                    (Pair, CROUCH_POKE),
                    (Skill, CORPSE_1),
                ],
                hits: &[cut(HIT_320, 0, 36, 2, 100)],
                pull: None,
            },
            Move {
                slot: CORPSE_1,
                cost: 90,
                timeline: CORPSE_1_TIME,
                links: &[(Skill, CORPSE_2), (X, LIGHT_2), (Pair, CROUCH_POKE)],
                // 2 swings: blade MV 24 (bleed 85%) + blood arc MV 16 (bleed 50%) each.
                hits: &[
                    cut(HIT_3900, 0, 24, 2, 85),
                    arc(HIT_3920, 16, 50),
                    cut(HIT_3901, 0, 24, 2, 85),
                    arc(HIT_3921, 16, 50),
                ],
                pull: None,
            },
            Move {
                slot: CORPSE_2,
                cost: 110,
                timeline: CORPSE_2_TIME,
                links: &[(Skill, CORPSE_3), (X, LIGHT_2), (Pair, CROUCH_POKE)],
                // 3 swings: blade MV 21 (bleed 85%) + blood arc MV 14 (bleed 50%) each.
                hits: &[
                    cut(HIT_3902, 0, 21, 2, 85),
                    arc(HIT_3922, 14, 50),
                    cut(HIT_3903, 0, 21, 2, 85),
                    arc(HIT_3923, 14, 50),
                    cut(HIT_3904, 0, 21, 2, 85),
                    arc(HIT_3924, 14, 50),
                ],
                pull: None,
            },
            Move {
                slot: CORPSE_3,
                cost: 80,
                timeline: CORPSE_3_TIME,
                links: &[(X, LIGHT_1), (Pair, CROUCH_POKE)],
                // Finisher: blade MV 40 (bleed 100%) + blood arc MV 26 (bleed 70%).
                hits: &[cut(HIT_3905, 0, 40, 5, 100), arc(HIT_3925, 26, 70)],
                pull: None,
            },
            Move {
                slot: LIONS_CLAW,
                cost: 150,
                timeline: LIONS_CLAW_TIME,
                links: &[
                    (X, LIGHT_2),
                    (A, CHARGED_HEAVY),
                    (Pair, CROUCH_POKE),
                    (Skill, CORPSE_1),
                ],
                hits: &[cut(HIT_3000, 0, 95, 7, 130)],
                pull: None,
            },
        ],
    },
    motions: MotionBanks::new([BANK]),
    hands: GRIPS,
    back: BACK,
    media: Media {
        blades: &[BLADE],
        shapes: CachedHitShape::new(cr"er\tarnished\rivers"),
        effects: particle::Bank::new(
            cr"effect\pel\tarnished\rivers",
            include_bytes!("../target/assets/rivers_routes.bin"),
        ),
        sounds: sound::Bank::new(cr"sound\se\pl\tarnished\rivers"),
        edges: &EDGES,
    },
};
