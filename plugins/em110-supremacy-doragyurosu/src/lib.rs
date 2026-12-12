#![no_std]
extern crate alloc;

use alloc::{collections::BTreeMap, vec::Vec};
use mhfz_sdk::monster::{self, MonsterPort};
use mhfz_sdk::sound::{MonsterAudio, play_monster_event};
use mhgu_sdk::{
    combat::collision::{hurt::MonsterSpawn, scene_frames},
    geometry::{Angle, Bearing},
    monster::{
        ActionId, BehaviorEvent, MonsterSelector, TransitionMode,
        behavior::BehaviorHooks,
        context::{MonsterContext, MotionSegment},
        hit,
        species::{SpeciesDefinition, SpeciesIcon, SpeciesName},
    },
    sync::Shared,
    weapon::style::{
        particle::Anchor,
        sound::{Bank, random_u32},
    },
};

mod actions;
mod appearance;
mod aura;
mod ball;
mod combat;
mod flight;
#[path = "../target/assets/bindings.rs"]
mod port;
mod tail;
mod target;

const IDLE: ActionId = ActionId::new(3, 128);
const COLLAPSE: ActionId = ActionId::new(3, 240);
const WAKE_WAIT: ActionId = ActionId::new(3, 241);
const WAKE: ActionId = ActionId::new(3, 242);
const TURN: ActionId = ActionId::new(3, 129);
const PAUSE: ActionId = ActionId::new(3, 130);
const STORM: ActionId = ActionId::new(3, 131 + 63);
const FLIGHT: ActionId = ActionId::new(3, 131 + 65);
const AIR_LAND: ActionId = ActionId::new(3, 243);

static SPECIES: SpeciesDefinition = SpeciesDefinition {
    alerts_hunters: Some(true),
    on_create: Some(created),
    ..SpeciesDefinition::custom(
        port::SPECIES,
        port::RESOURCES,
        SpeciesName::Localized([
            None,
            Some(c"Supremacy Doragyurosu"),
            None,
            None,
            None,
            None,
            None,
            Some(c"霸種冥雷龍"),
            Some(c"霸种冥雷龙"),
        ]),
        SpeciesIcon::Texture {
            code: 10095,
            path: c"GUI\\frontier\\species\\em110_09",
        },
    )
};
static SELECTOR: MonsterSelector = MonsterSelector::for_species(port::SPECIES);
static HOOKS: BehaviorHooks = BehaviorHooks {
    on_spawn: Some(spawned),
    on_action_tick: Some(tick),
    on_event: Some(event),
    ..BehaviorHooks::EMPTY
};
// 8169FD78 rejects capture for the source quest's variant 9.
static AILMENTS: mhgu_sdk::monster::ailments::AilmentRules =
    mhgu_sdk::monster::ailments::AilmentRules {
        allow_capture: false,
        ..monster::EMD_AILMENTS
    };
static PORT: MonsterPort = MonsterPort {
    ailments: Some(&AILMENTS),
    hooks: Some((&SELECTOR, &HOOKS)),
    directions: Some(&port::ATTACK_DIRECTIONS),
    ..MonsterPort::new(&SPECIES)
};
static BASE: Bank = Bank::new(port::SOUND_BASE);
static PLUS: Bank = Bank::new(port::SOUND_PLUS);

#[derive(Default)]
struct State {
    spawn: Option<MonsterSpawn>,
    awake: bool,
    charge: u8,
    charge_frames: f32,
    wake_frames: Option<f32>,
    flash_frames: [f32; 4],
    awake_clock: f32,
    aura_clock: f32,
    body_clock: f32,
    aura_count: u32,
    rage_zones: bool,
    death_started: bool,
    part_hits: [u8; 8],
    part_four_hit_yaw: u16,
    reaction: &'static [MotionSegment<'static>],
    reaction_hold: f32,
    audio: MonsterAudio,
    requests: &'static [(u8, u8)],
    targeting: target::Tracking,
    turn_target: Option<Angle>,
    turn_clip: u16,
    turn_elapsed: f32,
    ground_bolts: Vec<combat::GroundBolt>,
    balls: Vec<ball::Ball>,
    storm_column: Option<u32>,
    storm_head: Option<(u32, f32)>,
    flight: flight::Flight,
    air_death: bool,
    air_flinch: bool,
}

