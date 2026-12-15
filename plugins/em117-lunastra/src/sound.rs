//! Original em064 calls and mhfdat motion rows share the SDK's monster mixer.
use crate::{Ctx, port, with_state};
use mhfz_sdk::sound::{MonsterSoundEvent, play_monster_event};
use mhgu_sdk::{scene::random_u32, sound::Bank};

static BASE: Bank = Bank::new(port::SOUND_BASE);
include!("sound_events.rs");

pub fn preload() {
    // Spawn runs on the GU game thread after the monster ARC has loaded.
    unsafe { BASE.preload() }
}

pub fn begin(ctx: &Ctx, clip: u16, first: u32) {
    with_state(ctx, |s| s.audio.begin(clip, events(clip), first, None));
    sample(ctx, clip, first as f32);
}

pub fn sample(ctx: &Ctx, clip: u16, frame: f32) {
    let (from, due) = with_state(ctx, |s| {
        (s.audio.next_index(), s.audio.sample(events(clip), frame))
    });
    if due.is_empty() || !ctx.in_active_area() { return }
    for (i, mut event) in due.iter().copied().enumerate() {
        if let Some((first, other, limit)) = choice(clip, from + i) {
            let n = (unsafe { random_u32() } & 7) as u8;
            if n >= limit { continue }
            if n >= first { event.2 = other; }
        }
        play_monster_event(ctx, event, &BASE, &BASE);
    }
}

// 81E49748 requests cue 36 once as the damaging powder enters phase 1.
pub fn explosion(ctx: &Ctx, position: [f32; 3]) {
    if ctx.in_active_area() { BASE.play_monster_at(ctx, 36, position); }
}
