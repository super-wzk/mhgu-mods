//! FZ factory 62. The SDK owns shell construction, expansion and collision.
use super::*;
use crate::particle::Effect;
use mhgu_sdk::{
    geometry::world_offset,
    monster::world::{WorldAttack, WorldCapsuleSweep, WorldShellAttack},
};

const _: () = assert!(core::mem::size_of::<WorldCapsuleSweep>() == 40);
#[path = "special.rs"]
mod special;
type Point = [f32; 3];

pub fn fixed(ctx: &mut MonsterContext<'_>, row: u16, position: Point) -> Option<u32> {
    ctx.spawn_world_attack(&WorldAttack {
        row,
        position,
        yaw: ctx.yaw(),
        scale: 1.,
        delay: 0.,
        elapsed: 0.,
        damage_flags: 0,
    })
}
pub fn emit(route: usize, p: Point) {
    unsafe {
        EFFECTS.emit(route, Anchor::World(p, 0));
    }
}

// Same actor HTS getter as SDK world::spawn_contact. Each group passed
// here contains exactly one shape, checked in the installed em107 ARC.
fn shell(ctx: &MonsterContext<'_>, row: u16, desc: [u8; 56]) -> Option<u32> {
    unsafe {
        let get: unsafe extern "C" fn(u32, u32) -> u32 =
            core::mem::transmute((forge_sys::mem::forge_mem_getMainTextAddr() + 0x7105c) as usize);
        let hts = get(ctx.actor_address(), u32::from(row));
        let attack = WorldShellAttack {
            row: desc,
            hts,
            group: desc[25],
            targets: 31,
            monster_reaction: 255,
        };
        ctx.spawn_world_shell_attack(&attack)
    }
}

// The parent and its short-definition tracks have separate lifetimes.
// Projectiles, pillars and warning marks own their respective clocks.
struct Pulses {
    route: usize,
    clock: mhfz_sdk::effects::ChildClock,
}
impl Pulses {
    fn start(route: usize, p: Point, yaw: u16) -> Option<Self> {
        if child_tracks(route).is_empty() {
            return None;
        }
        let mut owner = Self {
            route,
            clock: Default::default(),
        };
        owner.advance(0., p, yaw).then_some(owner)
    }
    fn advance(&mut self, dt: f32, p: Point, yaw: u16) -> bool {
        self.clock.advance(
            dt,
            child_tracks(self.route),
            f32::INFINITY,
            |child| unsafe {
                EFFECTS.emit(child.route, Anchor::World(child.world_position(p), yaw));
            },
        )
    }
}
struct Flight {
    row: u16,
    shell: [u8; 56],
    radius: f32,
    height: f32,
    on_ground: u16,
    flash: Option<usize>,
    position: Point,
    velocity: Point,
    gravity: f32,
    age: f32,
    angle: Angle,
    pitch: u16,
    contact: Option<u32>,
    accepted: bool,
    terminal: bool,
    pulses: Option<Pulses>,
    fx: Option<Effect>,
}

fn degrees(d: i32) -> i32 {
    (d as f32 * 65536. / 360. + 0.5) as i32
}

