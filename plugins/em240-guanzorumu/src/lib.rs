#![no_std]
extern crate alloc;

use alloc::collections::BTreeMap;
use mhfz_sdk::monster::{
    target::{Perception, Targeting, Tracking},
};
use mhgu_sdk::{
    combat::collision::{hurt::MonsterSpawn, scene_frames},
    geometry::Angle,
    monster::{
        self, ActionId, BehaviorEvent, MonsterDefinition, MonsterEntity,
        behavior::BehaviorHooks,
        context::MonsterContext,
        species::{SpeciesDefinition, SpeciesIcon, SpeciesName},
    },
    scene::random_u32,
    sound::Bank,
    stage,
    sync::Shared,
};

mod ai;
mod zones;
mod contact_readback;
mod camera;
mod coop;
#[path = "../target/assets/tables.rs"]
pub(crate) mod data;
mod egyurasu;
#[allow(dead_code, unused_imports)]
#[path = "../target/assets/em241_00.bindings.rs"]
pub(crate) mod em241_port;
mod frontier_reaction;
mod grab40;
mod music;
mod native;
mod pac;
mod particle;
#[allow(dead_code, unused_imports)]
#[path = "../target/assets/em240_00.bindings.rs"]
pub(crate) mod port;
mod shot;
mod stage439;
mod light439;

use port::*;

// Exact Normal Guanzorumu (`sub_8107BEAA`, `off_82B2C8C8` tables 0..=10) draw-group bits.
const APP_ENRAGED: u16 = 1 << 0;
const APP_PHASE2: u16 = 1 << 1;
const APP_HEAD_BROKEN: u16 = 1 << 2;
const APP_WING_L_BROKEN: u16 = 1 << 3;
const APP_WING_R_BROKEN: u16 = 1 << 4;
const APP_CHEST_BROKEN: u16 = 1 << 5;
const APP_TAIL_BROKEN: u16 = 1 << 6;
const APP_TAIL_CUT: u16 = 1 << 7;

static SPECIES: SpeciesDefinition = SpeciesDefinition {
    alerts_hunters: Some(true),
    on_create: Some(created),
    ..SpeciesDefinition::custom(
        port::SPECIES,
        RESOURCES,
        SpeciesName::Localized([
            Some(c"帝征龍"),
            Some(c"Guanzorumu"),
            None,
            None,
            None,
            None,
            None,
            Some(c"帝征龍"),
            Some(c"帝征龙"),
        ]),
        SpeciesIcon::Texture {
            code: 10154,
            path: c"GUI\\frontier\\species\\em240_00",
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
        on_hunter_hit: Some(frontier_reaction::on_hunter_hit),
        on_damage_queued: None,
        on_damage_credit: Some(credit),
        attack_rate_bonus: Some(bonus),
        ..MonsterEntity::new(&SPECIES)
    }],
    on_destroy: Some(destroyed),
};

pub(crate) static BASE: Bank = Bank::new(SOUND_BASE);
pub(crate) static PLUS: Bank = Bank::new(SOUND_PLUS);
static STATES: Shared<BTreeMap<u16, Instance>> = Shared::new(BTreeMap::new());

// st439 event 1. Static geometry is group zero, only one sky sample is visible.
fn sync_arena_sky() {
    if !light439::in_arena() {return;}
    let visible=light439::sky_group();
    for g in 1..=13 {
        let want=g==visible;
        if stage::area_draw_group(g)==Some(!want) {
            let _=stage::set_area_draw_group(g,want);
        }
    }
}

#[derive(Default)]
pub(crate) struct Instance {
    spawn: Option<MonsterSpawn>,
    actor: u32,
    pub(crate) parts: [u8; 8],
    pub(crate) tracking: Tracking,
    pub(crate) controller: Controller,
    pub(crate) last_position: Option<[f32; 3]>,
    egy_last_count: usize,
    egy_spawn_wait: f32,
    thresholds: [u8;6],
}

pub(crate) fn state<R>(ctx: &MonsterContext<'_>, f: impl FnOnce(&mut Instance) -> R) -> R {
    STATES.with(|all| {
        let spawn = ctx.spawn();
        let s = all.entry(spawn.set_id).or_default();
        if s.actor != ctx.actor_address() || s.spawn != Some(spawn) {
            *s = Instance {
                actor: ctx.actor_address(),
                spawn: Some(spawn),
                ..Default::default()
            };
        }
        f(s)
    })
}

