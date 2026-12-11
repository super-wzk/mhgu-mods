//! The per-actor draw choices from 81D4F13A, including the two wing breaks.
use crate::{COLLAPSE, WAKE_WAIT, port::*, with_state};
use mhgu_sdk::monster::{ActionId, context::MonsterContext};

const BREAKS: [(usize, i16, u16); 8] = [
    (0, PARAM_HEAD_BREAK, 2),
    (1, PARAM_BACK_BREAK, 4),
    (2, PARAM_WING_A_BREAK, 8),
    (3, PARAM_WING_B_BREAK, 16),
    (2, PARAM_WING_A_TIP_BREAK, 32),
    (3, PARAM_WING_B_TIP_BREAK, 64),
    (5, PARAM_LEG_A_BREAK, 128),
    (6, PARAM_LEG_B_BREAK, 256),
];

pub(super) fn apply(ctx: &mut MonsterContext<'_>, phase: u8, broken: u16) {
    for &(group, phases, required, forbidden) in BODY_GROUPS {
        let visible =
            phases & phase != 0 && broken & required == required && broken & forbidden == 0;
        ctx.set_draw_group_visible(group, visible);
    }
}

pub(super) fn update(ctx: &mut MonsterContext<'_>, action: ActionId) {
    let (awake, counts) = with_state(ctx, |s| (s.awake, s.part_hits));
    let phase = if matches!(action, COLLAPSE | WAKE_WAIT) {
        1
    } else if awake {
        4
    } else if ctx.is_enraged() {
        2
    } else {
        1
    };
    let mut broken = u16::from(ctx.tail_detached());
    for (part, threshold, bit) in BREAKS {
        let hits = counts[part].max(ctx.part_break_state(part as u8));
        if i16::from(hits) >= threshold {
            broken |= bit;
        }
    }
    apply(ctx, phase, broken);
}
