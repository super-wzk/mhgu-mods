//! Ground reactions selected outside the combat EMC.
use crate::{lightning, port, sound};
use mhgu_sdk::monster::{
    ActionId,
    context::{MonsterContext, MotionSegment},
};

#[derive(Default)]
pub(super) struct Playback {
    thresholds: [u8; 8],
    track: &'static [MotionSegment<'static>],
}

// 97DDC calls 99DB8 with reset=1 when a part actually crosses its threshold.
// GU caps its displayed count at 14. Vita 8168AFC4 keeps counting up to 99,
// including parts which crossed on the same hit but did not win the reaction.
#[forge::hook(offset = 0x99db8)]
unsafe fn reset_part(actor: u32, part: u32, reset: u32) -> u32 {
    let result = original!(actor, part, reset);
    if reset == 1
        && part < 8
        && let Some(ctx) = unsafe { MonsterContext::from_raw(actor) }
        && ctx.kind() == port::SPECIES
    {
        lightning::with_reaction(&ctx, |state| {
            let count = &mut state.thresholds[part as usize];
            *count = (*count + 1).min(99);
        });
    }
    result
}

pub(super) fn counts(ctx: &MonsterContext<'_>) -> [u8; 8] {
    let recorded = lightning::with_reaction(ctx, |s| s.thresholds).unwrap_or_default();
    core::array::from_fn(|i| recorded[i].max(ctx.part_break_state(i as u8)))
}

pub(super) fn install() {
    forge::install_hook!(forge::mem::text_addr(), reset_part);
}

const fn motion(clip: u16) -> MotionSegment<'static> {
    MotionSegment {
        clip,
        markers: &[],
        transition: MotionSegment::ON_END,
    }
}

const FLINCH_101: &[MotionSegment<'static>] = &[motion(101)];
const FLINCH_100: &[MotionSegment<'static>] = &[motion(100)];
const LEFT_DOWN: &[MotionSegment<'static>] = &[motion(103), motion(118), motion(108)];
const RIGHT_DOWN: &[MotionSegment<'static>] = &[motion(104), motion(117), motion(107)];
const DEATH: &[MotionSegment<'static>] = &[MotionSegment {
    markers: &[4, 180],
    ..motion(113)
}];

pub(super) fn tick(ctx: &mut MonsterContext<'_>, action: ActionId) -> bool {
    let track = match (action.group, action.slot) {
        (11, 0) => DEATH,
        (10, 7) => lightning::with_reaction(ctx, |s| {
            if ctx.entering_action() {
                // 81B40C86 case 12 uses the incremented count. Latch the
                // choice for the full reaction, even if another part is hit.
                let part = ctx.break_reaction_part();
                let count = s.thresholds[usize::from(part)].max(ctx.part_break_state(part));
                s.track = match part {
                    0 | 7 => FLINCH_101,
                    3 | 5 if count % 2 == 0 => LEFT_DOWN,
                    4 | 6 if count % 2 == 0 => RIGHT_DOWN,
                    _ => FLINCH_100,
                };
            }
            s.track
        })
        .unwrap_or(&[]),
        _ => return false,
    };
    let first = |clip| if matches!(clip, 100 | 101) { 7 } else { 0 };
    if !ctx.entering_action() {
        sound::sample(ctx, ctx.motion_sample());
    }
    if let Some(initial) = track.first() {
        ctx.tick_motion_sequence_with(
            first(initial.clip),
            track,
            |ctx, clip| {
                sound::begin(ctx, clip, first(clip), None);
                let blend = match clip {
                    113 => 6,
                    100 | 101 | 103 | 104 => 4,
                    _ => 0,
                };
                lightning::blend_frames(ctx, blend, 0)
            },
            |ctx, clip, frame, _| sound::pose(ctx, clip, frame, false),
            |ctx| {
                // GU credits the actor on entry to group 11. Leave the corpse in
                // its terminal pose and let the native quest timer run.
                if action.group == 10 {
                    ctx.resume_emc();
                }
            },
        );
        if action.group == 11 {
            ctx.finish_slain_motion();
        }
    }
    true
}