impl Flight {
    fn launch(ctx: &MonsterContext<'_>, kind: u16, index: i32, p: Point) -> Self {
        let mixed = || {
            if unsafe { random_u32() } & 1 == 0 {
                FX_1075_22
            } else {
                FX_1075_23
            }
        };
        let (row, shell, radius, height, on_ground, flash, fx, arc, y, z, g) = match kind {
            198 => (
                ATTACK_DISU_62_198,
                data::SHOT_198,
                150.,
                0.,
                ATTACK_DISU_62_178,
                Some(FX_1023_3),
                FX_1023_0,
                0,
                -90.,
                0.,
                0.,
            ),
            313 => {
                let (arc, y, z) = if index < 4 {
                    (90 * index + 45, 75., 40.)
                } else {
                    (45 * index - 180, 90., 65.)
                };
                (
                    ATTACK_DISU_62_313,
                    data::SHOT_313,
                    200.,
                    0.,
                    ATTACK_DISU_62_314,
                    Some(FX_1079_13),
                    mixed(),
                    arc,
                    y,
                    z,
                    -5.,
                )
            }
            316 => (
                ATTACK_DISU_62_316,
                data::SHOT_316,
                400.,
                500.,
                ATTACK_DISU_62_317,
                Some(FX_1079_5),
                FX_1079_3,
                0,
                -150.,
                0.,
                0.,
            ),
            318 => (
                ATTACK_DISU_62_318,
                data::SHOT_318,
                500.,
                0.,
                ATTACK_DISU_62_319,
                None,
                FX_1078_17,
                0,
                -13.333333,
                0.,
                0.,
            ),
            323 => (
                ATTACK_DISU_62_323,
                data::SHOT_323,
                200.,
                0.,
                ATTACK_DISU_62_324,
                Some(FX_1079_13),
                mixed(),
                60 * index - 450,
                265.,
                35.,
                -12.,
            ),
            _ => unreachable!(),
        };
        // 198 reuses the forward-facing 1023:0 from the mouth. Its travel
        // is vertical, so the owner's yaw cannot define the tail direction.
        let (angle, pitch) = if kind == 198 {
            (Angle::from_units(0), 0x4000)
        } else {
            (Angle::from_units(ctx.yaw()).offset(degrees(arc)), 0)
        };
        let layers = Effect::new(fx, Anchor::RotatedWorld(p, [pitch, angle.units(), 0]));
        let pulses = layers
            .as_ref()
            .and_then(|_| Pulses::start(fx, p, angle.units()));
        Self {
            pitch,
            row: row.0,
            shell,
            radius,
            height,
            on_ground: on_ground.0,
            flash,
            angle,
            gravity: g,
            age: 0.,
            position: p,
            velocity: world_offset([0.; 3], angle, [0., y, z]),
            contact: None,
            accepted: false,
            terminal: false,
            fx: layers,
            pulses,
        }
    }
    fn breath(kind: u16, p: Point, angle: Angle, pitch: u16) -> Self {
        let (row, shell, radius, speed, ground, flash, route) = match kind {
            287 => (
                ATTACK_DISU_62_287,
                data::SHOT_287,
                400.,
                240.,
                ATTACK_DISU_62_288,
                FX_1076_18,
                FX_1076_28,
            ),
            301 => (
                ATTACK_DISU_62_301,
                data::SHOT_301,
                150.,
                120.,
                ATTACK_DISU_62_178,
                FX_1023_3,
                FX_1023_0,
            ),
            302 => (
                ATTACK_DISU_62_302,
                data::SHOT_302,
                400.,
                0.,
                ATTACK_DISU_62_303,
                FX_1078_8,
                FX_1023_32,
            ),
            177 => (
                ATTACK_DISU_62_177,
                data::SHOT_177,
                150.,
                180.,
                ATTACK_DISU_62_178,
                FX_1023_3,
                FX_1023_0,
            ),
            181 => (
                ATTACK_DISU_62_181,
                data::SHOT_181,
                300.,
                180.,
                ATTACK_DISU_62_185,
                FX_1024_16,
                FX_1024_13,
            ),
            182 => (
                ATTACK_DISU_62_182,
                data::SHOT_182,
                300.,
                240.,
                ATTACK_DISU_62_183,
                FX_1024_0,
                FX_1024_13,
            ),
            188 => (
                ATTACK_DISU_62_188,
                data::SHOT_188,
                150.,
                90.,
                ATTACK_DISU_62_189,
                FX_1023_25,
                FX_1023_16,
            ),
            _ => unreachable!(),
        };
        let (sn, cs) = Angle::from_units(pitch).sin_cos();
        let fx = Effect::new(route, Anchor::RotatedWorld(p, [pitch, angle.units(), 0]));
        Self {
            row: row.0,
            shell,
            radius,
            height: 0.,
            on_ground: ground.0,
            flash: (kind != 182).then_some(flash),
            position: p,
            velocity: if kind == 302 {
                world_offset([0.; 3], angle, [0., -100., 25.])
            } else {
                world_offset([0.; 3], angle, [0., -speed * sn, speed * cs])
            },
            gravity: 0.,
            age: 0.,
            angle,
            pitch,
            contact: None,
            accepted: false,
            terminal: false,
            pulses: None,
            fx,
        }
    }
    fn stop(&mut self, ctx: &MonsterContext<'_>) {
        if let Some(id) = self.contact.take() {
            ctx.cancel_world_attack(id)
        }
    }
    fn submit(&mut self, ctx: &MonsterContext<'_>, mut previous: Point) {
        if self.accepted {
            return;
        }
        if self.contact.is_none() {
            self.contact = shell(ctx, self.row, self.shell);
        }
        if let Some(id) = self.contact {
            previous[1] += self.height;
            let mut current = self.position;
            // 287 uses a vertical capsule, not the centered sphere of 177.
            if self.row == ATTACK_DISU_62_287.0 {
                previous[1] += 500.;
                current[1] -= 500.;
            }
            let sweep = WorldCapsuleSweep {
                previous,
                current,
                radius: self.radius,
                duration: 1.,
                power: u16::from_le_bytes([self.shell[4], self.shell[5]]),
                amount: u16::from(self.shell[24]),
                status_flags: 0,
            };
            if !ctx.sweep_world_attack(id, &sweep) {
                self.stop(ctx)
            }
        }
    }
    fn step(
        &mut self,
        ctx: &mut MonsterContext<'_>,
        frames: f32,
        areas: &mut Vec<Area>,
        scatters: &mut Vec<Scatter>,
    ) -> bool {
        if self.terminal {
            return false;
        }
        if self
            .contact
            .is_some_and(|id| ctx.world_attack_contact(id) == Some(2))
        {
            self.accepted = true;
            self.stop(ctx);
        }
        let delay = u16::from_le_bytes([self.shell[0], self.shell[1]]) as f32;
        let life = u16::from_le_bytes([self.shell[2], self.shell[3]]) as f32;
        let old = self.position;
        let before = self.age;
        self.age += frames;
        if before >= delay + life {
            return false;
        }
        // 8183EC22 applies gravity first. Closed form through the last whole
        // tick and the fractional remainder keeps 30/60 Hz on the same curve.
        let t0 = before * 0.5;
        let t1 = self.age.min(delay + life) * 0.5;
        let sum = |t: f32| {
            let n = t as u32 as f32;
            (n + 1.) * (t - 0.5 * n)
        };
        for i in 0..3 {
            self.position[i] += self.velocity[i] * (t1 - t0)
        }
        self.position[1] += self.gravity * (sum(t1) - sum(t0));
        if let Some(y) = ctx.character().floor_at(old)
            && self.position[1] <= y
        {
            self.position[1] = y;
            if let Some(route) = self.flash {
                emit(route, self.position)
            }
            area(ctx, areas, self.on_ground, self.position);
            if self.row == ATTACK_DISU_62_177.0 || self.row == ATTACK_DISU_62_301.0 {
                scatters.push(Scatter {
                    p: self.position,
                    angle: self.angle,
                    age: 0.,
                    next: 0,
                });
            }
            // Keep the final sweep alive through the SDK contact pass.
            if self.age >= delay {
                self.submit(ctx, old)
            }
            self.fx = None;
            self.terminal = true;
            return self.contact.is_some();
        }
        if let Some(fx) = &self.fx {
            fx.move_to(self.position, [self.pitch, self.angle.units(), 0]);
        }
        if let Some(pulses) = &mut self.pulses
            && !pulses.advance(frames, self.position, self.angle.units())
        {
            self.pulses = None;
        }
        if self.age >= delay {
            self.submit(ctx, old)
        }
        true
    }
}