impl State {
    fn awaken(&mut self) {
        if !self.awake {
            self.awake = true;
            self.charge = 120;
            self.charge_frames = 0.;
        }
    }
}

static STATES: Shared<BTreeMap<u32, State>> = Shared::new(BTreeMap::new());

// Game-thread callbacks use the state briefly, then release it before calling GU.
fn with_state<R>(ctx: &MonsterContext<'_>, f: impl FnOnce(&mut State) -> R) -> R {
    STATES.with(|states| {
        let spawn = Some(ctx.spawn());
        let state = states.entry(ctx.actor_address()).or_default();
        if state.spawn != spawn {
            *state = State {
                spawn,
                ..State::default()
            };
        }
        f(state)
    })
}

fn action_for(group: u8, slot: u8) -> ActionId {
    match (group, slot) {
        (0, 5) => PAUSE,
        (1, 2) => TURN,
        port::AIR_REQUEST => AIR_LAND,
        (3, _) => ActionId::new(3, 131 + slot),
        _ => IDLE,
    }
}

fn advance(ctx: &mut MonsterContext<'_>) {
    let next = with_state(ctx, |state| {
        let (&(group, slot), rest) = state.requests.split_first()?;
        state.requests = rest;
        Some(action_for(group, slot))
    });
    match next {
        Some(next) if next != ctx.current_action() => {
            ctx.request_action(next, TransitionMode::Force);
        }
        Some(_) => ctx.resume_emc(),
        None => ctx.schedule_emc(),
    }
}

fn choose(ctx: &mut MonsterContext<'_>) {
    let (hp, max) = ctx.health();
    if with_state(ctx, |s| !s.awake)
        && hp > 0
        && max > 0
        && u64::from(hp) * 100 / u64::from(max) <= 40
    {
        ctx.request_action(COLLAPSE, TransitionMode::Force);
        return;
    }
    let Some(bearing) = target::choose(ctx) else {
        return;
    };
    let distance = bearing.distance;
    let phase = if with_state(ctx, |s| s.awake) {
        2
    } else {
        usize::from(ctx.is_enraged())
    };
    let band = port::DISTANCE_LIMITS.partition_point(|&limit| distance > limit);
    let roll = unsafe { random_u32() } as usize & 31;
    let slot = port::SELECTOR[phase][band][roll];
    let requests = port::requests(
        slot,
        Angle::from_units(ctx.yaw())
            .delta_to(bearing.yaw)
            .unsigned_abs(),
    );
    with_state(ctx, |state| state.requests = requests);
    advance(ctx);
}

fn effect(ctx: &MonsterContext<'_>, route: usize) {
    if ctx.in_active_area() {
        unsafe { port::EFFECTS.emit(route, Anchor::World(ctx.position(), ctx.yaw())) };
    }
}

fn motion_speed(ctx: &MonsterContext<'_>, action: ActionId, clip: u16) -> f32 {
    // 81D4DC3A. All species-95 EMD base speeds are 1.0 and the quest-rank row is 1.2.
    let reacting = action.group == 10 || [COLLAPSE, WAKE_WAIT, WAKE].contains(&action);
    if reacting || matches!(clip, 143 | 166..=168) || ctx.health().0 == 0 {
        1.
    } else {
        1.2 + if ctx.is_enraged() { 0.2 } else { 0. }
            + if with_state(ctx, |s| s.awake) {
                0.1
            } else {
                0.
            }
    }
}

fn begin_clip(ctx: &MonsterContext<'_>, clip: u16, blend: f32) -> f32 {
    let previous = with_state(ctx, |s| {
        let previous = s.audio.clip;
        s.audio.begin(clip, port::motion_sounds(clip), 0, None);
        previous
    });
    play_clip_audio(ctx, 0.);
    if previous != clip && carries_attack_heading(previous) {
        // The new clip starts with a neutral root. Blending the previous root
        // rotation would briefly apply the turn again after the yaw handoff.
        0.
    } else {
        blend
    }
}

fn carries_attack_heading(clip: u16) -> bool {
    matches!(clip, 121 | 124 | 145)
}

