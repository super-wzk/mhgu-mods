//! Per-action callbacks for the Howling variant (Vita species 146, variant 11).
use crate::port;
use mhgu_sdk::monster::context::{MonsterContext, MotionSegment};

mod swings;
use swings::SWINGS;

// Every native damage and emitter boundary, ordered by pose time.
const LAST_MARKER: u32 = 438;
const AUDIO_HEADROOM: usize = 10;
const CAPACITY: usize = 2 * SWINGS.len() + 98 + 48 + AUDIO_HEADROOM + 18;
type Markers = ([u32; CAPACITY], usize);
const fn samples(airborne: bool) -> Markers {
    let mut a = [0; CAPACITY];
    let mut len = 0;
    let mut f = 0u32;
    while f <= LAST_MARKER {
        let mut marked = crate::lightning::marked(f) || airborne && crate::turn::air_turn_frame(f);
        let mut i = 0;
        while i < SWINGS.len() {
            marked |= f == SWINGS[i].frame || f == SWINGS[i].frame + 2 * SWINGS[i].attack.1;
            i += 1;
        }
        if marked {
            a[len] = f;
            len += 1
        }
        f += 1;
    }
    (a, len)
}
const TRACK: Markers = samples(false);
const AIR_TRACK: Markers = samples(true);

const fn transition(next: u16, cut: u32, track: &Markers) -> (u16, u32, usize) {
    let mut prefix = 0;
    while prefix < track.1 && track.0[prefix] < cut {
        prefix += 1;
    }
    // tick_motion_sequence_with uses one phase slot per marker and per segment.
    // A new common timestamp may occur in both halves of a chain.
    assert!(prefix + TRACK.1 + 2 + 2 * AUDIO_HEADROOM <= 254);
    (next, cut, prefix)
}

pub(super) fn tick(
    ctx: &mut MonsterContext<'_>,
    clip: u16,
    start: u32,
    incoming: u8,
    outgoing: u8,
    opening: bool,
) {
    let track = if matches!(clip, 173 | 195) {
        &AIR_TRACK
    } else {
        &TRACK
    };
    let marks = &track.0[..track.1];
    let action = ctx.current_action();
    let handoff = ctx
        .next_emc_action()
        .and_then(port::motion)
        .and_then(|_| port::handoff(action));
    let single_marks = handoff.map_or(marks, |end| &marks[..marks.partition_point(|s| *s <= end)]);
    let handoff_due =
        !ctx.entering_action() && handoff.is_some_and(|f| ctx.motion_sample() >= f as f32);
    let single = [MotionSegment {
        clip,
        markers: if clip == 182 { &[] } else { single_marks },
        transition: 0,
    }];
    let (second, cut, prefix) = if opening {
        const { transition(177, 124, &AIR_TRACK) }
    } else {
        const { transition(164, 110, &TRACK) }
    };
    let chain = [
        MotionSegment {
            clip,
            markers: &marks[..prefix],
            transition: cut,
        },
        MotionSegment {
            clip: second,
            markers: &TRACK.0[..TRACK.1],
            transition: 0,
        },
    ];
    let chained = opening || clip == 156;
    if !ctx.entering_action() {
        crate::sound::sample(ctx, ctx.motion_sample());
    }
    ctx.tick_motion_sequence_with(
        start,
        if chained { &chain } else { &single },
        |ctx, segment| {
            let first = if segment == clip { start } else { 0 };
            let end = if chained && segment == clip {
                Some(cut)
            } else {
                handoff
            };
            crate::sound::begin(ctx, segment, first, end);
            crate::lightning::log_motion(ctx, segment);
            // 81B3A198 requests row 164 with no override; the row has zero entry/exit blend.
            let (enter, leave) = if opening && segment == 177 {
                crate::lightning::with_tracking(ctx, |s| s.opening = crate::turn::Opening::Burst);
                (0, 4)
            } else if segment == clip {
                (incoming, outgoing)
            } else {
                (0, 0)
            };
            crate::lightning::blend_frames(ctx, enter, leave)
        },
        |ctx, clip, sample, now| {
            crate::lightning::marker(ctx, clip, sample, now - sample as f32);
            for swing in SWINGS.iter().filter(|s| s.clip == clip) {
                let open = swing.frame;
                let close = open + 2 * swing.attack.1;
                if sample == open && now < (close as f32) {
                    if let Some(channel) = swing.channel {
                        ctx.open_attack_channel(channel, swing.attack.0, swing.flags);
                    } else {
                        ctx.spawn_attached_attack(swing.attack.0, now - open as f32);
                    }
                }
                if sample == close
                    && let Some(channel) = swing.channel
                {
                    ctx.close_attack_channel(channel);
                }
            }
        },
        |ctx| {
            if opening {
                crate::lightning::with_tracking(ctx, |s| s.opening = crate::turn::Opening::Done);
            }
            if handoff.is_none() {
                crate::resume(ctx);
            }
        },
    );
    if handoff_due && ctx.locally_owned() && ctx.current_action() == action {
        crate::resume(ctx);
    }
}