// 81E61B18. Object 192 owns no attack. Its counter starts at -1,
// emitting a separate 189 on each even source tick from 0 through 26.
struct Scatter {
    p: Point,
    angle: Angle,
    age: f32,
    next: usize,
}
impl Scatter {
    fn update(&mut self, ctx: &mut MonsterContext<'_>, dt: f32, areas: &mut Vec<Area>) -> bool {
        self.age += dt * 0.5;
        while self.next < data::SHARDS.len() && self.age >= (1 + 2 * self.next) as f32 {
            let p = world_offset(self.p, self.angle, data::SHARDS[self.next]);
            ground(ctx, areas, p, ATTACK_DISU_62_189.0, FX_1023_25);
            self.next += 1;
        }
        self.next < data::SHARDS.len()
    }
}
fn ground(ctx: &mut MonsterContext<'_>, areas: &mut Vec<Area>, mut p: Point, row: u16, fx: usize) {
    if let Some(y) = ctx.character().floor_at(p) {
        p[1] = y;
        emit(fx, p);
        area(ctx, areas, row, p);
    }
}

struct Area {
    pulses: Option<mhfz_sdk::effects::ChildClock>,
    handle: Option<u32>,
    p: Point,
    left: f32,
    owner: Option<(u16, f32)>,
    row: u16,
    _fx: Option<Effect>,
}
fn area(ctx: &mut MonsterContext<'_>, areas: &mut Vec<Area>, row: u16, p: Point) {
    // 81E645A2 enables 293 at motion sample 346 with +104=0,
    // +106=99 and +236=7. Skip the table's initial delay.
    let late = row == ATTACK_DISU_62_293.0;
    let handle = if late {
        ctx.spawn_world_attack(&WorldAttack {
            row,
            position: p,
            yaw: ctx.yaw(),
            scale: 7.,
            delay: 0.,
            elapsed: 100.,
            damage_flags: 0,
        })
    } else {
        fixed(ctx, row, p)
    };
    let duration = if late { 198. } else { data::area_time(row) };
    areas.push(Area {
        pulses: (row == ATTACK_DISU_62_178.0).then(Default::default),
        handle,
        p,
        left: duration,
        owner: if row == ATTACK_DISU_62_264.0 {
            Some((132, 550.))
        } else if row == ATTACK_DISU_62_290.0 {
            Some((137, 400.))
        } else if late {
            Some((138, 506.))
        } else {
            None
        },
        row,
        _fx: if row == ATTACK_DISU_62_183.0 {
            Effect::new(FX_1024_0, Anchor::World(p, 0))
        } else if row == ATTACK_DISU_62_268.0 {
            Effect::new(FX_1075_11, Anchor::World(p, 0))
        } else if row == ATTACK_DISU_62_271.0 {
            Effect::new(FX_1075_16, Anchor::World(p, 0))
        } else {
            None
        },
    });
}