pub(crate) fn status(ctx: &MonsterContext<'_>) -> u32 {
    unsafe { *((ctx.actor_address() + 5160) as *const u32) }
}

pub(crate) struct Target;
impl Targeting for Target {
    const PERCEPTION: Perception = Perception {
        close_range: 400.0,
        missing_timer: 0.0,
    };
    fn with_tracking<R>(ctx: &MonsterContext<'_>, f: impl FnOnce(&mut Tracking) -> R) -> R {
        state(ctx, |s| f(&mut s.tracking))
    }
}

#[derive(Default)]
pub(crate) struct Controller {
    action: Option<ActionId>,
    pub(crate) clip: u16,
    previous: f32,
    pub(crate) motion_rate: f32,
    pub(crate) native_left: f32,
    pub(crate) outgoing: Option<native::BlendRoot>,
    pub(crate) outgoing_clip: u16,
    source_left: f32,
    pub(crate) packed: u16,
    progressed_motion: Option<u16>,
    wrapped: bool,
    completed: bool,
    cut_next: bool,
    seq: &'static [u16],
    script: ai::Script,
    pub(crate) flight: ai::FlightControl,
    pub(crate) request: u8,
    delay: f32,
    control_duration: f32,
    falling_reaction: Option<u8>,
    guard_frames: f32,
    saved_floor: Option<f32>,
    scene_clock: f32,
    turn: Option<Angle>,
    engaged: bool,
    pub(crate) intro_done: bool,
    roar85_done: bool,
    roar_reports: u8,
    played:[u64;2],
    chain_seen:u8,
    dive_reported: bool,
    roar40_done: bool,
    reported_forms: u8,
    milestone: u8,
    phase: u8,
    pub(crate) score: music::Score,
    grab_cooldown: f32,
    active: bool,
    pub(crate) film: camera::Film,
    particles: pac::Parents,
    slain_settled: bool,
    volley: shot::Volley,
    pub(crate) hidden_in_sky: bool,
}

fn apply_body_groups(ctx: &mut MonsterContext<'_>, bits: u16) {
    // GU 890770 may reset live mask bits without changing phase / part breaks.
    // Compare the actual 26 owned groups. Hide outgoing shells before exposing replacements.
    let mut enable=0u32;
    for &(g, phases, need, hide) in BODY_GROUPS {
        // Object 12 (material 53) bypasses 82B2C8C8. 8107B814 writes
        // the direct draw mask at actor+1584+12, 8107C002 scrolls UV0.
        let want=bits!=u16::MAX && if g==11 {
            bits & APP_ENRAGED != 0
        } else {
            phases&1!=0 && bits&need==need && bits&hide==0
        };
        if ctx.character().draw_group_visible(g)!=want {
            if want { enable|=1u32<<g; } else { ctx.set_draw_group_visible(g,false); }
        }
    }
    while enable!=0 {
        let g=enable.trailing_zeros() as u16;
        ctx.set_draw_group_visible(g,true);
        enable&=enable-1;
    }
}

impl Controller {
    // Normal 8107B814 writes +C8B from +CC4 and +AA6. No extreme forms.
    fn form(&self) -> u8 {
        (u8::from(self.phase >= 1) << 1) | u8::from(self.frontier_rage())
    }

    fn frontier_rage(&self) -> bool {
        if self.phase == 0 { self.roar85_done } else { self.roar40_done }
    }

    fn uses_arena_walls(&self, _height: f32) -> bool {
        // 810826A8: the opening leap restores walls at key 176.
        let landed = self.intro_done || (self.request == ai::REQ_OPENING
            && ((self.clip == 165 && self.previous >= 176.0) || self.clip == 12));
        landed && !self.hidden_in_sky
            // Preserve the off-platform 164 approach. Both source routes
            // finish inside the wall. Re-enable normal walls upon landing.
            && !(self.request==4 && (self.flight.grab_stage==2 ||
                (self.flight.grab_stage==3 && self.clip==164 && self.flight.airborne)))
    }

    fn clear(&mut self, ctx: &mut MonsterContext<'_>) {
        self.film.stop();
        ctx.close_attacks();
        self.volley.clear(ctx);
    }

    fn begin(&mut self, ctx: &mut MonsterContext<'_>, clip: u16, start: u32) {
        ctx.close_attacks();
        self.volley.retire_handles(ctx,clip);
        let (_, raw, _, looping) = data::MOT[clip as usize];
        let direct = core::mem::take(&mut self.cut_next)
            || self.clip == 0
            || (clip == self.clip && looping && self.completed);
        self.submit(ctx, clip, start, if direct { 0 } else { raw });
    }