fn play_clip_audio(ctx: &MonsterContext<'_>, sample: f32) {
    let (clip, first, awake, due) = with_state(ctx, |s| {
        let clip = s.audio.clip;
        let first = s.audio.next_index();
        (
            clip,
            first,
            s.awake,
            s.audio.sample(port::motion_sounds(clip), sample),
        )
    });
    for (offset, &(frame, extra, request, joint)) in due.iter().enumerate() {
        // 81D961DC replaces the plus-program request when +0xCC7 is set and row +12 is positive.
        let parameter = port::motion_sound_parameter(clip, first + offset);
        let cue = if awake && extra && parameter > 0 {
            let Ok(cue) = u8::try_from(parameter) else {
                continue;
            };
            cue
        } else {
            request
        };
        play_monster_event(ctx, (frame, extra, cue, joint), &BASE, &PLUS);
    }
}

fn wake_wait(ctx: &mut MonsterContext<'_>) {
    let (first, previous, remaining) = with_state(ctx, |state| {
        let first = state.wake_frames.is_none();
        if first {
            state.awaken();
        }
        let previous = state.wake_frames.unwrap_or(120.);
        let remaining = (previous - scene_frames()).max(0.);
        state.wake_frames = Some(remaining);
        (first, previous, remaining)
    });
    if first {
        BASE.play_monster_at(ctx, 66, ctx.position());
        effect(ctx, port::FX_142_26);
    }
    for (stamp, cue) in [(90., 64), (60., 65), (30., 63), (0., 59), (0., 53)] {
        if previous > stamp && remaining <= stamp {
            BASE.play_monster_at(ctx, cue, ctx.position());
        }
    }
    if remaining == 0. {
        ctx.request_action(WAKE, TransitionMode::Force);
    }
}

fn turn(ctx: &mut MonsterContext<'_>, elapsed_samples: f32) {
    let heading = Angle::from_units(ctx.yaw());
    let entering = ctx.entering_action();
    let locked_yaw = entering
        .then(|| target::current(ctx).map(|bearing| bearing.yaw))
        .flatten();
    let clip_for = |delta: i16| match delta {
        ..=-3642 => 5,
        3642.. => 6,
        _ => 4,
    };
    // 816A35A6 snapshots the target once. 816A36CA can start another turn
    // clip at the boundary, including clip 4 for the last few degrees.
    let (clip, target, step, segment_complete) = with_state(ctx, |s| {
        if entering {
            s.turn_target = locked_yaw;
            s.turn_clip = s
                .turn_target
                .map_or(4, |target| clip_for(heading.delta_to(target)));
            s.turn_elapsed = 0.;
        }
        // The converted clips end at samples 58 / 68 (59 / 69 LMT frames).
        let end = if s.turn_clip == 4 { 58. } else { 68. };
        // Advance yaw using elapsed time. GU can expose the previous clip's
        // final sample or report completion before this turn has finished.
        let previous = s.turn_elapsed;
        if !entering {
            s.turn_elapsed = (previous + elapsed_samples).min(end);
        }
        let units = |sample: f32| (sample / end * 16384.) as u16;
        let step = units(s.turn_elapsed) - units(previous);
        (s.turn_clip, s.turn_target, step, s.turn_elapsed >= end)
    });
    let facing = target.map_or(heading, |target| heading.step_toward(target, step));
    if ctx.locally_owned() && facing != heading {
        ctx.set_yaw(facing);
    }
    if !entering && !segment_complete && target.is_some_and(|target| facing != target) {
        return;
    }
    let sequence = [MotionSegment {
        clip,
        markers: &[],
        transition: MotionSegment::ON_END,
    }];
    ctx.tick_motion_sequence_with(
        0,
        &sequence,
        |ctx, clip| begin_clip(ctx, clip, 4.),
        combat::tick,
        |ctx| {
            if let Some(target) = target
                && target != facing
            {
                let next = clip_for(facing.delta_to(target));
                with_state(ctx, |s| {
                    s.turn_elapsed = 0.;
                    s.turn_clip = next;
                });
                let blend = begin_clip(ctx, next, 4.);
                ctx.play_clip_blended(next, 0, blend);
            } else {
                advance(ctx);
            }
        },
    );
}

