#![no_std]
extern crate alloc;
use alloc::{collections::BTreeMap, vec::Vec};
use mhfz_sdk::monster::{
    register_port,
    target::{Perception, Targeting, Tracking},
};
use mhgu_sdk::{
    combat::collision::{hurt::MonsterSpawn, scene_frames},
    geometry::Angle,
    monster::{
        self, ActionId, BehaviorEvent, MonsterDefinition, MonsterEntity,
        behavior::BehaviorHooks,
        context::{AttackChannel, MonsterContext},
        species::{SpeciesDefinition, SpeciesIcon, SpeciesName},
    },
    particle::Anchor,
    scene::random_u32,
    sound::Bank,
    stage::{self, MapId, StageManager},
    sync::Shared,
};
mod ai;
mod camera;
#[path = "../target/assets/tables.rs"]
mod data;
mod fog;
mod gear;
mod heat;
mod mirror;
mod music;
mod native;
mod pac;
mod particle;
#[allow(dead_code, unused_imports)]
#[path = "../target/assets/bindings.rs"]
mod port;
mod reaction;
mod shot;
use port::*;

static SPECIES: SpeciesDefinition = SpeciesDefinition {
    alerts_hunters: Some(true),
    on_create: Some(created),
    ..SpeciesDefinition::custom(
        port::SPECIES,
        RESOURCES,
        SpeciesName::Localized([
            Some(c"熾凍龍"),
            Some(c"Disufiroa"),
            None,
            None,
            None,
            None,
            None,
            Some(c"熾凍龍"),
            Some(c"炽冻龙"),
        ]),
        SpeciesIcon::Texture {
            code: 10107,
            path: c"GUI\\frontier\\species\\em107_00",
        },
    )
};
static HOOKS: BehaviorHooks = BehaviorHooks {
    on_spawn: Some(spawned),
    on_action_tick: Some(tick),
    on_action_request: Some(requested),
    on_event: Some(event),
    ..BehaviorHooks::EMPTY
};
static RULES: monster::ailments::AilmentRules = monster::ailments::AilmentRules {
    allow_capture: false,
    ..mhfz_sdk::monster::EMD_AILMENTS
};
static DEFINITION: MonsterDefinition = MonsterDefinition {
    entities: &[MonsterEntity {
        ailments: Some(&RULES),
        hooks: Some(&HOOKS),
        directions: Some(&ATTACK_DIRECTIONS),
        on_hunter_hit: Some(reaction::hunter_hit),
        on_damage_queued: Some(damaged),
        on_damage_credit: Some(credit),
        attack_rate_bonus: Some(bonus),
        ..MonsterEntity::new(&SPECIES)
    }],
    on_destroy: Some(destroyed),
};
static BASE: Bank = Bank::new(SOUND_BASE);
static PLUS: Bank = Bank::new(SOUND_PLUS);
static STATES: Shared<BTreeMap<u16, Instance>> = Shared::new(BTreeMap::new());
#[derive(Default)]
struct Instance {
    spawn: Option<MonsterSpawn>,
    actor: u32,
    parts: [u8; 8],
    rage: u16,
    tracking: Tracking,
    controller: Controller,
    wall_reports: u8,
    last_position: Option<[f32; 3]>,
}
fn state<R>(ctx: &MonsterContext<'_>, f: impl FnOnce(&mut Instance) -> R) -> R {
    STATES.with(|all| {
        let spawn = ctx.spawn();
        let s = all.entry(spawn.set_id).or_default();
        if s.actor != ctx.actor_address() || s.spawn != Some(spawn) {
            if s.controller.film.running() {
                s.controller.film.stop();
            }
            *s = Instance {
                actor: ctx.actor_address(),
                spawn: Some(spawn),
                ..Default::default()
            };
        }
        f(s)
    })
}
// Same status pointer as MonsterContext::from_raw (GU 1.4).
fn status(ctx: &MonsterContext<'_>) -> u32 {
    unsafe { *((ctx.actor_address() + 5160) as *const u32) }
}
struct Target;
impl Targeting for Target {
    const PERCEPTION: Perception = Perception {
        close_range: 300.,
        missing_timer: 0.,
    };
    fn with_tracking<R>(ctx: &MonsterContext<'_>, f: impl FnOnce(&mut Tracking) -> R) -> R {
        state(ctx, |s| f(&mut s.tracking))
    }
}
#[derive(Default)]
struct Controller {
    action: Option<ActionId>,
    clip: u16,
    previous: f32,
    motion_rate: f32,
    native_left: f32,
    outgoing: Option<native::BlendRoot>,
    outgoing_clip: u16,
    source_left: f32,
    packed: u16,
    progressed_motion: Option<u16>,
    wrapped: bool,
    completed: bool,
    cut_next: bool,
    seq: &'static [u16],
    script: ai::Script,
    flight: ai::FlightControl,
    request: u8,
    delay: f32,
    film: camera::Film,
    control_duration: f32,
    falling_reaction: Option<u8>,
    guard_frames: f32,
    saved_floor: Option<f32>,
    fire_ice: bool,
    scene_clock: f32,
    turn: Option<Angle>,
    engaged: bool,
    notice: [f32; 4],
    phase: u8,
    score: music::Score,
    wait: Option<f32>,
    active: bool,
    hits: Vec<u32>,
    particles: pac::Parents,
    mirrors: mirror::Field,
    volley: shot::Volley,
    draw: Option<(u8, u16)>,
}
#[path = "../target/assets/moon.rs"]
mod moon;
#[derive(Default)]
struct SkyTrack {
    mode: u8,
    fx: Option<particle::Effect>,
}
impl SkyTrack {
    fn advance(&mut self, t: f32, rotation: [u16; 3], keys: &[data::SkyKey]) {
        let i = keys.partition_point(|k| k.0 as f32 <= t) - 1;
        let (start, mode, a) = keys[i];
        let Some(&(end, _, b)) = keys.get(i + 1) else {
            self.mode = 3;
            self.fx = None;
            return;
        };
        // 81F092B8 interpolates in the source map, then apply the m72 arena offset.
        let k = (t - start as f32) / (end - start) as f32;
        let mut p: [f32; 3] = core::array::from_fn(|j| a[j] + k * (b[j] - a[j]));
        p[0] -= 12000.;
        p[2] -= 10000.;
        if mode == 1 && self.mode != 1 {
            self.fx = particle::Effect::new(FX_5036_0, Anchor::World(p, rotation[1]));
        }
        self.mode = mode;
        if let Some(fx) = &self.fx {
            fx.move_to(p, rotation)
        }
    }
}
#[derive(Default)]
struct Environment {
    event: u8,
    clock: f32,
    stage_moved: bool,
    sample: Option<moon::Groups>,
    moon_reports: u8,
    prior: u8,
    tracks: [SkyTrack; 5],
    map_track: Option<bool>,
    disc: Option<particle::Effect>,
    disc_event: u8,
}
// The native slain clip ends at 490. The event starts at +340 and
// continues on the map after the monster stops receiving action ticks.
static SKY: Shared<Option<Environment>> = Shared::new(None);