    fn submit(&mut self, ctx: &mut MonsterContext<'_>, clip: u16, start: u32, raw: u8) {
        state(ctx, |s| s.last_position = None);
        self.outgoing = (raw > 0
            && self.clip != 0
            && self.packed != u16::MAX
            && ctx.character().packed_motion() == self.packed)
            .then(|| native::BlendRoot::capture(ctx));
        self.outgoing_clip = self.clip;
        ctx.play_clip_blended(clip, start, f32::from(raw));
        self.clip = clip;
        self.packed = ctx.character().packed_motion();
        self.previous = start as f32;
        self.native_left = ctx.character().motion_frame().blend.max(0.0);
        self.source_left = if raw == 0 || self.native_left == 0.0 {
            0.0
        } else {
            2.0 * f32::from(raw / 2 + 1)
        };
        self.wrapped = false;
        self.completed = false;
    }

    fn run(&mut self, ctx: &mut MonsterContext<'_>, seq: &'static [u16]) {
        self.seq = &seq[1..];
        self.begin(ctx, seq[0], 0);
    }

    fn step(&mut self, ctx: &mut MonsterContext<'_>, action: ActionId, dt: f32) {
        let entering = ctx.take_action_entry() || self.action != Some(action);
        let active = ctx.in_active_area();

        if entering {
            // Never abort an active `6:1` opening animation or `6:2` Phase 2 awakening cutscene
            // when GU transitions its internal discovery/group-3 action slot!
            if !matches!(action.group, 10 | 11)
                && matches!(self.request, ai::REQ_OPENING | ai::REQ_AWAKEN | ai::REQ_ROAR_85 | ai::REQ_ROAR_40)
            {
                self.action = Some(action);
                self.active = active;
                return;
            }
            if matches!(action.group, 10 | 11) {
                self.particles.clear();
                self.clear(ctx);
            }
            self.action = Some(action);
            self.slain_settled = false;
            self.script = Default::default();
            self.turn = None;
            self.request = ai::REQ_IDLE;
            self.falling_reaction = None;
            if action.group == 11 {
                self.flight = Default::default();
                self.hidden_in_sky = false;
                light439::start(3);
                native::set_airborne_terrain_skip(ctx.actor_address(), false);
                coop::recall_all();
                frontier_reaction::reset_all();
                self.run(ctx, &[107]);
            } else if action.group == 10 {
                self.react(ctx, action.slot);
            } else {
                self.idle(ctx);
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
        let e = f32::from(end);
        let from = self.previous;
        let bound = ctx.character().packed_motion() == self.packed && self.packed != u16::MAX;
        let rem = layer.blend.max(0.0);
        let native_step = ctx.character().scene_frames();
        if bound && self.source_left > 0.0 {
            if rem < self.native_left
                || (rem == 0.0 && (layer.frame != from || layer.next != layer.frame))
            {
                self.source_left = (self.source_left - native_step).max(0.0);
            }
            self.native_left = rem;
        }
        let playing = bound && rem == 0.0 && self.source_left == 0.0;
        let now = if playing { layer.frame } else { from };

        // Reset GU's action timeout timer whenever a new clip begins advancing under group 3.
        if active
            && action.group == 3
            && ctx.locally_owned()
            && now > from
            && self.progressed_motion != Some(self.packed)
        {
            if self.progressed_motion.is_some() {
                unsafe {
                    ((ctx.actor_address() + 0x13f8) as *mut f32).write(0.0);
                }
            }
            self.progressed_motion = Some(self.packed);
        }

        self.wrapped = playing && looping && b < end && now < from;
        let next = if playing && layer.ended && !self.completed {
            now + native_step * self.motion_rate.max(1.0)
        } else {
            now
        };
        let done = self.wrapped || next > e;
        let wrap = done && looping && b < end;
        let to = if self.wrapped {
            e + (now - f32::from(b)).max(0.0)
        } else if done {
            next
        } else {
            now
        };
        if wrap && layer.next < now && layer.next >= f32::from(b) {
            self.wrapped = true;
        }
        self.completed |= done;
        let sample = to.min(e);

        if !active && self.active {
            self.clear(ctx);
            self.script = Default::default();
            self.engaged = false;
        }
        if !active {
            self.film.stop();
        }
        self.active = active;

        // Advance live moving projectiles (`Volley::update`) every frame while in Area 1!
        if active && action.group == 11 {
            self.volley.advance_effects(ctx, dt);
        } else if active && ctx.locally_owned() {
            self.volley.update(ctx, dt, self.scene_clock, (c==162).then_some((from,sample)));
        }

        // Drive PAC child particle emitters (`em154.pac` 137 cues)
        // The final 168 interval must settle against the wall before 56 spawns
        // the impact and tremor. Do not add it again during advance().
        if c==168 && playing && to>from && ctx.locally_owned() && ctx.health().0>0 && !matches!(action.group,10|11) {
            self.pounce_step(ctx,from,sample);
        }
        self.particles.update(ctx, active, dt);
        if playing && (to > from || wrap) && active {
            if action.group==3 && (1..64).contains(&self.request) {
                let seen=&mut self.played[usize::from(self.phase>0)];
                let bit=1u64<<self.request;
                if *seen&bit==0 {
                    *seen|=bit;
                    forge::log::prelude::info!("em240 played phase={} request={} clip={} mask={:x}",self.phase,self.request,c,*seen);
                }
            }
            if action.group==3 && matches!((self.request,c),
                (43,160)|(44,166)|(45,152)|(46,151)) {
                let bit=1u8<<(self.request-43);
                if self.chain_seen&bit==0 {
                    self.chain_seen|=bit;
                    forge::log::prelude::info!("em240 link120 request={} follow={} key={}",self.request,c,sample as i32);
                }
            }
            let rate = self.motion_rate.max(1.0);
            self.volley.permanent_rage=self.frontier_rage();
            for &row in data::fx(c) {
                if cross(c, from, to, wrap, marker(row.0, rate)) {
                    self.particles.spawn(ctx, row, active);
                }
            }
            self.volley
                .emit_motion_cues(ctx, c, from, to, wrap, rate, self.phase, self.request);
            if !self.film.running() {native::camera_feedback(ctx, c, from, to, wrap, rate);}
            for &cue in motion_sounds(c) {
                if cross(c, from, to, wrap, f32::from(cue.0)) {
                    mhfz_sdk::sound::play_monster_event(ctx, cue, &BASE, &PLUS);
                }
            }
            for &cue in cond_motion_sounds(c, self.phase.saturating_add(1)) {
                if cross(c, from, to, wrap, f32::from(cue.0)) {
                    mhfz_sdk::sound::play_monster_event(ctx, cue, &BASE, &PLUS);
                }
            }
            if action.group != 11 {
                if c==173 && to>=EMD[173].floats[1] {self.volley.stop_landing(ctx);}
                for &(t, row, flags) in data::attached(c) {
                    let point = marker(t, rate);
                    if cross(c, from, to, wrap, point) {
                        if row == ATTACK_SDT_59.0 && self.roar_reports < 8 {
                        self.roar_reports += 1;
                        forge::log::prelude::info!(
                            "em240 roar request={} clip={} key={} phase={} permanent={} rage={} hp={:?}",
                            self.request, c, t, self.phase, self.volley.permanent_rage, ctx.is_enraged(), ctx.health()
                        );
                    }
                    self.volley.pass_50=self.flight.passes;
                    self.volley.spawn_sdt_row(
                            ctx,
                            c,
                            t,
                            self.phase,
                            row,
                            flags,
                            (to - point) / rate,
                        );
                    }
                }
                for &(t, kind) in data::specials(c) {
                    // Same dispatcher for these paired markers. Leave all other simultaneous events intact.
                    if data::attached(c).iter().any(|&(at,row,_)| at==t && match kind {
                        0=>row==ATTACK_SDT_59.0, 2=>row==ATTACK_SDT_60.0, 3=>row==ATTACK_SDT_61.0,_=>false,
                    }) { continue; }
                    let point = marker(t, rate);
                    if cross(c, from, to, wrap, point) {
                        self.volley.trigger_special(
                            ctx,
                            c,
                            t,
                            self.phase,
                            kind,
                            (to - point) / rate,
                        );
                    }
                }
                if ctx.locally_owned() {
                    self.volley
                        .update_breath_trails(ctx, c, sample, self.phase, from);
                }
            }
        }

        self.previous = if self.wrapped {
            if now < from { now } else { f32::from(b) }
        } else {
            sample
        };
        if self.wrapped {
            self.completed = false;
        }

        if action.group == 11 {
            // The imported end frame can differ from the terminal GU sample.
            // Only the bound 107 can hand off to the native body point.
            if c == 107 && bound && layer.ended && !self.slain_settled {
                self.slain_settled = true;
                self.outgoing = None;
                self.volley.retire_effects();
                self.particles.clear();
            }
            if self.slain_settled {
                // A5334 clears +528 each tick. 17CEC8 tests it independently
                // of the monster-to-monster gate. Neither disables gathering.
                let st = status(ctx);
                if st != 0 {
                    unsafe { ((st + 0x528) as *mut u8).write(1); }
                    ctx.suppress_monster_push();
                }
            }
            return;
        }
        if action.group == 10 {
            self.reaction_step(ctx, action.slot, from, sample, dt, done);
            return;
        }
        if !ctx.locally_owned() || ctx.health().0 == 0 {
            return;
        }

        // Tick grab cooldown
        self.grab_cooldown = (self.grab_cooldown - dt).max(0.0);

        self.advance(ctx, from, sample, dt, done);
    }
}

pub(crate) fn marker(t: u16, rate: f32) -> f32 {
    if t == 2 { 2.0 * rate } else { f32::from(t) }
}

pub(crate) fn cross(clip: u16, from: f32, to: f32, wrap: bool, t: f32) -> bool {
    let (e, _, b, looping) = data::MOT[clip as usize];
    from <= t
        && (if wrap && looping {
            to - f32::from(e) + f32::from(b) < f32::from(e)
        } else {
            t < to.min(f32::from(e))
        })
}

unsafe extern "C" fn tick(ctx: &mut MonsterContext<'_>, action: ActionId) {
    let dt = scene_frames();
    contact_readback::update(ctx);
    if ctx.health().0 > 0 && ctx.locally_owned() {
        Target::update(ctx, dt);
    }

    // The quest may instantiate only one 241. Count live actors, not configured EXT slots.
    sync_breaks(ctx);
    if ctx.locally_owned() && ctx.in_active_area() && ctx.character().has_model()
        && ctx.character().area() == 1 && ctx.health().0 > 0 {
        let live=coop::reconcile();
        let should_spawn = state(ctx, |s| {
            let Some(n @ 0..=7) = live else { return false; };
            if n != s.egy_last_count {
                s.egy_last_count = n;
                s.egy_spawn_wait = 0.;
            }
            s.egy_spawn_wait -= dt;
            if s.egy_spawn_wait > 0. || dt<=0. {return false;}
            // Wait for the native roster to acknowledge each child. No pre-entry attempts.
            s.egy_spawn_wait = 60.;
            true
        });
        if should_spawn {
            let _ = native::spawn_dynamic_egyurasu(
                em241_port::SPECIES.get(),
                1,
                ctx.simulation_position(),
            );
        }
    }

    let mut ctrl = state(ctx, |s| core::mem::take(&mut s.controller));
    ctrl.scene_clock += dt;
    let previous = ctrl.writes_guard();
    let step_start = ctx.simulation_position();
    ctrl.step(ctx, action, dt);
    ctrl.refresh_guard(ctx, dt, previous);
    ctrl.update_bgm(ctx, action.group == 11);

    if action.group != 11 && ctx.health().0 > 0 {
        // The area event pair is sent on 6:2 entry, before the body switches.
        let storm=ctrl.request==ai::REQ_AWAKEN || ctrl.phase>=1;
        if storm { light439::start(1); }
    }
    light439::tick(if ctx.in_active_area(){1}else{0},dt);
    if ctx.in_active_area() {
        sync_arena_sky();
    }

    // Drive the GU timer from the Frontier transition, never the reverse.
    let rage = action.group != 11 && ctx.health().0 > 0 && ctrl.frontier_rage();
    if ctx.locally_owned() && ctx.health().0 > 0 && action.group != 11 {
        if rage && !ctx.is_enraged() {
            let _ = ctx.start_enrage(2.0 * f32::from(data::RAGE.1));
        } else if !rage && ctx.is_enraged() {
            ctx.end_enrage();
        }
    }
    // 8107BEAA: base + rage overlays + phase replacement + part overrides.
    // Keep the phase-two skin and actual breaks. Objects 8..11 are
    // live rage shells, including the separately drawn flame material.
    let form = if action.group == 11 || ctx.health().0 == 0 {
        ctrl.form() & !1
    } else { ctrl.form() };
    // Use the same accepted form as the model, even off screen or during flight.
    let zones_ready = zones::sync(ctx, form);
    if ctrl.hidden_in_sky {
        apply_body_groups(ctx,u16::MAX);
    } else {
        let broken = ctx.broken_parts_mask();
        let mut bits = (if form & 1 != 0 { APP_ENRAGED } else { 0 })
            | (if form & 2 != 0 { APP_PHASE2 } else { 0 });
        if broken & 2 != 0 { bits |= APP_HEAD_BROKEN; }
        if broken & 4 != 0 { bits |= APP_CHEST_BROKEN; }
        if broken & 8 != 0 { bits |= APP_WING_L_BROKEN; }
        if broken & 16 != 0 { bits |= APP_WING_R_BROKEN; }
        if ctx.tail_detached() { bits |= APP_TAIL_BROKEN | APP_TAIL_CUT; }
        apply_body_groups(ctx, bits);
        if ctrl.reported_forms & (1 << form) == 0 && ctx.in_active_area() && zones_ready {
            zones::report(ctx, form);
            ctrl.reported_forms |= 1 << form;
            let live = BODY_GROUPS.iter().fold(0u32, |m,&(g,_,_,_)|
                m | (u32::from(ctx.character().draw_group_visible(g)) << g));
            forge::log::prelude::info!("em240 form={} bits={:x} visible={:x} hp={:?}",form,bits,live,ctx.health());
        }
        if ctx.in_active_area() && !matches!(action.group,5|11) && ctx.health().0>0 {
            ctrl.volley.update_body_aura(ctx,ctrl.phase,bits&APP_ENRAGED!=0,ctrl.scene_clock,dt);
        }
    }

    ctrl.motion_rate = if rage
        && action.group == 3
        && !matches!(
            ctrl.request,
            ai::REQ_WAIT_INTRO | ai::REQ_OPENING | ai::REQ_AWAKEN
        ) {
        data::RAGE.2
    } else {
        1.0
    };
    ctx.set_motion_speed(ctrl.motion_rate);

    // Preserve outgoing root-motion velocity during GU motion blending (`BlendRoot`).
    if ctrl.native_left > 0.0 {
        ctrl.native_left = ctx.character().motion_frame().blend.max(0.0);
        if ctrl.native_left > 0.0 && !(ctrl.request==4 && ctrl.flight.grab_stage==2)
            && ctrl.packed != u16::MAX
            && ctx.character().packed_motion() == ctrl.packed
            && let Some(root) = &ctrl.outgoing
        {
            root.apply(ctx, ctrl.motion_rate);
        }
    }

    let pos = ctx.simulation_position();
    if ctx.locally_owned() && ctx.character().area() == 1 && ctrl.uses_arena_walls(pos[1]) {
        let resolved = stage439::resolve_boss_step(step_start, pos);
        if resolved != pos {
            ai::sync_boundary(ctx, resolved);
        }
    }

    // Publish Guanzorumu pose & rate to the 8 Egyurasu helpers (`sub_8108B41E`).
    coop::update_master(
        ctx.actor_address(),
        ctx.simulation_position(),
        ctx.yaw(),
        ctrl.phase,
        ctrl.motion_rate,
        ctx.health().0 > 0,
        Target::position(ctx),
        dt, ctrl.scene_clock,
    );


    let finish_slain = action.group == 11 && ctrl.slain_settled;
    let anchor = (ctx.locally_owned() && ctrl.active && action.group == 3)
        .then(|| ctx.simulation_position());
    state(ctx, |s| {
        s.last_position = anchor;
        s.controller = ctrl;
    });
    if finish_slain {
        // The SDK checks group 11, the motion end bit, phase, hunt kind and
        // the existing gather handle. No actor writes after its native call.
        ctx.finish_slain_motion();
        return;
    }
    // Consume after actual collision production, once per em240 tick.
    if ctx.in_active_area() && ctx.locally_owned() && ctx.character().area()==1 {
        tick_reactions_once(dt);
    }
}

extern "C" fn bonus(ctx: &MonsterContext<'_>) -> f32 {
    if ctx.is_enraged() {
        ctx.attack_rate() * 0.05
    } else {
        0.0
    }
}

unsafe extern "C" fn requested(
    ctx: &mut MonsterContext<'_>,
    action: ActionId,
    _: monster::TransitionMode,
) -> monster::ActionDecision {
    if action.group == 10
        && ctx.health().0 > 0
        && state(ctx, |s| {
            let ctrl = &s.controller;
            ctrl.hidden_in_sky
                || ctrl.guards_reaction()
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
        state(ctx, |s| s.tracking.credit_hit(slot));
    }
}

// 8108C838 / 824AD32C. Shared visual and reward bits, independent stagger counters.
fn sync_breaks(ctx: &mut MonsterContext<'_>) {
    if !ctx.locally_owned() { return; }
    let counts: [u8;6] = core::array::from_fn(|i|ctx.part_break_state(i as u8));
    let pending=state(ctx, |s| {
        let mut bits=0u16;
        for (i,count) in counts.iter().enumerate() {
            let n=(*count).max(s.thresholds[i]);
            if n<=s.parts[i] {continue;}
            s.parts[i]=n;
            if s.controller.phase>=1 && n>=2 {bits |= [2,4,8,8,16,16][i];}
        }
        bits
    });
    for slot in 1..=4u8 {
        let bit=1u16<<slot;
        if pending & bit != 0 {
            ctx.mark_broken_parts(bit);
            ctx.report_part_break_reward(slot);
        }
    }
}

unsafe extern "C" fn event(ctx: &mut MonsterContext<'_>, e: BehaviorEvent) {
    if let BehaviorEvent::PartThresholdCrossed { part } = e {
        state(ctx, |s| {
            if let Some(n)=s.thresholds.get_mut(part as usize) { *n=n.saturating_add(1); }
        });
        sync_breaks(ctx);
    }
}

extern "C" fn destroyed(actor: u32) {
    contact_readback::reset();
    let last = STATES.with(|all| {
        if let Some(id) = all.iter().find(|(_, s)| s.actor == actor).map(|(k, _)| *k) {
            if let Some(mut inst) = all.remove(&id) {
                inst.controller.film.stop();
            }
        }
        all.is_empty()
    });
    coop::reset_master(actor);
    frontier_reaction::reset_all();
    if last {
        unsafe {
            frontier_reaction::release_cache();
            BASE.release_cached();
            PLUS.release_cached();
        }
    }
    music::clear();
    light439::start(0);

}

extern "C" fn created(ctx: &mut MonsterContext<'_>) {
    destroyed(ctx.actor_address());
    native::install_vtable(ctx);
    apply_body_groups(ctx, 0);
    light439::start(0);
    unsafe {
        BASE.preload();
        PLUS.preload();
        frontier_reaction::preload();
    }
}

unsafe extern "C" fn spawned(ctx: &mut MonsterContext<'_>) {
    let actor = ctx.actor_address();
    light439::start(0);
    unsafe {
        frontier_reaction::preload();
        *((actor + 96) as *mut [f32; 3]) = [1.0, 1.0, 1.0];
        let st = status(ctx);
        if st != 0 {
            *((st + 432) as *mut f32) = 1.0;
        }
    }
    let form = state(ctx, |s| s.controller.form());
    zones::sync(ctx, form);
}

fn tick_reactions_once(dt: f32) {
    static STAMP: Shared<u32> = Shared::new(0);
    let stamp = STAMP.with(|n| {
        *n = n.wrapping_add(1);
        *n
    });
    frontier_reaction::tick_reactions(dt, stamp);
}

extern "C" fn stage_tick(area: u8) {
    static IN_ARENA: Shared<bool> = Shared::new(false);
    light439::tick(area,0.);
    let was_inside = IN_ARENA.with(|v| core::mem::replace(v, area == 1));
    if area == 1 {
        sync_arena_sky();
    } else if was_inside {
        contact_readback::reset();
        frontier_reaction::reset_all();
    }
}

extern "C" fn map() {
    stage439::register(stage_tick);
}

extern "C" fn bind() {
    music::register();
    // The required Frontier prerequisite already owns the process-wide renderer.
    // Register only the two species. No second model provider or executable hooks.
    if let Err(e) = monster::register(&DEFINITION) {
        forge::log::prelude::error!("em240 register failed: {e:?}");
    }
    if let Err(e) = monster::register(&egyurasu::DEFINITION_157) {
        forge::log::prelude::error!("em241 register failed: {e:?}");
    }
}

#[allow(clippy::not_unsafe_ptr_arg_deref)]
#[forge::entry]
fn start() {
    stage::when_ready(map);
    monster::when_ready(bind);
}