unsafe extern "C" fn tick(ctx: &mut MonsterContext<'_>, action: ActionId) {
    let previous = with_state(ctx, |s| s.audio.clip);
    // The legacy 8168D562 handoff reads the world pose of joint 1.
    let attack_heading = if ctx.locally_owned() && carries_attack_heading(previous) {
        ctx.joint_transform(1).and_then(|m| {
            let (x, z) = (m[8], m[10]);
            (x.is_finite() && z.is_finite() && (x * x + z * z) > f32::EPSILON)
                .then(|| Bearing::between_xz((0., 0.), (x, z)).yaw)
        })
    } else {
        None
    };
    tick_action(ctx, action);
    let clip = with_state(ctx, |s| s.audio.clip);
    if clip != previous
        && let Some(heading) = attack_heading
    {
        ctx.set_yaw(heading);
    }
    appearance::update(ctx, action);
    ctx.set_motion_speed(motion_speed(ctx, action, clip));
}

fn tick_action(ctx: &mut MonsterContext<'_>, action: ActionId) {
    let frames = scene_frames();
    if ctx.locally_owned() && ctx.health().0 > 0 {
        target::update(ctx, frames);
    }
    let clip = with_state(ctx, |s| s.audio.clip);
    tail::update(ctx);
    let (mut bolts, mut balls) = with_state(ctx, |s| {
        (
            core::mem::take(&mut s.ground_bolts),
            core::mem::take(&mut s.balls),
        )
    });
    if ctx.health().0 != 0 && ctx.in_active_area() {
        bolts.retain_mut(|bolt| bolt.update(ctx, frames));
        balls.retain_mut(|ball| ball.update(ctx, frames));
    } else {
        bolts.clear(); // The world service retires contacts on ownership loss, exit and death.
        balls.clear();
    }
    with_state(ctx, |s| {
        s.ground_bolts = bolts;
        s.balls = balls;
    });
    if let Some((head, end)) = with_state(ctx, |s| s.storm_head) {
        if action == STORM && !ctx.entering_action() && ctx.motion_sample() < end {
            if let Some(position) = ctx.joint_position(port::JOINT_51 as u16) {
                ctx.sustain_world_attack(head, position);
            }
        } else {
            with_state(ctx, |s| s.storm_head = None);
            ctx.cancel_world_attack(head);
        }
    }
    if action.group == 11 {
        let first = with_state(ctx, |s| {
            let first = !s.death_started;
            s.death_started = true;
            if first {
                s.air_death = s.flight.airborne;
            }
            first
        });
        if first {
            ctx.restart_motion_sequence();
        }
        if with_state(ctx, |s| s.air_death) {
            play_clip_audio(ctx, ctx.motion_sample());
            flight::death(ctx, frames);
            return;
        }
        play_clip_audio(ctx, ctx.motion_sample());
        ctx.tick_motion_sequence_with(
            0,
            actions::DEATH,
            |ctx, clip| begin_clip(ctx, clip, 0.),
            combat::tick,
            |ctx| ctx.finish_slain_motion(),
        );
        return;
    }
    if !ctx.entering_action() && action != WAKE_WAIT {
        play_clip_audio(ctx, ctx.motion_sample());
    }
    let enraged = ctx.is_enraged();
    aura::tick(ctx, frames, enraged);
    if action == ActionId::new(3, 131 + 40) || action == ActionId::new(3, 131 + 26) {
        combat::attack_arc(ctx, clip, frames);
    }
    let (changed, phase) = with_state(ctx, |s| {
        let changed = s.rage_zones != enraged;
        s.rage_zones = enraged;
        for timer in &mut s.flash_frames {
            *timer = (*timer - frames).max(0.);
        }
        let mut phase = None;
        if s.awake {
            s.charge_frames += frames;
            let recharge = (s.charge_frames / 30.) as u8;
            s.charge_frames %= 30.;
            s.charge = s.charge.saturating_add(recharge).min(120);
            let previous = s.awake_clock;
            s.awake_clock = (previous + frames) % 33300.;
            if enraged {
                // 81D5C864: threshold at 30 Hz, then reset the counter.
                let band = f32::from(s.charge.saturating_sub(1) / 40);
                let interval =
                    (((1. + band - f32::from(s.charge) / 40.) * 24.) as u32).max(1) as f32 * 2.;
                s.aura_clock += frames;
                let aura = (s.aura_clock >= interval).then(|| {
                    s.aura_clock = 0.;
                    let count = s.aura_count;
                    if s.charge <= 80 {
                        s.aura_count += 1;
                    }
                    count
                });
                phase = Some((previous, frames, s.charge, aura));
            }
        }
        (changed, phase)
    });
    if changed {
        ctx.select_alternate_zones(7, enraged);
    }
    if let Some((before, frames, charge, aura)) = phase {
        // Vita 81D4E4DE keeps at least 1000 native ticks while the awake flag is set.
        ctx.extend_enrage(2000.);
        let position = ctx.position();
        let crosses = |period: f32| (before % period) + frames >= period;
        if crosses(150.) {
            PLUS.play_monster_at(ctx, 12, position);
        }
        if crosses(90.) {
            let cues: &[u8] = match charge {
                101.. => &[9, 10],
                81..=100 => &[9],
                61..=80 => &[8],
                21..=40 => &[7],
                _ => &[],
            };
            for &cue in cues {
                PLUS.play_monster_at(ctx, cue, position);
            }
        }
        if crosses(74.) {
            let cue = match charge {
                111.. => Some(16),
                71..=80 => Some(15),
                31..=40 => Some(14),
                _ => None,
            };
            if let Some(cue) = cue {
                PLUS.play_monster_at(ctx, cue, position);
            }
        }
        if let Some(count) = aura
            && ctx.in_active_area()
            && let Some(joint) = ctx.joint_position(port::JOINT_2 as u16)
        {
            let anchor = Anchor::World(joint, ctx.yaw());
            let route = match charge {
                81.. => port::FX_164_16,
                41..=80 => port::FX_164_17,
                _ => port::FX_164_18,
            };
            unsafe {
                port::EFFECTS.emit(route, anchor);
                if (41..=80).contains(&charge) && count % 3 == 0 || charge <= 40 && count % 5 == 0 {
                    port::EFFECTS.emit(port::FX_164_16, anchor);
                }
            }
        }
    }
    if action == ActionId::new(10, 7) {
        // 81D4E4DE case 12: ordinary ground flinch, or one of the two
        // topple chains for the third stagger on part four (EMD 60 +32).
        const TOPPLE_INTERVAL: i16 = port::EMD[60].shorts[0];
        const _: () = assert!(TOPPLE_INTERVAL > 0 && TOPPLE_INTERVAL <= u8::MAX as i16);
        let yaw = ctx.yaw();
        let track = with_state(ctx, |s| {
            if ctx.entering_action() {
                s.requests = &[];
                s.air_flinch = s.flight.airborne;
                s.reaction_hold = 2. * f32::from(port::EMD[70].shorts[0]);
                let part = ctx.break_reaction_part();
                s.reaction = if part == 4
                    && s.part_hits[4] != 0
                    && s.part_hits[4] % TOPPLE_INTERVAL as u8 == 0
                {
                    // 8168D35A compares the incoming direction to the actor's heading.
                    let delta = s.part_four_hit_yaw.wrapping_sub(yaw).wrapping_add(0x4000);
                    if !(0x1000..0xe000).contains(&delta) {
                        actions::RIGHT_DOWN
                    } else {
                        actions::LEFT_DOWN
                    }
                } else {
                    actions::FLINCH
                };
            }
            s.reaction
        });
        if with_state(ctx, |s| s.air_flinch) {
            flight::flinch(ctx, frames);
            return;
        }
        let mut held;
        let segments = if let [first, middle, last] = track {
            held = [first.clip, middle.clip, last.clip].map(actions::clip);
            let wait = with_state(ctx, |s| {
                if matches!(clip, 70 | 75) && ctx.motion_ended() {
                    s.reaction_hold = (s.reaction_hold - frames).max(0.);
                }
                s.reaction_hold > 0.
            });
            if wait {
                held[1].transition = u32::MAX - 1;
            }
            &held[..]
        } else {
            track
        };
        ctx.tick_motion_sequence_with(
            0,
            segments,
            |ctx, clip| begin_clip(ctx, clip, 4.),
            combat::tick,
            advance,
        );
        return;
    }
    if action == WAKE_WAIT {
        wake_wait(ctx);
        return;
    }
    if action == WAKE {
        // A peer can receive the rise without having simulated the preceding wait.
        with_state(ctx, State::awaken);
        ctx.tick_motion_sequence_with(
            0,
            actions::REAR_UP,
            |ctx, clip| begin_clip(ctx, clip, 6.),
            |ctx, clip, stamp, frame| {
                combat::tick(ctx, clip, stamp, frame);
                if let Some(cue) = match stamp {
                    40 => Some(40),
                    56 => Some(58),
                    112 => Some(39),
                    194 => Some(37),
                    _ => None,
                } {
                    BASE.play_monster_at(ctx, cue, ctx.position());
                }
            },
            advance,
        );
        return;
    }
    if action == IDLE && ctx.locally_owned() {
        if with_state(ctx, |s| s.flight.airborne) {
            with_state(ctx, |s| s.requests = &[port::AIR_REQUEST]);
            advance(ctx);
            return;
        }
        choose(ctx);
        if ctx.current_action() != action {
            return;
        }
    }
    if action == TURN {
        turn(ctx, frames * motion_speed(ctx, action, clip));
        return;
    }
    if action == FLIGHT {
        flight::tick(ctx, frames);
        return;
    }
    if action == AIR_LAND {
        flight::land(ctx, frames);
        return;
    }
    if action == ActionId::new(3, 131 + 37)
        && !ctx.entering_action()
        && clip == 140
        && ctx.motion_sample() < 20.
        && ctx.locally_owned()
        && let Some(target) = target::current(ctx)
    {
        // 81D55AD0 tracks its hunter by at most 0x400 units per native tick.
        ctx.set_yaw(Angle::from_units(ctx.yaw()).step_toward(target.yaw, (512. * frames) as u16));
    }
    let segments = if action == COLLAPSE {
        actions::DEATH
    } else if action == IDLE {
        actions::WAIT
    } else if action == PAUSE {
        actions::sequence(0, 5)
    } else if action.group == 3 && (131..211).contains(&action.slot) {
        actions::sequence(3, action.slot - 131)
    } else {
        return;
    };
    ctx.tick_motion_sequence_with(
        0,
        segments,
        |ctx, clip| begin_clip(ctx, clip, 4.),
        combat::tick,
        |ctx| {
            if action == COLLAPSE {
                ctx.request_action(WAKE_WAIT, TransitionMode::Force);
            } else {
                advance(ctx);
            }
        },
    );
}

