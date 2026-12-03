//! Explicit positional sound requests from the variant's Vita callbacks.
use crate::port;
use mhgu_sdk::{monster::context::MonsterContext, weapon::style::sound::Bank};

static BASE: Bank = Bank::new(port::SOUND_BASE);
static PLUS: Bank = Bank::new(port::SOUND_PLUS);

// The source motion timeline is independent of the pose/attack marker cursor.
#[derive(Default)]
pub(super) struct Cursor {
    pub(super) clip: u16,
    next: usize,
    end: usize,
}

pub(super) fn begin(ctx: &MonsterContext<'_>, clip: u16, first: u32, end: Option<u32>) {
    let events = port::motion_sounds(clip);
    crate::lightning::with_audio(ctx, |cursor| {
        *cursor = Cursor {
            clip,
            next: events.partition_point(|e| u32::from(e.0) < first),
            end: end.map_or(events.len(), |cut| {
                events.partition_point(|e| u32::from(e.0) < cut)
            }),
        };
    });
    sample(ctx, first as f32);
}

pub(super) fn sample(ctx: &MonsterContext<'_>, frame: f32) {
    let Some(due) = crate::lightning::with_audio(ctx, |clock| {
        let events = port::motion_sounds(clock.clip);
        let from = clock.next.min(clock.end);
        let pending = &events[from..clock.end];
        clock.next = from + pending.partition_point(|e| f32::from(e.0) <= frame);
        &events[from..clock.next]
    }) else {
        return;
    };
    for &(_, extra, cue, joint) in due {
        let position = ctx.joint_position(joint).unwrap_or_else(|| ctx.position());
        (if extra { &PLUS } else { &BASE }).play_monster_at(ctx, cue, position);
    }
}

pub(super) fn plus(ctx: &MonsterContext<'_>, cue: u8, position: [f32; 3]) {
    PLUS.play_monster_at(ctx, cue, position);
}

/// The source chooses these two variants independently of the attack pattern.
pub(super) fn one_of(ctx: &MonsterContext<'_>, cues: [u8; 2], position: [f32; 3]) {
    let index = unsafe { mhgu_sdk::weapon::style::particle::random_u32() } & 1;
    plus(ctx, cues[index as usize], position);
}

pub(super) const fn marked(frame: u32) -> bool {
    matches!(frame, 4 | 58 | 84 | 88 | 94 | 102 | 110 | 180 | 208)
}

pub(super) fn pose(ctx: &MonsterContext<'_>, clip: u16, frame: u32, special: bool) {
    let (cue, joint) = match (clip, frame) {
        (19, 94) => (20, None),
        (113, 4) => (9, None),
        (113, 180) => (11, Some(port::JOINT_26)),
        (130, 58) if special => (3, Some(port::JOINT_16)),
        (165, 58) if special => (3, Some(port::JOINT_9)),
        (155, 84) => (30, Some(port::JOINT_31)),
        (172 | 181, 110) => (33, Some(port::JOINT_32)),
        (174, 208) => (32, None),
        (175, 88) => (30, Some(port::JOINT_26)),
        (179, 102) => (16, Some(port::JOINT_16)),
        (180, 102) => (16, Some(port::JOINT_9)),
        _ => return,
    };
    let mut p = ctx.position();
    if let Some(joint) = joint {
        let Some(point) = ctx.joint_position(joint as u16) else {
            return;
        };
        p = point;
        p[1] = ctx.floor_at(p).unwrap_or(ctx.ground_height());
    }
    plus(ctx, cue, p);
}
