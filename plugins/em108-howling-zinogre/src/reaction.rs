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
    slain_started: bool,
}

// 97DDC calls 99DB8 with reset=1 when a part actually crosses its threshold.
// GU caps its displayed count at 14. Vita 8168AFC4 keeps counting up to 99,
// including parts which crossed on the same hit but did not win the reaction.
pub(super) fn on_part_threshold(ctx: &MonsterContext<'_>, part: u8) {
    if part < 8 && ctx.kind() == port::SPECIES {
        lightning::with_reaction(ctx, |state| {
            let count = &mut state.thresholds[part as usize];
            *count = (*count + 1).min(99);
        });
    }
}

pub(super) fn counts(ctx: &MonsterContext<'_>) -> [u8; 8] {
    let recorded = lightning::with_reaction(ctx, |s| s.thresholds).unwrap_or_default();
    core::array::from_fn(|i| recorded[i].max(ctx.part_break_state(i as u8)))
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
        (11, _) => {
            // GU A134C runs inside 0xADB3C before on_action_tick and flips
            // phase (status + 417) from 0 to 1 without starting clip 113.
            let started = lightning::with_reaction(ctx, |s| {
                let first = !s.slain_started;
                s.slain_started = true;
                first
            })
            .unwrap_or(false);
            if started && !ctx.entering_action() {
                sound::begin(ctx, 113, 0, None);
                let blend = lightning::blend_frames(ctx, 6, 0);
                ctx.play_clip_blended(113, 0, blend);
                return true;
            }
            DEATH
        }
        (10, 7) => lightning::with_reaction(ctx, |s| {
            s.slain_started = false;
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
        _ => {
            lightning::with_reaction(ctx, |s| s.slain_started = false);
            return false;
        }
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