unsafe extern "C" fn spawned(ctx: &mut MonsterContext<'_>) {
    STATES.with(|states| {
        states.remove(&ctx.actor_address());
    });
}

unsafe extern "C" fn event(ctx: &mut MonsterContext<'_>, event: BehaviorEvent) {
    if let BehaviorEvent::PartThresholdCrossed { part } = event
        && let Some(index) = (part < 8).then_some(usize::from(part))
    {
        with_state(ctx, |s| {
            s.part_hits[index] = (s.part_hits[index] + 1).min(99);
            if part == 4 {
                s.part_four_hit_yaw = ctx.damage_reaction_yaw().units();
            }
        });
    }
}

extern "C" fn damaged(ctx: &MonsterContext<'_>, _part: u8, _amount: i32) {
    with_state(ctx, |s| {
        if s.awake {
            s.charge = s.charge.saturating_sub(2);
        }
    });
}

extern "C" fn credit_damage(ctx: &MonsterContext<'_>, slot: u8) {
    let flash = with_state(ctx, |s| {
        if slot < 4 {
            s.targeting.credit_hit(slot);
        }
        if !s.awake {
            return false;
        }
        if let Some(timer) = s.flash_frames.get_mut(usize::from(slot)) {
            if *timer > 0. {
                return false;
            }
            *timer = 60.;
        }
        true
    });
    if flash {
        effect(ctx, port::FX_164_23);
    }
}

extern "C" fn attack_rate_bonus(ctx: &MonsterContext<'_>) -> f32 {
    with_state(ctx, |s| 2. * f32::from(s.charge) / 120.)
}

extern "C" fn created(ctx: &mut MonsterContext<'_>) {
    appearance::apply(ctx, 1, 0);
    unsafe { port::EFFECTS.preload() };
}

extern "C" fn bind() {
    if let Err(error) = monster::register(&PORT) {
        forge::log::prelude::error!("em110-supremacy-doragyurosu: {error:?}");
    } else if !hit::register_damage_queued(port::SPECIES, damaged)
        || !hit::register_damage_credit(port::SPECIES, credit_damage)
        || !hit::register_attack_rate_bonus(port::SPECIES, attack_rate_bonus)
    {
        forge::log::prelude::error!("霸种冥雷龙的受击压制需要新版 MHGU SDK Runtime");
    }
}

#[allow(clippy::not_unsafe_ptr_arg_deref)]
#[forge::entry]
fn start() {
    monster::when_ready(bind);
}
