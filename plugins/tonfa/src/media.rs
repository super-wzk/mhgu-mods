use mhfz_sdk::{effects::MotionClock, sound::play_events};
use mhgu_sdk::weapon::style::action::MotionFrame;
use mhgu_sdk::weapon::style::sound::{Bank, ContactSound, contact};

static BANKS: [Bank; 5] = [
    Bank::new(c"sound\\se\\pl\\frontier_tf\\blade"),
    Bank::new(c"sound\\se\\pl\\frontier_tf\\common"),
    Bank::new(c"sound\\se\\pl\\frontier_tf\\weapon"),
    Bank::new(c"sound\\se\\pl\\frontier_tf\\voice_m"),
    Bank::new(c"sound\\se\\pl\\frontier_tf\\voice_f"),
];
const TRACKS: &[u8] = include_bytes!("../target/assets/frontier_tf_sound.flse");
static TRIAL: Bank = Bank::new(cr"sound\se\pl\frontier_tf\trial");

pub(super) unsafe fn preload() {
    unsafe { TRIAL.preload() };
    for shape in &SHAPES {
        unsafe { shape.preload() };
    }
    for bank in &BANKS {
        unsafe { bank.preload() };
    }
}

pub(super) unsafe fn sample(
    clock: &mut MotionClock,
    actor: u32,
    clip: u16,
    sample: MotionFrame,
    form: u8,
) {
    let window = clock.window(clip, sample);
    if window.is_empty() {
        return;
    }
    unsafe {
        play_events(
            TRACKS,
            clip,
            |frame| window.contains(&frame),
            |bank, cue| match bank {
                5 if form != 0 => {}
                6 if form != 2 => {}
                3 => contact(actor, ContactSound::Footstep(cue)),
                4 if cue == 0 => contact(actor, ContactSound::Armour),
                4 if cue == 4 => contact(actor, ContactSound::WaistArmour),
                2 if cue >= 32 => {
                    let equipment = ((actor + 5060) as *const u32).read();
                    let female = equipment != 0 && ((equipment + 1240) as *const u8).read() == 1;
                    BANKS[3 + usize::from(female)].play(actor, cue);
                }
                2 | 5 | 6 => {
                    let bank = if mhgu_sdk::weapon::style::hunter::uses_primary_model(actor, cr"weapon\frontier\tonfa\wi010") {
                        &TRIAL
                    } else {
                        &BANKS[2]
                    };
                    bank.play(actor, cue);
                }
                0..=1 => BANKS[usize::from(bank)].play(actor, cue),
                _ => {}
            },
        )
    };
}

use mhgu_sdk::{
    combat::collision::CachedHitShape,
    weapon::style::action::hitstop::{self, Mode, Response},
    weapon::style::action::melee::{DamageKind, MonsterReaction, Strike, StrikePower},
};

static SHAPES: [CachedHitShape; 11] = [
    CachedHitShape::new(cr"player\hit\frontier_tf\melee_1"),
    CachedHitShape::new(cr"player\hit\frontier_tf\melee_2"),
    CachedHitShape::new(cr"player\hit\frontier_tf\melee_3"),
    CachedHitShape::new(cr"player\hit\frontier_tf\melee_4"),
    CachedHitShape::new(cr"player\hit\frontier_tf\melee_5"),
    CachedHitShape::new(cr"player\hit\frontier_tf\melee_6"),
    CachedHitShape::new(cr"player\hit\frontier_tf\melee_7"),
    CachedHitShape::new(cr"player\hit\frontier_tf\melee_8"),
    CachedHitShape::new(cr"player\hit\frontier_tf\melee_9"),
    CachedHitShape::new(cr"player\hit\frontier_tf\melee_10"),
    CachedHitShape::new(cr"player\hit\frontier_tf\melee_11"),
];

