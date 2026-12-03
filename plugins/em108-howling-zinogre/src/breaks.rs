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