// 819FF5EE and 819FF74A create two independent pairs. 312 spirals
// around its birth center. 310 becomes a separate rotating 311.
struct Pillar {
    pulses: Option<Pulses>,
    spiral: bool,
    second: bool,
    base: Point,
    pos: Point,
    angle: Angle,
    age: f32,
    handle: Option<u32>,
    fx: Option<Effect>,
}
impl Pillar {
    fn new(ctx: &MonsterContext<'_>, spiral: bool, second: bool) -> Self {
        let yaw = Angle::from_units(ctx.yaw());
        let owner = ctx.simulation_position();
        let z = if spiral {
            150.
        } else if second {
            400.
        } else {
            200.
        };
        let mut pos = world_offset(owner, yaw, [if second { -2000. } else { 2000. }, 0., z]);
        if let Some(y) = ctx.character().floor_at(owner) {
            pos[1] = y
        }
        let base = world_offset(owner, yaw, [0., 0., 150.]);
        let angle = yaw.offset(if second { 16384 } else { -16384 });
        if spiral {
            emit(FX_1079_19, pos)
        }
        Self {
            pulses: None,
            spiral,
            second,
            base,
            pos,
            angle,
            age: 0.,
            handle: None,
            fx: None,
        }
    }
    fn stop(&mut self, ctx: &MonsterContext<'_>) {
        if let Some(id) = self.handle.take() {
            ctx.cancel_world_attack(id)
        }
    }
    fn update(&mut self, ctx: &MonsterContext<'_>, frames: f32) -> bool {
        let before = self.age;
        self.age += frames * 0.5;
        let t = self.age;
        let edge = |k: f32| before < k && k <= t;
        let (row, desc, tip) = if self.spiral {
            if edge(24.) {
                self.fx = Effect::new(FX_1079_12, Anchor::World(self.pos, self.angle.units()))
            }
            if t < 25. {
                return true;
            }
            if t >= 275. {
                return false;
            }
            let step = (t - 25.) as i32;
            let deg = (i32::from(self.angle.units()) * 360 / 65536 + 180 - step).rem_euclid(360);
            let theta = Angle::from_units(degrees(deg) as u16);
            self.pos = world_offset(self.base, theta, [0., 0., 8. * (250 - step) as f32]);
            if let Some(fx) = &self.fx {
                fx.move_to(self.pos, [0, self.angle.units(), 0]);
            }
            let mut top = self.pos;
            top[1] += 1500.;
            (ATTACK_DISU_62_312, data::SHOT_312, top)
        } else {
            if let Some(pulses) = &mut self.pulses
                && !pulses.advance(frames, self.pos, self.angle.units())
            {
                self.pulses = None
            }
            let split = if self.second { 133. } else { 95. };
            for (at, route) in [
                (6., FX_1077_31),
                (10., FX_1077_29),
                (56., FX_1076_37),
                (71., FX_1075_17),
                (71., FX_1075_9),
                (71., FX_1076_29),
                (71., FX_1076_31),
                (split - 1., FX_1079_10),
            ] {
                if edge(at) {
                    let anchor = Anchor::World(self.pos, self.angle.units());
                    if route == FX_1076_29 {
                        // 81E639BC attaches the upright body to 310.
                        self.fx = Effect::new(route, anchor);
                    } else {
                        unsafe {
                            EFFECTS.emit(route, anchor);
                        }
                    }
                    if route == FX_1077_29 {
                        self.pulses = Pulses::start(route, self.pos, self.angle.units())
                    }
                }
            }
            if t < 80. {
                return true;
            }
            if t >= split + 50. {
                return false;
            }
            if edge(split) {
                // 1079:10 is already falling. Only the upright model ends.
                self.fx = None;
                self.stop(ctx)
            }
            let (row, desc, pitch) = if t < split {
                (ATTACK_DISU_62_310, data::SHOT_310, 0)
            } else {
                (
                    ATTACK_DISU_62_311,
                    data::SHOT_311,
                    ((t - split) as u16) * 364,
                )
            };
            let (sn, cs) = Angle::from_units(pitch).sin_cos();
            (
                row,
                desc,
                world_offset(self.pos, self.angle, [0., 1500. * cs, 1500. * sn]),
            )
        };
        if self.handle.is_none() {
            self.handle = shell(ctx, row.0, desc)
        }
        if let Some(id) = self.handle {
            let sweep = WorldCapsuleSweep {
                previous: self.pos,
                current: tip,
                radius: 400.,
                duration: 1.,
                power: u16::from_le_bytes([desc[4], desc[5]]),
                amount: 0,
                status_flags: 0,
            };
            if !ctx.sweep_world_attack(id, &sweep) {
                self.stop(ctx)
            }
        }
        true
    }
}