// A stage registration may be resolved from the quest board. Its area byte
// alone cannot distinguish the arena from an area in a village or lobby.
#[derive(Clone, Copy, Eq, PartialEq)]
enum HuntView {
    Here(u8),
    Pending,
    Away,
}

fn hunt_view() -> HuntView {
    use mhgu_sdk::scene::Scene;
    match Scene::current() {
        Some(Scene::Quest(q)) if q.number() == 11023602 && q.map_id() == MapId(72) => {
            HuntView::Here(q.area())
        }
        Some(_) => HuntView::Away,
        None => HuntView::Pending,
    }
}

fn clear_outputs() {
    music::clear();
    fog::publish(0, 0.);
    heat::clear_screen();
}

fn leave_stage() {
    clear_outputs();
    // Detach before retiring tracked effects. Native release can call back.
    drop(SKY.with(Option::take));
}

fn stage_event(event: u8) {
    SKY.with(|slot| slot.get_or_insert_with(Environment::default).start(event));
}
extern "C" fn stage_tick(area: u8) {
    match hunt_view() {
        HuntView::Away => return leave_stage(),
        HuntView::Pending => return clear_outputs(),
        HuntView::Here(current) if current != area => return,
        HuntView::Here(_) => {}
    }
    SKY.with(|slot| {
        if let Some(env) = slot {
            env.stage_moved = true;
            env.update(scene_frames(), area == 1);
        }
    });
}
impl Environment {
    fn start(&mut self, event: u8) {
        self.prior = self.event;
        self.event = event;
        self.clock = if event == 2 { -340. } else { 0. };
    }
    fn update(&mut self, frames: f32, in_arena: bool) {
        let t = self.clock;
        if self.event != 0 {
            self.clock = (t + frames).min(if self.event == 1 { 1620. } else { 800. });
        }
        // 81F0924C reads the active scene channel, including the death delay.
        let switched = if t < 0. {
            self.prior != 0
        } else {
            self.event != 0
        };
        if self.map_track != Some(switched) && music::map_music(switched) {
            self.map_track = Some(switched);
        }
        if !in_arena {
            fog::publish(0, 0.);
            self.sample = None;
            self.disc = None;
            self.tracks = Default::default();
            return;
        }
        let (event, age) = if t < 0. {
            (self.prior, 1620.)
        } else {
            (self.event, t)
        };
        fog::publish(event, age);
        // st360 / 566 / object 14 is a camera-facing mesh skipped by the
        // static map converter. Use the same stage clock as the sky tracks.
        if self.disc_event != event || !self.disc.as_ref().is_some_and(particle::Effect::alive) {
            self.disc = None;
            self.disc_event = event;
            let offset = if event == 0 {
                0
            } else {
                1 + (age as usize / 30).min(40)
            };
            self.disc = particle::Effect::new(
                SKY_DISC + offset,
                Anchor::World([10050.5, 2712.8, -30892.6], 0),
            );
        }
        // A return seeks directly into that sky track's current segment.
        // Do not re-emit a mode-1 effect after its segment has ended.
        if event == 1 {
            for (track, (angles, keys)) in self.tracks.iter_mut().zip(data::SKY) {
                track.advance(age, angles, keys);
            }
        } else if self.tracks.iter().any(|track| track.mode != 0) {
            self.tracks = Default::default();
        }
        let states = moon::STATES[event as usize];
        let pair = states[states.partition_point(|(at, _)| *at as f32 <= age) - 1].1;
        self.sample = Some(pair);
        self.sync_sky(pair);
    }
    // 518C40 enables every part on model bind, even if the area and the
    // sampled color have not changed. Compare the words read by the draw
    // loop, not the last sample. Group 0 and unused parts belong to GU.
    fn sync_sky(&mut self, pair: moon::Groups) {
        const WORDS: usize = moon::COUNT as usize / 32 + 1;
        const _: () = assert!(moon::COUNT < stage::MAX_DRAW_GROUPS);
        let mut wanted = [0u32; WORDS];
        for g in pair {
            if g != 0 {
                wanted[g as usize / 32] |= 1 << (g % 32);
            }
        }
        // Same game-thread sStage/uStage path as SDK active_area_model
        // and 89079C. Never keep a terrain pointer across callbacks.
        if !mhgu_sdk::service::on_game_thread() {
            return;
        }
        let stage_ptr = unsafe { *((forge::mem::text_addr() + 0x18977a0) as *const u32) };
        if stage_ptr == 0 {
            return;
        }
        let model = unsafe { *((stage_ptr + 412) as *const u32) };
        if model == 0 {
            return;
        }
        let parts = (model + 272) as *const u32;
        let mut changed = 0;
        for (i, bits) in wanted.into_iter().enumerate() {
            let mut owned = if i == 0 { !1u32 } else { u32::MAX };
            if i == WORDS - 1 {
                owned &= u32::MAX >> (31 - moon::COUNT % 32);
            }
            let word = unsafe { parts.add(i) };
            let mut diff = (unsafe { word.read_volatile() } ^ bits) & owned;
            if diff == 0 {
                continue;
            }
            while diff != 0 {
                let bit = diff.trailing_zeros();
                let g = i as u16 * 32 + bit as u16;
                if !stage::set_area_draw_group(g, bits & (1 << bit) != 0) {
                    return;
                }
                diff &= diff - 1;
                changed += 1;
            }
            if unsafe { word.read_volatile() } & owned != bits {
                if self.moon_reports & 128 == 0 {
                    self.moon_reports |= 128;
                    forge::log::prelude::error!("m72 moon parts readback failed word={i}");
                }
                return;
            }
        }
        let mark = if pair[1] == moon::STATES[1].last().unwrap().1[1] {
            2
        } else if self.event == 0 {
            1
        } else if self.event == 2 && pair == moon::STATES[2].last().unwrap().1 {
            4
        } else {
            0
        };
        if mark != 0 && self.moon_reports & mark == 0 {
            self.moon_reports |= mark;
            forge::log::prelude::info!(
                "m72 moon checked event={} sky={} lunar_pair={} changed={} stage={}",
                self.event,
                pair[0],
                pair[1],
                changed,
                self.stage_moved
            );
        }
    }
}
fn apply(ctx: &mut MonsterContext<'_>, phase: u8, bits: u16) {
    for &(group, phases, need, hide) in BODY_GROUPS {
        ctx.set_draw_group_visible(
            group,
            phases & phase != 0 && bits & need == need && bits & hide == 0,
        );
    }
}
impl Controller {
    fn guards_reaction(&self) -> bool {
        self.guard_frames > 0. || self.request == 67
    }
    // Only clip 123 opens this native channel. At 270 the source switches
    // geometry, without resetting the duration or issuing a second serial.
    fn end_elements(&mut self, ctx: &mut MonsterContext<'_>) {
        if self.fire_ice {
            ctx.close_attack_channel(AttackChannel::Primary);
            self.fire_ice = false;
        }
    }
    fn elements(&mut self, ctx: &mut MonsterContext<'_>, to: f32) {
        if !self.fire_ice {
            return;
        }
        // Native 7DC2C -> 168BE8. Same embedded primary contact and
        // damage word as MonsterContext::open_attack_channel_with.
        unsafe {
            let hit = status(ctx) + 2456;
            let group = (hit + 136) as *mut u32;
            if *((hit + 5) as *const u8) == 0
                || !matches!(group.read(), data::CONTACT_36 | data::CONTACT_27)
            {
                self.fire_ice = false;
                return;
            }
            let flags = (hit + 64) as *mut u32;
            let mask = if (self.scene_clock * 0.5) as u32 & 1 == 0 {
                4
            } else {
                128
            };
            flags.write((flags.read() & !0x84) | mask);
            if to > 270. {
                group.write(data::CONTACT_27)
            }
        }
    }
    fn clear(&mut self, ctx: &mut MonsterContext<'_>) {
        self.film.stop();
        self.end_elements(ctx);
        for id in self.hits.drain(..) {
            ctx.cancel_world_attack(id)
        }
        self.mirrors.clear(ctx);
        self.volley.clear(ctx);
    }
    fn begin(&mut self, ctx: &mut MonsterContext<'_>, clip: u16, start: u32) {
        self.end_elements(ctx);
        for id in self.hits.drain(..) {
            ctx.cancel_world_attack(id)
        }
        if clip == 147 {
            self.mirrors.reset()
        }
        let (_, raw, _, looping) = data::MOT[clip as usize];
        let direct = core::mem::take(&mut self.cut_next)
            || self.clip == 0
            || (clip == self.clip && looping && self.completed)
            || (self.request == 5 && clip == 41);
        self.submit(ctx, clip, start, if direct { 0 } else { raw });
    }
    fn submit(&mut self, ctx: &mut MonsterContext<'_>, clip: u16, start: u32, raw: u8) {
        let prior_sample = self.previous;
        let prior_blend = self.native_left;
        let prior_wait = self.source_left;
        self.outgoing = (raw > 0
            && self.clip != 0
            && self.packed != u16::MAX
            && ctx.character().packed_motion() == self.packed)
            .then(|| native::BlendRoot::capture(ctx));
        self.outgoing_clip = self.clip;
        // GU 53A1DC adds two before speed scaling. 7C5814 supplies the curve.
        ctx.play_clip_blended(clip, start, raw as f32);
        self.clip = clip;
        self.packed = ctx.character().packed_motion();
        self.previous = start as f32;
        self.native_left = ctx.character().motion_frame().blend.max(0.);
        self.source_left = if raw == 0 || self.native_left == 0. {
            0.
        } else {
            2. * (raw / 2 + 1) as f32
        };
        if matches!(self.request, 66..=68) && (clip != self.outgoing_clip || raw != 0) {
            let (hp, max) = ctx.health();
            forge::log::prelude::info!(
                "em107 stage request={} clip={} after={} frame={} time={} hp={}/{} prior_blend={} prior_wait={}",
                self.request,
                clip,
                self.outgoing_clip,
                prior_sample as i32,
                self.delay as i32,
                hp,
                max,
                prior_blend,
                prior_wait
            );
        }
        self.wrapped = false;
        self.completed = false;
    }
    fn run(&mut self, ctx: &mut MonsterContext<'_>, seq: &'static [u16]) {
        self.seq = &seq[1..];
        self.begin(ctx, seq[0], 0);
    }
    // 81E8CA84 passes +172 or the ground projection of bone 35 or 51. These
    // HTS groups use 0xffff as a world origin, never a model joint.
    fn contact(&mut self, ctx: &mut MonsterContext<'_>, row: u16, elapsed: f32) -> Option<u32> {
        if row == ATTACK_DISU_78_36.0 {
            ctx.open_attack_channel_scene_clock(AttackChannel::Primary, row, 0, elapsed);
            self.fire_ice = true;
            return None;
        }
        let (position, scale) = if row == ATTACK_DISU_78_45.0 || row == ATTACK_DISU_78_46.0 {
            let bone = if row == ATTACK_DISU_78_45.0 {
                JOINT_35
            } else {
                JOINT_51
            };
            let mut p = ctx.character().joint_position(bone as u16)?;
            p[1] = ctx.character().floor_at(p)?;
            (p, 3.)
        } else if [
            ATTACK_DISU_78_33.0,
            ATTACK_DISU_78_48.0,
            ATTACK_DISU_78_53.0,
            ATTACK_DISU_78_54.0,
        ]
        .contains(&row)
        {
            (ctx.simulation_position(), 1.)
        } else {
            return ctx.spawn_attached_attack_with_handle(row, elapsed);
        };
        ctx.spawn_world_attack(&monster::world::WorldAttack {
            row,
            position,
            scale,
            yaw: ctx.yaw(),
            delay: 0.,
            elapsed,
            damage_flags: 0,
        })
    }
    fn revive_due(&self, ctx: &MonsterContext<'_>) -> bool {
        let (hp, max) = ctx.health();
        ctx.locally_owned()
            && self.phase == 1
            && ctx.in_active_area()
            && hp > 0
            && hp <= max / 2
            && !self.guards_reaction()
            && self.request != 68
    }
    fn revive(&mut self, ctx: &mut MonsterContext<'_>) {
        // Event 23 clears timed control first. Never play 131 under
        // group 10, whose completion path would simply schedule EMC.
        ctx.finish_timed_ailment();
        self.clear(ctx);
        self.particles = Default::default();
        ctx.set_yaw(Angle::from_units(0x8000));
        self.script = Default::default();
        self.turn = None;
        self.flight = Default::default();
        self.wait = None;
        self.request = 67;
        self.delay = 0.;
        self.run(ctx, &[131]);
        self.film.start(ctx, 71);
    }
    fn step(&mut self, ctx: &mut MonsterContext<'_>, action: ActionId, dt: f32) {
        let entering = ctx.take_action_entry() || self.action != Some(action);
        let active = ctx.in_active_area();
        if self.film.running()
            && (entering || !active || !ctx.locally_owned() || ctx.health().0 == 0)
        {
            self.film.stop();
        }
        if entering {
            self.volley.heat.reset();
            if matches!(action.group, 10 | 11) {
                self.particles = Default::default();
                self.clear(ctx)
            }
            self.action = Some(action);
            self.script = Default::default();
            self.wait = None;
            self.turn = None;
            self.request = 255;
            self.falling_reaction = None;
            if action.group == 11 {
                self.flight = Default::default();
                stage_event(2);
                self.run(ctx, &[107]);
            } else if action.group == 10 {
                self.react(ctx, action.slot);
            } else if self.revive_due(ctx) {
                self.revive(ctx);
            } else {
                self.idle(ctx)
            }
            self.active = active;
            return;
        }
        let c = self.clip;
        if c == 0 {
            return;
        }
        let layer = ctx.character().motion_frame();
        let (end, _, b, looping) = data::MOT[c as usize];
        let e = end as f32;
        let from = self.previous;
        // ADB3C runs before our callback. Only debit measured progress of the
        // last submitted layer, including GU's partial step at the handoff.
        let bound = ctx.character().packed_motion() == self.packed && self.packed != u16::MAX;
        let rem = layer.blend.max(0.);
        let native_step = ctx.character().scene_frames();
        if bound && self.source_left > 0. {
            // The source counts unscaled steps. GU may finish earlier in rage,
            // and a held layer cannot spend the wait by receiving callbacks.
            if rem < self.native_left
                || (rem == 0. && (layer.frame != from || layer.next != layer.frame))
            {
                self.source_left = (self.source_left - native_step).max(0.);
            }
            self.native_left = rem;
        }
        let playing = bound && rem == 0. && self.source_left == 0.;
        let now = if playing { layer.frame } else { from };
        // AD7B4 times the retail (group, slot), which stays unchanged across
        // the port's group-3 attacks. AD974 restarts this timer on a native
        // change. Count a new bound clip only after its first forward step.
        // A stalled layer, idle wrap or resubmission cannot feed the timer.
        if active
            && action.group == 3
            && ctx.locally_owned()
            && now > from
            && self.progressed_motion != Some(self.packed)
        {
            if self.progressed_motion.is_some() {
                unsafe {
                    ((ctx.actor_address() + 0x13f8) as *mut f32).write(0.);
                }
            }
            self.progressed_motion = Some(self.packed);
        }
        self.wrapped = playing && looping && b < end && now < from;
        // 951EB0 snapshots current, then 95231C/233C sets bit 4 on
        // *next >= end*. Equality alone is not FZ completion. Recover a
        // clamped overrun only when GU really signalled a terminal step.
        let next = if playing && layer.ended && !self.completed {
            now + native_step * self.motion_rate
        } else {
            now
        };
        let done = self.wrapped || next > e;
        let wrap = done && looping && b < end;
        let to = if self.wrapped {
            e + (now - b as f32).max(0.)
        } else if done {
            next
        } else {
            now
        };
        if wrap && layer.next < now && layer.next >= b as f32 {
            // Distinguish GU queued wrap from an explicit clip change.
            self.wrapped = true;
        }
        self.completed |= done;
        let sample = to.min(e);
        if !active && self.active {
            self.clear(ctx);
            self.script = Default::default();
            self.notice = [0.; 4];
            self.engaged = false;
        }
        self.active = active;
        if c != 146 || !active || !ctx.locally_owned() {
            self.volley.heat.reset();
        } else if playing {
            self.volley
                .heat
                .advance(ctx, from, now, self.scene_clock, dt);
        }
        if active && ctx.locally_owned() && action.group != 11 {
            self.volley.update(ctx, dt, c, now, self.scene_clock);
            self.mirrors.update(ctx, dt, &mut self.volley, c);
        }
        // History advances once, independently of scene visibility. Never
        // re-enter attack, camera, sound or AI dispatch during restoration.
        self.particles.update(ctx, c, now, playing, active, dt);
        if playing && (to > from || wrap) && (active || matches!(c, 131 | 143)) {
            for &row in data::fx(c) {
                if cross(c, from, to, wrap, marker(row.0, self.motion_rate)) {
                    self.particles.spawn(ctx, c, row, active);
                }
            }
        }
        if active && playing && (to > from || wrap) {
            // 8183B51C (same area), +AA6 (rage). The direct 1023:18
            // bursts use the live joint's XZ and the actor's +708 ground
            // plane once. They neither follow the foot nor replace PAC.
            let steps = data::rage_steps(c);
            if !steps.is_empty() && ctx.is_enraged() {
                for &(joint, points) in steps {
                    if points.iter().any(|&t| cross(c, from, to, wrap, t as f32))
                        && let Some(mut p) = ctx.character().joint_position(joint)
                    {
                        p[1] = ctx.ground_height();
                        shot::emit(FX_1023_18, p);
                    }
                }
            }
            camera::feedback(ctx, c, from, to, wrap, self.motion_rate);
            for &cue in motion_sounds(c) {
                if cross(c, from, to, wrap, cue.0 as f32) {
                    mhfz_sdk::sound::play_monster_event(ctx, cue, &BASE, &PLUS)
                }
            }
            if action.group != 11 {
                if ctx.locally_owned() {
                    self.volley
                        .events(ctx, c, from, to, wrap, self.motion_rate, &mut self.mirrors);
                    if matches!(c, 52 | 121 | 132 | 133 | 137 | 147) {
                        self.mirrors.events(ctx, self.request, c, from, to)
                    }
                }
                for &(t, row) in data::attached(c) {
                    let point = marker(t, self.motion_rate);
                    // GU HDE windows age on scene time, even when the animation is faster.
                    if cross(c, from, to, wrap, point)
                        && let Some(id) = self.contact(ctx, row, (to - point) / self.motion_rate)
                    {
                        self.hits.push(id)
                    }
                }
            }
        }
        self.elements(ctx, sample);
        self.previous = if self.wrapped {
            if now < from { now } else { b as f32 }
        } else {
            sample
        };
        if self.wrapped {
            self.completed = false;
        }
        if action.group == 11 {
            if done {
                ctx.finish_slain_motion()
            }
            return;
        }
        if action.group == 10 {
            if self.revive_due(ctx) {
                ctx.finish_timed_ailment();
                ctx.schedule_emc();
            } else {
                self.reaction_step(ctx, action.slot, from, sample, dt, done);
            }
            return;
        }
        if !ctx.locally_owned() {
            return;
        }
        let (hp, max) = ctx.health();
        if hp == 0 {
            return;
        }
        // 8168AFC4: the protected path precedes event 23. Only
        // positive HP is restored. 6:8 is explicitly excluded.
        let protected = self.guard_frames > 0. && self.request != 68;
        if protected && self.phase <= 1 && hp <= max / 2 && hp > 1 {
            ctx.set_health(max / 2 + 1)
        } else if self.revive_due(ctx) {
            self.revive(ctx);
            return;
        }
        if !ctx.is_enraged()
            && state(ctx, |s| s.rage >= RAGE.0)
            && ctx.start_enrage(2. * RAGE.1 as f32)
        {
            state(ctx, |s| s.rage = 0)
        }
        if c == 143 && from <= 950. && to > 950. {
            self.phase = 2;
        }
        self.advance(ctx, from, sample, dt, done);
    }
}
// 81733142 scales only the special sample 2 by the previous playback
// rate. It is tested against the interval which has just played.
fn marker(t: u16, rate: f32) -> f32 {
    if t == 2 { 2. * rate } else { t as f32 }
}
fn cross(clip: u16, from: f32, to: f32, wrap: bool, t: f32) -> bool {
    let (e, _, b, looping) = data::MOT[clip as usize];
    from <= t
        && (if wrap && looping {
            to - e as f32 + (b as f32) < e as f32
        } else {
            t < to.min(e as f32)
        })
}
unsafe extern "C" fn tick(ctx: &mut MonsterContext<'_>, action: ActionId) {
    let dt = scene_frames();
    if ctx.health().0 > 0 && ctx.locally_owned() {
        Target::update(ctx, dt)
    }
    let mut ctrl = state(ctx, |s| core::mem::take(&mut s.controller));
    ctrl.scene_clock += dt;
    let previous = ctrl.writes_guard();
    ctrl.step(ctx, action, dt);
    // A native action (including finish_slain_motion) may change the scene.
    // Missing data during a transition must not discard the death timeline.
    let view = hunt_view();
    // Registration alone does not mean the terrain callback ran. A late
    // bind can also reset PartsDisp between the stage and monster updates.
    if let HuntView::Here(area) = view {
        SKY.with(|slot| {
            let Some(env) = slot else { return };
            let arena = area == 1;
            if !core::mem::take(&mut env.stage_moved) {
                env.update(dt, arena);
            } else if arena {
                if let Some(pair) = env.sample {
                    env.sync_sky(pair);
                } else {
                    // A camp tick already advanced the clock. Seek to the
                    // current event on entry without showing a white frame.
                    env.update(0., true);
                }
            }
        });
    }
    ctrl.refresh_guard(ctx, dt, previous);
    let rage = ctx.is_enraged();
    match view {
        HuntView::Here(_) => ctrl.score(ctx, action.group == 11, rage),
        HuntView::Pending => clear_outputs(),
        HuntView::Away => leave_stage(),
    }
    let mut flags = if rage { 64 } else { 0 };
    for (i, n) in state(ctx, |s| s.parts).iter().take(6).enumerate() {
        if *n >= if i <= 1 { 2 } else { 1 } {
            flags |= 1 << i
        }
    }
    if ctx.tail_detached() {
        flags |= 128;
    }
    if ctx.locally_owned() && flags & 1 != 0 && ctx.broken_parts_mask() & 4 == 0 {
        ctx.mark_broken_parts(4)
    }
    let bank = if ctrl.phase == 2 { 2 } else { 1 };
    if ctrl.draw != Some((bank, flags)) {
        apply(ctx, bank, flags);
        ctrl.draw = Some((bank, flags))
    }
    ctrl.motion_rate = if rage && action.group == 3 && !matches!(ctrl.request, 66..=68) {
        RAGE.2
    } else {
        1.
    };
    ctx.set_motion_speed(ctrl.motion_rate);
    // 53A0F8 rescales the native clock without advancing the source phase.
    if ctrl.native_left > 0. {
        ctrl.native_left = ctx.character().motion_frame().blend.max(0.);
        if ctrl.native_left > 0.
            && ctrl.packed != u16::MAX
            && ctx.character().packed_motion() == ctrl.packed
            && let Some(root) = &ctrl.outgoing
        {
            root.apply(ctx, ctrl.motion_rate);
        }
    }
    // Include the authored flight offset in the starting point for the
    // next GU step. Never compare positions across inactive area updates.
    let anchor = (ctx.locally_owned() && ctrl.active && action.group == 3)
        .then(|| ctx.simulation_position());
    state(ctx, |s| {
        s.last_position = anchor;
        s.controller = ctrl;
    });
}
extern "C" fn bonus(ctx: &MonsterContext<'_>) -> f32 {
    if ctx.is_enraged() {
        ctx.attack_rate() * (RAGE.3 - 1.)
    } else {
        0.
    }
}
// Subscribe to the SDK's existing 76154 dispatch. Do not clear the current
// script or any contact until GU actually enters a new action.
unsafe extern "C" fn requested(
    ctx: &mut MonsterContext<'_>,
    action: ActionId,
    _: monster::TransitionMode,
) -> monster::ActionDecision {
    if action.group == 10
        && ctx.health().0 > 0
        && state(ctx, |s| {
            let ctrl = &s.controller;
            ctrl.guards_reaction()
                || (ctrl.falling_reaction.is_some()
                    && matches!(action.slot, 7..=26 | 29 | 31 | 32 | 199))
                || (ctrl.action == Some(action) && matches!(action.slot, 29 | 31 | 32))
        })
    {
        return monster::ActionDecision::Block;
    }
    monster::ActionDecision::Native
}
extern "C" fn credit(ctx: &MonsterContext<'_>, slot: u8) {
    if slot < 4 {
        state(ctx, |s| s.tracking.credit_hit(slot))
    }
}
extern "C" fn damaged(ctx: &MonsterContext<'_>, _: u8, amount: i32) {
    let (hp, max) = ctx.health();
    if max > 0 && hp > 0 && amount > 0 && !ctx.is_enraged() {
        let i = 10 - (10 * u64::from(hp.min(max)) / u64::from(max)) as usize;
        state(ctx, |s| {
            s.rage = s.rage.saturating_add((amount as f32 * RAGE.4[i]) as u16)
        })
    }
}
unsafe extern "C" fn event(ctx: &mut MonsterContext<'_>, e: BehaviorEvent) {
    if let BehaviorEvent::PartThresholdCrossed { part } = e {
        state(ctx, |s| {
            if let Some(n) = s.parts.get_mut(part as usize) {
                *n = n.saturating_add(1).min(99)
            }
        })
    }
}
fn retire(actor: u32) -> bool {
    let old = STATES.with(|all| {
        let id = *all.iter().find(|(_, s)| s.actor == actor)?.0;
        all.remove(&id)
    });
    if let Some(mut s) = old {
        s.controller.volley.heat.reset();
        s.controller.film.stop();
        return true;
    }
    false
}
extern "C" fn destroyed(actor: u32) {
    if retire(actor) {
        clear_outputs();
        let view = hunt_view();
        // Actor retirement and leaving m72 are distinct. Keep the original
        // clock, disc and sample for the stage-owned end of the slain clip.
        drop(SKY.with(|slot| {
            if let Some(env) = slot
                && env.event == 2
                && view != HuntView::Away
            {
                env.tracks = Default::default();
                return None;
            }
            slot.take()
        }));
    }
}
extern "C" fn created(ctx: &mut MonsterContext<'_>) {
    retire(ctx.actor_address());
    leave_stage();
    SKY.with(|slot| *slot = Some(Environment::default()));
    reaction::install(ctx);
    apply(ctx, 1, 0);
    unsafe {
        EFFECTS.preload();
    }
}
unsafe extern "C" fn spawned(ctx: &mut MonsterContext<'_>) {
    state(ctx, |_| ());
}
extern "C" fn bind() {
    if let Err(e) = register_port(&DEFINITION) {
        forge::log::prelude::error!("em107 {e:?}")
    } else {
        if mhfz_sdk::effects::model::local_provider() {
            forge::log::prelude::info!("em107 Frontier renderer: original RGB");
        } else {
            forge::log::prelude::info!("em107 Frontier renderer: existing provider");
        }
        music::register();
    }
}
extern "C" fn map() {
    let Some(stage) = StageManager::current() else {
        return;
    };
    if let Err(e) = stage.register(
        MapId(72),
        2,
        [
            Some(c"最果ての地"),
            Some(c"World's End"),
            None,
            None,
            None,
            None,
            None,
            Some(c"世界盡頭"),
            Some(c"世界尽头"),
        ],
    ) {
        forge::log::prelude::error!("m72 {e:?}");
        return;
    }
    fog::install();
    heat::install();
    if let Err(e) = stage.set_tick(MapId(72), Some(stage_tick)) {
        forge::log::prelude::error!("m72 tick {e:?}");
    }
}
#[allow(clippy::not_unsafe_ptr_arg_deref)]
#[forge::entry]
fn start() {
    gear::install();
    stage::when_ready(map);
    monster::when_ready(bind);
}
