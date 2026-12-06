//! Variant 11's persistent break credits and stagger-driven model switches.
use crate::{port, reaction};
use mhgu_sdk::monster::context::MonsterContext;

pub(super) fn update(ctx: &mut MonsterContext<'_>) {
    let counts = reaction::counts(ctx);
    if ctx.locally_owned() {
        let mut mask = 0;
        for &(part, threshold, bit) in port::BREAK_CREDIT {
            if counts[usize::from(part)] >= threshold {
                mask |= bit;
            }
        }
        ctx.mark_broken_parts(mask);
    }
    for &(group, part, before, after) in port::BODY_VISIBILITY {
        let changed = counts
            .get(usize::from(part))
            .is_some_and(|&count| count > 0);
        ctx.set_draw_group_visible(group, if changed { after } else { before });
    }
}

const DRAW_GROUP_COUNT: u16 = 23;

/// Toggles full-body visibility (e.g. during warp clip 182), leaving groups
/// `15..23` to the tail and break updaters that already ran earlier in `tick`.
pub(super) fn set_hidden(ctx: &mut MonsterContext<'_>, hidden: bool) {
    if hidden {
        for group in 0..DRAW_GROUP_COUNT {
            ctx.set_draw_group_visible(group, false);
        }
    } else {
        for group in 0..port::TAIL_GROUP {
            ctx.set_draw_group_visible(group, true);
        }
    }
}