#[derive(Default)]
pub struct Volley {
    special: special::Special,
    pillars: Vec<Pillar>,
    shots: Vec<Flight>,
    scatters: Vec<Scatter>,
    areas: Vec<Area>,
    pub(super) heat: heat::Wave,
    warning: Option<(Point, Pulses)>,
}
impl Volley {
    pub fn clear(&mut self, ctx: &MonsterContext<'_>) {
        self.special.clear(ctx);
        for mut p in self.pillars.drain(..) {
            p.stop(ctx)
        }
        for mut s in self.shots.drain(..) {
            s.stop(ctx)
        }
        for a in self.areas.drain(..) {
            if let Some(id) = a.handle {
                ctx.cancel_world_attack(id)
            }
        }
        self.scatters.clear();
        self.heat.reset();
        self.warning = None;
    }
    pub fn shatter(&mut self, ctx: &mut MonsterContext<'_>, mut p: Point) {
        area(ctx, &mut self.areas, ATTACK_DISU_62_321.0, p);
        emit(FX_1079_2, p);
        p[1] += 200.;
        for i in 0..6 {
            self.shots.push(Flight::launch(ctx, 323, i, p))
        }
    }
    pub fn update(
        &mut self,
        ctx: &mut MonsterContext<'_>,
        dt: f32,
        clip: u16,
        sample: f32,
        scene_clock: f32,
    ) {
        if let Some((p, pulses)) = &mut self.warning
            && !pulses.advance(dt, *p, 0)
        {
            self.warning = None
        }
        self.pillars.retain_mut(|p| {
            let live = p.update(ctx, dt);
            if !live {
                p.stop(ctx)
            }
            live
        });
        // 81E61EE8 checks the current motion, not a crossing. A late
        // landing still detonates, as does leaving 1127 before sample 678.
        let mut detonations = Vec::new();
        let mut expired = Vec::new();
        self.areas.retain_mut(|a| {
            if a.row == ATTACK_DISU_62_183.0 && (clip != 127 || sample >= 678.) {
                if let Some(id) = a.handle.take() {
                    ctx.cancel_world_attack(id)
                }
                detonations.push(a.p);
                return false;
            }
            // These objects refresh +106 while their producer is alive.
            // Keep the existing serial and cancel it on the release sample.
            if let Some((owner, limit)) = a.owner {
                if owner != clip || sample >= limit {
                    if let Some(id) = a.handle.take() {
                        ctx.cancel_world_attack(id)
                    }
                    return false;
                }
                if let Some(id) = a.handle {
                    ctx.sustain_world_attack(id, a.p)
                }
                return true;
            }
            let prev = a.left;
            a.left -= dt;
            if let Some(clock) = &mut a.pulses {
                clock.advance(dt, child_tracks(FX_1023_3), 90., |pulse| {
                    emit(pulse.route, pulse.world_position(a.p));
                });
            }
            if a.row == ATTACK_DISU_62_315.0 && prev > 12. && a.left <= 12. {
                emit(FX_1079_6, a.p)
            }
            if a.left <= 0. {
                if let Some(id) = a.handle.take() {
                    ctx.cancel_world_attack(id)
                }
                expired.push((a.row, a.p));
            }
            a.left > 0.
        });
        for (row, p) in expired {
            self.expire(ctx, row, p)
        }
        for p in detonations {
            emit(FX_1024_2, p);
            area(ctx, &mut self.areas, ATTACK_DISU_62_184.0, p)
        }
        self.scatters
            .retain_mut(|s| s.update(ctx, dt, &mut self.areas));
        self.shots.retain_mut(|s| {
            let falling = !s.terminal && s.row == ATTACK_DISU_62_318.0;
            let live = s.step(ctx, dt, &mut self.areas, &mut self.scatters);
            if falling && s.terminal && clip == 146 {
                // Flight::step has just placed 319 at the sampled ground.
                self.heat.impact();
            }
            if !live {
                s.stop(ctx)
            }
            live
        });
        self.special
            .update(ctx, dt, clip, &mut self.shots, &mut self.areas, scene_clock);
    }
    pub fn events(
        &mut self,
        ctx: &mut MonsterContext<'_>,
        clip: u16,
        from: f32,
        to: f32,
        wrap: bool,
        rate: f32,
        mirrors: &mut mirror::Field,
    ) {
        let passed = |t| cross(clip, from, to, wrap, marker(t, rate));
        let pos = ctx.simulation_position();
        let yaw = Angle::from_units(ctx.yaw());
        self.special.events(
            ctx,
            clip,
            from,
            to,
            &mut self.shots,
            &mut self.areas,
            mirrors,
        );
        match clip {
            47 | 50 | 120 | 124 | 125 | 126 => {
                let (at, kind, side, pitch) = match clip {
                    47 => (82, 177, 0, 0x38e),
                    50 => (22, 177, 0, 0x2000),
                    120 => (226, 177, 0x4000, 0x71c),
                    124 => (250, 181, 0, 0x16c),
                    125 => (96, 177, 0, 0x38e),
                    126 => (116, 181, 0, 0x16c),
                    _ => unreachable!(),
                };
                if passed(at)
                    && let Some(mut p) = ctx.character().joint_position(JOINT_35 as u16)
                {
                    if matches!(clip, 47 | 120 | 125) {
                        p[1] = ctx.ground_height() + 150.;
                    }
                    self.shots
                        .push(Flight::breath(kind, p, yaw.offset(side), pitch));
                }
            }
            55 if passed(28) => {
                if let Some(p) = ctx.character().joint_position(JOINT_35 as u16) {
                    ground(ctx, &mut self.areas, p, ATTACK_DISU_62_187.0, FX_1025_0)
                }
            }
            59 | 60 if passed(112) => {
                if let Some(p) = ctx.character().joint_position(JOINT_51 as u16) {
                    ground(ctx, &mut self.areas, p, ATTACK_DISU_62_185.0, FX_1024_16)
                }
            }
            127 => {
                if passed(592)
                    && let Some(p) = ctx.character().joint_position(JOINT_35 as u16)
                {
                    self.shots.push(Flight::breath(182, p, yaw, 0x18e4))
                }
                let Some(base) = ctx.character().joint_position(JOINT_16 as u16) else {
                    return;
                };
                // 186 is a loop. Each of the two 188 chains uses short-circuit OR.
                for t in (300..=492).step_by(8) {
                    if passed(t) {
                        ground(ctx, &mut self.areas, base, ATTACK_DISU_62_186.0, FX_1024_3)
                    }
                }
                for (points, pitch) in data::BURSTS {
                    if points.iter().any(|&t| passed(t))
                        && let Some(p) = ctx.character().joint_position(JOINT_35 as u16)
                    {
                        let angle = mhgu_sdk::geometry::Bearing::between_xz(
                            (base[0], base[2]),
                            (p[0], p[2]),
                        )
                        .yaw;
                        self.shots.push(Flight::breath(188, p, angle, pitch))
                    }
                }
            }
            48 => {
                let roster = ctx.hunters_in_area();
                for (i, t) in [120, 152, 184, 216, 248].into_iter().enumerate() {
                    if !passed(t) {
                        continue;
                    }
                    let hunter = roster.get(i).copied().flatten();
                    let mut p = hunter.unwrap_or_else(|| {
                        let z = 1500. + 3000. * (unsafe { random_u32() } % 255) as f32 / 255.;
                        let delta = degrees((unsafe { random_u32() } % 360) as i32);
                        world_offset(pos, yaw.offset(delta), [0., 0., z])
                    });
                    p[1] += 4000.;
                    self.shots.push(Flight::launch(ctx, 198, 0, p));
                    if hunter.is_some() {
                        break;
                    }
                }
            }
            143 => {
                // Independent tests at 819FF5EE, 819FF74A and each 313 volley.
                if passed(2)
                    && let Some(mut p) = ctx.character().joint_position(JOINT_0 as u16)
                {
                    p[1] += 500.;
                    emit(FX_2000_5, p)
                }
                for (at, spiral) in [(410, true), (460, false)] {
                    if passed(at) {
                        for second in [false, true] {
                            self.pillars.push(Pillar::new(ctx, spiral, second))
                        }
                    }
                }
                for at in [702, 778] {
                    if passed(at)
                        && let Some(p) = ctx.character().joint_position(JOINT_35 as u16)
                    {
                        for i in [0, 1, 2, 3, 5, 6, 7, 9, 10, 11] {
                            self.shots.push(Flight::launch(ctx, 313, i, p))
                        }
                    }
                }
            }
            145 => {
                for &(t, id, local) in data::COLUMNS {
                    if !passed(t) {
                        continue;
                    }
                    let mut p = world_offset(pos, yaw, local);
                    if id == 315 {
                        area(ctx, &mut self.areas, ATTACK_DISU_62_315.0, p)
                    } else {
                        p[1] = 4500.;
                        self.shots.push(Flight::launch(ctx, 316, 0, p))
                    }
                }
            }
            146 => {
                if passed(220) {
                    self.heat.origin = Some(pos);
                    let p = world_offset(pos, yaw, [0., 2000., 2000.]);
                    emit(FX_1078_28, p);
                    self.warning = Pulses::start(FX_1078_28, p, 0).map(|clock| (p, clock));
                }
                if passed(238)
                    && let Some(base) = self.heat.origin
                {
                    self.shots.push(Flight::launch(
                        ctx,
                        318,
                        0,
                        world_offset(base, yaw, [0., 2000., 2000.]),
                    ));
                }
            }
            _ => {}
        }
    }
}