pub unsafe fn strike(
    actor: u32,
    id: u16,
    late: f32,
    tier: u8,
    evade_bonus: bool,
    form: u8,
    sequence: u8,
) {
    let row = crate::program::contact(id);
    let half = |i| u16::from_le_bytes([row[i], row[i + 1]]);
    let selector = half(16);
    if selector == 0 {
        return;
    }
    let (delay, duration) = mhfz_sdk::combat::contact_window(half(0), half(2));
    let duration = duration - (late - delay).max(0.);
    if duration <= 0. {
        return;
    }
    let mut motion = if (79..=90).contains(&id) {
        crate::program::punch_power(sequence)
    } else {
        half(4) + crate::program::martial_king_power(id)
    };
    // 81DE1D32 writes 81ECF80A's truncated result to the motion value
    // before the remaining weapon multipliers and critical calculation.
    if evade_bonus {
        let multiplier = (1000. + f32::from(crate::program::param(1516))) / 1000.;
        motion = (f32::from(motion) * multiplier) as u16;
    }
    // 81DE10D6 applies parameter rows 16 and 42 to the first two contact
    // classes in long form. The third class keeps its source duration.
    let ticks = if form == 2 && matches!(crate::dragon::contact_class(id), 1 | 2) {
        row[29] / 2
    } else {
        row[29]
    };
    if let Some(shape) = unsafe { SHAPES[usize::from(selector - 1)].load() } {
        Strike {
            delay: (delay - late).max(0.),
            duration,
            power: StrikePower {
                motion,
                bonus: crate::program::bonus(u16::from(tier)),
            },
            damage: if row[15] == 2 {
                DamageKind::Slash
            } else {
                DamageKind::Impact
            },
            stun: row[33].saturating_add(if form == 2 {
                crate::program::param(1542) as u8
            } else {
                0
            }),
            hitstop: hitstop::profiled_frames(mhfz_sdk::combat::attacker_hitstop_frames(ticks)),
            deflectable: true,
            reaction: MonsterReaction::Native,
        }
        .submit_group(actor, &shape, form, (u16::from(tier) << 8) | id);
    }
}

pub extern "C" fn contact_stop(base: f32, ratio: f32) -> Response {
    // 816FD81E truncates the w11 row's 2.2x full stop to whole FZ ticks.
    let (mode, frames) = if ratio >= 1. {
        (Mode::AddFull, 2. * ((base * 0.5 * 2.2) as u32) as f32)
    } else if ratio >= 0.45 {
        (Mode::Slow, base)
    } else {
        (Mode::Preserve, 0.)
    };
    Response { mode, frames }
}

// 81F76944 coalesces type-7 requests with the same cue before playback.
static PIERCE: mhgu_sdk::sync::Shared<[Option<[f32; 3]>; 2]> =
    mhgu_sdk::sync::Shared::new([None; 2]);

pub fn pierce_sound(burst: bool, point: [f32; 3]) {
    PIERCE.with(|pending| {
        pending[usize::from(burst)].get_or_insert(point);
    });
}

pub fn flush_pierce(actor: u32) {
    for (i, point) in PIERCE.with(core::mem::take).into_iter().enumerate() {
        if actor != 0
            && let Some(point) = point
        {
            unsafe { BANKS[0].play_at(actor, 15 + i as u8, point) };
        }
    }
}

/// Gameplay requests sent to we11.snd by FZ 818DD2DC.
pub unsafe fn blade(actor: u32, cue: u8) {
    unsafe { BANKS[0].play(actor, cue) };
}

/// FZ 81DE28B4 plays one weapon cue and one camera preset on detonation.
pub unsafe fn finishing_burst(caster: u32, tier: usize, at: Option<[f32; 3]>) {
    unsafe {
        if let Some(point) = at {
            BANKS[0].play_at(caster, 24 + tier as u8, point);
        } else {
            blade(caster, 24 + tier as u8);
        }
        mhfz_sdk::feedback::camera(caster, crate::program::param(1544) & 255);
    }
}
