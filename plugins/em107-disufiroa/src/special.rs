//! Owner motion events, world objects and independent source-tick clocks.
use super::*;
use mhgu_sdk::geometry::Bearing;

fn floor(ctx: &MonsterContext<'_>, mut p: Point) -> Option<Point> {
    p[1] = ctx.character().floor_at(p)?;
    Some(p)
}
fn bone(ctx: &MonsterContext<'_>, j: i16) -> Option<Point> {
    ctx.character().joint_position(j as u16)
}
fn bearing(p: Point, q: Point) -> Bearing {
    Bearing::between_xz((p[0], p[2]), (q[0], q[2]))
}
fn burst(route: usize, p: Point, yaw: Angle) {
    unsafe {
        EFFECTS.emit(route, Anchor::World(p, yaw.units()));
    }
}
impl Volley {
    pub(crate) fn even_tick(&self, dt: f32) -> bool {
        (self.special.frames / 4.) as u32 != ((self.special.frames - dt) / 4.) as u32
    }
    pub(crate) fn ice(&mut self, ctx: &mut MonsterContext<'_>, p: Point) {
        area(ctx, &mut self.areas, ATTACK_DISU_62_266.0, p);
        emit(FX_1075_4, p)
    }
    // 81E646D2, only a natural expiry can start the next object.
    pub(super) fn expire(&mut self, ctx: &mut MonsterContext<'_>, row: u16, p: Point) {
        if row == ATTACK_DISU_62_268.0 {
            emit(FX_1075_14, p);
            emit(FX_1075_15, p);
            area(ctx, &mut self.areas, ATTACK_DISU_62_270.0, p);
        } else if row == ATTACK_DISU_62_270.0 {
            // 81E6ABDC attaches 1075:13 to 269 for 100 source updates.
            self.special
                .points
                .push(Node::new(269, p, Angle::from_units(0), 0, FX_1075_13))
        } else if row == ATTACK_DISU_62_271.0 {
            emit(FX_1075_19, p);
            area(ctx, &mut self.areas, ATTACK_DISU_62_272.0, p)
        } else if row == ATTACK_DISU_62_303.0 {
            area(ctx, &mut self.areas, ATTACK_DISU_62_326.0, p)
        } else if row == ATTACK_DISU_62_315.0 {
            area(ctx, &mut self.areas, ATTACK_DISU_62_327.0, p)
        }
    }
}

#[derive(Default)]
pub(super) struct Special {
    frames: f32,
    warnings: Vec<(Pulses, Point, u16)>,
    points: Vec<Node>,
    arcs: Vec<ArcShot>,
    wheels: Vec<Wheel>,
}
struct Node {
    kind: u16,
    p: Point,
    yaw: Angle,
    age: f32,
    variant: u8,
    fx: Option<Effect>,
    pulses: Option<Pulses>,
}
impl Node {
    fn new(kind: u16, p: Point, yaw: Angle, variant: u8, route: usize) -> Self {
        let fx = Effect::new(route, Anchor::World(p, yaw.units()));
        let pulses = Pulses::start(route, p, yaw.units());
        Self {
            kind,
            p,
            yaw,
            variant,
            age: 0.,
            fx,
            pulses,
        }
    }
    // 81F497FC spawns independent layers. 81F495B2 instead binds
    // the persistent model to the object and stops it on release.
    fn warning(kind: u16, p: Point, yaw: Angle, route: usize) -> Self {
        emit(route, p);
        Self {
            kind,
            p,
            yaw,
            age: 0.,
            variant: 0,
            fx: None,
            pulses: Pulses::start(route, p, 0),
        }
    }
    fn break_mirror(&mut self, ctx: &mut MonsterContext<'_>, areas: &mut Vec<Area>) {
        // 81E608FE joins both 1137 interruption and normal break here.
        // Preserve the same ice model for the last five source updates.
        emit(FX_1075_29, self.p);
        let row = ATTACK_DISU_62_290.0;
        let handle = ctx.spawn_world_attack(&WorldAttack {
            row,
            position: self.p,
            yaw: self.yaw.units(),
            scale: 9.,
            delay: 0.,
            elapsed: 30.,
            damage_flags: 0,
        });
        areas.push(Area {
            handle,
            p: self.p,
            row,
            left: 10.,
            owner: None,
            pulses: None,
            _fx: self.fx.take(),
        });
    }
    fn step(
        &mut self,
        ctx: &mut MonsterContext<'_>,
        dt: f32,
        clip: u16,
        shots: &mut Vec<Flight>,
        areas: &mut Vec<Area>,
        arcs: &mut Vec<ArcShot>,
    ) -> bool {
        let before = self.age;
        self.age += dt * 0.5;
        let at = |n: f32| before <= n && self.age > n;
        let p = self.p;
        let yaw = self.yaw;
        let live = match self.kind {
            264 | 267 => clip == 132,
            269 => self.age < 100.,
            289 => clip == 137 && self.age < 101.,
            290 => {
                if clip != 137 {
                    self.break_mirror(ctx, areas);
                    return false;
                }
                if at(13.) {
                    self.fx = Effect::new(FX_1076_22, Anchor::World(p, yaw.units()));
                }
                true
            }
            293 => clip == 138,
            294 => {
                // 81E6058A tests +152 before incrementing it.
                if at(10.) {
                    area(ctx, areas, ATTACK_DISU_78_44.0, p);
                    for x in [2000., -2000.] {
                        if let Some(mut q) = floor(ctx, world_offset(p, yaw, [x, 0., 0.])) {
                            emit(FX_1075_29, q);
                            q[1] += 100.;
                            for d in [0x2000, 0x6000, 0xa000, 0xe000] {
                                arcs.push(ArcShot::new(273, q, yaw.offset(d), 0));
                            }
                        }
                    }
                }
                self.age < 90.
            }
            295 => {
                let (sn, cs) = Angle::from_units(0xe001).sin_cos();
                self.p = world_offset(p, yaw, [0., -sn * 100. * dt, cs * 100. * dt]);
                self.age < 15.
            }
            296 => {
                self.p[1] -= dt * 0.5;
                clip == 140
            }
            297 => {
                // 81E6044A checks the owner up to 526. Rain survives recovery.
                if self.variant == 0 {
                    return clip == 140;
                }
                for &(t, local) in data::RAIN {
                    if at(t as f32)
                        && let Some(mut q) = floor(ctx, world_offset(p, yaw, local))
                    {
                        q[1] += 4000.;
                        shots.push(Flight::launch(ctx, 198, 0, q));
                    }
                }
                self.age <= 300.
            }
            298 => {
                if at(8.) {
                    self.fx = Effect::new(FX_1077_21, Anchor::World(p, yaw.units()));
                }
                if clip != 141 && at(119.) {
                    detonate(ctx, areas, p)
                }
                self.age <= 120.
            }
            300 => clip == 136,
            _ => unreachable!(),
        };
        if let Some(f) = &self.fx {
            f.move_to(
                self.p,
                [if self.kind == 295 { 0xe001 } else { 0 }, yaw.units(), 0],
            );
        }
        if let Some(v) = &mut self.pulses
            && !v.advance(dt, self.p, yaw.units())
        {
            self.pulses = None;
        }
        live
    }
}
fn detonate(ctx: &mut MonsterContext<'_>, areas: &mut Vec<Area>, p: Point) {
    emit(FX_1077_22, p);
    area(ctx, areas, ATTACK_DISU_62_299.0, p)
}

// Both members of each pair are owned by the same spawn. Never match a
// projectile from a different monster or a reused SDK particle slot.
struct ArcShot {
    kind: u16,
    variant: u8,
    shot: Flight,
    origin: Point,
    base: Angle,
}
impl ArcShot {
    fn new(kind: u16, p: Point, angle: Angle, variant: u8) -> Self {
        let (row, shell, route) = match kind {
            273 => (
                ATTACK_DISU_62_273,
                data::SHOT_273,
                match unsafe { random_u32() } % 3 {
                    0 => FX_1075_23,
                    1 => FX_1075_21,
                    _ => FX_1075_22,
                },
            ),
            284 => (ATTACK_DISU_62_284, data::SHOT_284, FX_1076_2),
            285 => (ATTACK_DISU_62_285, data::SHOT_285, FX_1076_5),
            286 => (ATTACK_DISU_62_286, data::SHOT_286, FX_1076_9),
            _ => unreachable!(),
        };
        Self {
            kind,
            variant,
            origin: p,
            base: angle,
            shot: Flight {
                row: row.0,
                shell,
                radius: 100.,
                height: 0.,
                on_ground: 0,
                flash: None,
                position: p,
                velocity: [0.; 3],
                gravity: 0.,
                age: 0.,
                angle,
                pitch: 0,
                contact: None,
                accepted: false,
                terminal: false,
                pulses: None,
                fx: Effect::new(route, Anchor::World(p, angle.units())),
            },
        }
    }
    fn advance(&mut self, ctx: &MonsterContext<'_>, dt: f32) -> bool {
        let s = &mut self.shot;
        let delay = u16::from_le_bytes([s.shell[0], s.shell[1]]) as f32;
        let end = delay + u16::from_le_bytes([s.shell[2], s.shell[3]]) as f32;
        if s.terminal || s.age >= end {
            return false;
        }
        let old = s.position;
        let prev = s.age;
        s.age = (prev + dt).min(end);
        let t = s.age * 0.5;
        if self.kind == 273 {
            s.position = world_offset(self.origin, self.base, [0., 0., 180. * t]);
        } else {
            // 81E66114 (286) and 81E661C0/62D0 (284/285).
            // Sum the rotated velocity at integer source ticks; apply only
            // the last fractional displacement at the next direction.
            let (d, speed) = if self.kind == 286 {
                (-546, 50.)
            } else {
                (364, 60.)
            };
            let d = if self.variant == 1 { -d } else { d };
            let halfway = |n: i32| Angle::from_units(0).offset(n * d / 2).sin_cos().0;
            let arc = |t: f32| {
                let n = t as i32;
                let head = world_offset(
                    [0.; 3],
                    self.base.offset((n + 1) * d / 2),
                    [0., 0., halfway(n) / halfway(1)],
                );
                world_offset(head, self.base.offset((n + 1) * d), [0., 0., t - n as f32])
            };
            s.angle = self.base.offset(d * (t as i32));
            let v = arc(t);
            let mut offset = v.map(|x| x * speed);
            if self.kind == 286 {
                let fade = (end - 20.) * 0.5;
                if prev * 0.5 < fade && t >= fade {
                    emit(FX_1076_36, old)
                }
                if t > fade {
                    let before = arc(fade);
                    offset = core::array::from_fn(|i| before[i] * (speed - 1.) + v[i]);
                }
            }
            s.position = core::array::from_fn(|i| self.origin[i] + offset[i]);
        }
        if let Some(fx) = &s.fx {
            fx.move_to(s.position, [0, s.angle.units(), 0]);
        }
        if s.contact
            .is_some_and(|id| ctx.world_attack_contact(id) == Some(2))
        {
            s.accepted = true;
            s.stop(ctx)
        }
        if s.age >= delay {
            s.submit(ctx, old)
        }
        true
    }
}

// The radial hit at 304 rotates in place as well as moving. Its shell holds
// the complete segment. The other three vertical capsules only translate.
struct Wheel {
    kind: u16,
    center: Point,
    base: Angle,
    age: f32,
    id: Option<u32>,
    fx: Option<Effect>,
    pulses: Option<Pulses>,
}
impl Wheel {
    fn new(ctx: &mut MonsterContext<'_>, kind: u16, center: Point, base: Angle) -> Self {
        let (row, route) = match kind {
            304 => (ATTACK_DISU_62_304, FX_1078_21),
            305 => (ATTACK_DISU_62_305, FX_1078_4),
            307 => (ATTACK_DISU_62_307, FX_1079_21),
            308 => (ATTACK_DISU_62_308, FX_1079_20),
            309 => (ATTACK_DISU_62_309, FX_1079_21),
            _ => unreachable!(),
        };
        let p = world_offset(center, base, [0., 0., Self::radius(kind)]);
        let id = if kind == 304 {
            None
        } else {
            fixed(ctx, row.0, p)
        };
        let fx = Effect::new(route, Anchor::World(p, base.units()));
        let pulses = Pulses::start(route, p, base.units());
        Self {
            kind,
            center,
            base,
            age: 0.,
            id,
            fx,
            pulses,
        }
    }
    fn radius(kind: u16) -> f32 {
        match kind {
            304 => 1200.,
            307 => 1400.,
            _ => 2250.,
        }
    }
    fn stop(&mut self, ctx: &MonsterContext<'_>) {
        if let Some(id) = self.id.take() {
            ctx.cancel_world_attack(id)
        }
    }
    fn update(&mut self, ctx: &MonsterContext<'_>, dt: f32) -> bool {
        let before = self.age;
        self.age += dt * 0.5;
        let n = self.age as i32;
        let k = self.kind;
        let (life, delta) = match k {
            304 => (255., (n - 91).max(0)),
            305 => (220., 3 * (n / 2)),
            307 => (145., -3 * ((n - 30).max(0) / 2)),
            _ => (145., 3 * ((n - 30).max(0) / 2)),
        };
        if self.age >= life {
            return false;
        }
        let angle = self.base.offset(if delta < 0 {
            -degrees(-delta)
        } else {
            degrees(delta)
        });
        let mut p = world_offset(self.center, angle, [0., 0., Self::radius(k)]);
        if k == 305 {
            p = world_offset(p, Angle::from_units(ctx.yaw()), [0., 0., 400.]);
        }
        if k >= 307 && before < 20. && self.age >= 20. {
            let r = if k == 308 { FX_1078_5 } else { FX_1078_2 };
            self.fx = Effect::new(r, Anchor::World(p, angle.units()));
            self.pulses = Pulses::start(r, p, angle.units());
        }
        if let Some(f) = &self.fx {
            f.move_to(p, [0, angle.units(), 0]);
        }
        if let Some(v) = &mut self.pulses
            && !v.advance(dt, p, angle.units())
        {
            self.pulses = None;
        }
        if k == 304 {
            if self.age >= 27. {
                if self.id.is_none() {
                    self.id = shell(ctx, ATTACK_DISU_62_304.0, data::SHOT_304)
                }
                if let Some(id) = self.id
                    && !ctx.sweep_world_attack(
                        id,
                        &WorldCapsuleSweep {
                            previous: p,
                            current: world_offset(p, angle, [0., 0., 2000.]),
                            radius: 250.,
                            duration: 1.,
                            power: u16::from_le_bytes([data::SHOT_304[4], data::SHOT_304[5]]),
                            amount: u16::from(data::SHOT_304[24]),
                            status_flags: 0,
                        },
                    )
                {
                    self.stop(ctx)
                }
            }
        } else if let Some(id) = self.id {
            ctx.sustain_world_attack(id, p)
        }
        true
    }
}

impl Special {
    pub(super) fn clear(&mut self, ctx: &MonsterContext<'_>) {
        self.points.clear();
        self.warnings.clear();
        for mut a in self.arcs.drain(..) {
            a.shot.stop(ctx)
        }
        for mut w in self.wheels.drain(..) {
            w.stop(ctx)
        }
    }
    pub(super) fn update(
        &mut self,
        ctx: &mut MonsterContext<'_>,
        dt: f32,
        clip: u16,
        shots: &mut Vec<Flight>,
        areas: &mut Vec<Area>,
        scene_clock: f32,
    ) {
        self.warnings
            .retain_mut(|(pulse, p, yaw)| pulse.advance(dt, *p, *yaw));
        let prev = scene_clock - dt;
        self.frames = scene_clock;
        if clip == 137
            && (prev / 8.) as u32 != (self.frames / 8.) as u32
            && (104. ..160.).contains(&ctx.character().motion_sample())
            && let Some(p) = bone(ctx, JOINT_17)
        {
            self.points.push(Node::new(
                289,
                p,
                Angle::from_units(ctx.yaw()),
                0,
                FX_1076_24,
            ));
        }
        self.wheels.retain_mut(|w| {
            if w.update(ctx, dt) {
                true
            } else {
                w.stop(ctx);
                false
            }
        });
        self.arcs.retain_mut(|a| {
            if a.advance(ctx, dt) {
                true
            } else {
                a.shot.stop(ctx);
                false
            }
        });
        let len = self.arcs.len();
        for i in 0..len {
            let s = &self.arcs[i];
            if s.shot.terminal || !matches!(s.kind, 284 | 285) {
                continue;
            }
            let p = s.shot.position;
            let variant = s.variant;
            if let Some(j) = (i + 1..len).find(|&j| {
                let t = &self.arcs[j];
                t.kind == s.kind && !t.shot.terminal && bearing(p, t.shot.position).distance < 800.
            }) {
                for idx in [i, j] {
                    let a = &mut self.arcs[idx].shot;
                    a.terminal = true;
                    a.stop(ctx);
                    a.fx = None;
                }
                emit(FX_1076_12, p);
                self.arcs
                    .push(ArcShot::new(286, p, Angle::from_units(ctx.yaw()), variant));
            }
        }
        self.points
            .retain_mut(|v| v.step(ctx, dt, clip, shots, areas, &mut self.arcs));
    }

    pub(super) fn events(
        &mut self,
        ctx: &mut MonsterContext<'_>,
        clip: u16,
        from: f32,
        to: f32,
        shots: &mut Vec<Flight>,
        areas: &mut Vec<Area>,
        mirrors: &mut mirror::Field,
    ) {
        let at = |n: u16| from <= n as f32 && to > n as f32;
        let p = ctx.simulation_position();
        let yaw = Angle::from_units(ctx.yaw());
        let forward = |d| world_offset(p, yaw, [0., 0., d]);
        match clip {
            32 if at(160) => emit(FX_2000_7, p),
            132 => {
                if (220..=274).step_by(6).any(at) {
                    let q = forward(1500. * ctx.character().scale()[2]);
                    area(ctx, areas, ATTACK_DISU_62_264.0, q);
                    self.points.push(Node::new(264, q, yaw, 0, FX_1075_1));
                }
                if at(420) {
                    for i in 0..self.points.len() {
                        let n = &self.points[i];
                        if n.kind == 264 {
                            self.points.push(Node::new(267, n.p, n.yaw, 0, FX_1075_5));
                        }
                    }
                }
                if at(550) {
                    self.points.retain(|v| !matches!(v.kind, 264 | 267))
                }
            }
            133 => {
                for &(t, local) in data::ICE {
                    if at(t)
                        && let Some(j) = bone(ctx, JOINT_16)
                        && let Some(q) = floor(ctx, world_offset(j, yaw, local))
                    {
                        area(ctx, areas, ATTACK_DISU_62_268.0, q);
                    }
                }
            }
            134 if at(280) => {
                area(ctx, areas, ATTACK_DISU_62_271.0, p);
            }
            135 => {
                for (t, kind, d) in [(218, 284, 0), (338, 285, 32768)] {
                    if at(t) {
                        for (variant, j) in [(0, JOINT_39), (1, JOINT_43)] {
                            if let Some(q) = bone(ctx, j).and_then(|v| floor(ctx, v)) {
                                self.arcs
                                    .push(ArcShot::new(kind, q, yaw.offset(d), variant));
                            }
                        }
                    }
                }
            }
            136 => {
                if at(88)
                    && let Some(j) = bone(ctx, JOINT_52)
                {
                    for (variant, local) in [
                        [-700., 1000., 0.],
                        [700., 1000., 300.],
                        [200., 1000., 2300.],
                    ]
                    .into_iter()
                    .enumerate()
                    {
                        let q = world_offset(j, yaw, local);
                        self.points
                            .push(Node::new(300, q, yaw, variant as u8, FX_1075_37))
                    }
                }
                self.points.retain(|n| {
                    if n.kind != 300 {
                        return true;
                    }
                    let (t, d) = match n.variant {
                        0 => (234, -16384),
                        1 => (236, 16384),
                        _ => (238, 0),
                    };
                    if !at(t) {
                        return true;
                    }
                    emit(FX_1076_15, n.p);
                    shots.push(Flight::breath(287, n.p, n.yaw.offset(d), 0x2000));
                    false
                })
            }
            137 => {
                if at(130)
                    && let Some(q) = floor(ctx, forward(3500.))
                {
                    self.points.push(Node::warning(290, q, yaw, FX_1077_32));
                    area(ctx, areas, ATTACK_DISU_62_290.0, q);
                }
                self.points.retain_mut(|v| {
                    if v.kind != 290 {
                        return true;
                    }
                    if at(270) {
                        let q = world_offset(v.p, yaw, [0., 0., 1000.]);
                        burst(FX_1076_26, q, yaw);
                        if let Some(clock) = Pulses::start(FX_1076_26, q, yaw.units()) {
                            self.warnings.push((clock, q, yaw.units()));
                        }
                    }
                    if at(320) {
                        mirrors.split(v.p, yaw)
                    }
                    if at(400) {
                        v.break_mirror(ctx, areas);
                        return false;
                    }
                    true
                })
            }
            138 => {
                if at(198) {
                    let q = forward(1000. * ctx.character().scale()[2]);
                    self.points.push(Node::warning(293, q, yaw, FX_1077_31))
                }
                let mut after = None;
                self.points.retain_mut(|n| {
                    if n.kind != 293 {
                        return true;
                    }
                    for (t, r) in [
                        (210, FX_1077_31),
                        (218, FX_1077_29),
                        (300, FX_1076_37),
                        (340, FX_1075_17),
                        (340, FX_1075_9),
                        (340, FX_1076_29),
                        (340, FX_1076_31),
                    ] {
                        if at(t) {
                            if r == FX_1076_29 {
                                // 81E64550. The break at 500 overlaps until 506.
                                n.fx = Effect::new(r, Anchor::World(n.p, n.yaw.units()));
                            } else {
                                emit(r, n.p);
                            }
                            if t == 218 {
                                n.pulses = Pulses::start(r, n.p, n.yaw.units())
                            }
                        }
                    }
                    if at(346) {
                        let row = ATTACK_DISU_62_293.0;
                        area(ctx, areas, row, n.p);
                    }
                    if at(500) {
                        after = Some(Node::warning(294, n.p, n.yaw, FX_1076_34));
                        burst(FX_1076_33, n.p, n.yaw);
                        emit(FX_1075_9, n.p);
                        area(ctx, areas, ATTACK_DISU_62_294.0, n.p);
                    }
                    !at(506)
                });
                self.points.extend(after)
            }
            140 => {
                if at(164)
                    && let Some(q) = bone(ctx, JOINT_35)
                {
                    self.points.push(Node::new(295, q, yaw, 0, FX_1077_24))
                }
                if at(190)
                    && let Some(j) = bone(ctx, JOINT_35)
                {
                    self.points.push(Node::new(
                        296,
                        world_offset(j, yaw, [0., 1500., 1500.]),
                        yaw,
                        0,
                        FX_1077_9,
                    ))
                }
                if at(454)
                    && let Some(j) = bone(ctx, JOINT_35)
                {
                    let q = world_offset(j, yaw, [0., 1500., 1500.]);
                    let pitch =
                        Bearing::between_xz((0., 0.), (j[1] - q[1], bearing(j, q).distance)).yaw;
                    shots.push(Flight::breath(301, j, yaw, pitch.units()))
                }
                let mut after = None;
                self.points.retain_mut(|n| {
                    if n.kind == 296 {
                        if at(474) {
                            after = Some(Node::warning(297, n.p, n.yaw, FX_1077_25))
                        }
                        return !at(478);
                    }
                    true
                });
                self.points.extend(after);
                if at(526) {
                    for n in self
                        .points
                        .iter_mut()
                        .filter(|n| n.kind == 297 && n.variant == 0)
                    {
                        emit(FX_1077_17, n.p);
                        n.age = 0.;
                        n.variant = 1;
                    }
                }
            }
            141 => {
                for t in [152, 158, 166] {
                    if at(t)
                        && let Some(q) = bone(ctx, JOINT_51).and_then(|v| floor(ctx, v))
                    {
                        emit(FX_1025_2, q);
                        self.points.push(Node {
                            kind: 298,
                            p: q,
                            yaw,
                            variant: 0,
                            age: 0.,
                            fx: None,
                            pulses: None,
                        });
                        area(ctx, areas, ATTACK_DISU_62_298.0, q);
                    }
                }
                if at(334) {
                    self.points.retain(|v| {
                        if v.kind != 298 {
                            return true;
                        }
                        detonate(ctx, areas, v.p);
                        false
                    })
                }
            }
            142 => {
                if at(198)
                    && let Some(j) = bone(ctx, JOINT_34)
                {
                    shots.push(Flight::breath(
                        302,
                        world_offset(j, yaw, [0., 0., -100.]),
                        yaw,
                        0,
                    ))
                }
                if let Some(q) = floor(ctx, p) {
                    for i in 0..4 {
                        let a = yaw.offset(degrees(i * 90));
                        if at(228) {
                            let r = world_offset(q, a, [0., 0., 1200.]);
                            burst(FX_1078_38, r, a);
                            if let Some(clock) = Pulses::start(FX_1078_38, r, a.units()) {
                                self.warnings.push((clock, r, a.units()));
                            }
                        }
                        if at(316) {
                            self.wheels.push(Wheel::new(ctx, 304, q, a))
                        }
                    }
                }
                if at(500) {
                    for i in 0..6 {
                        self.wheels
                            .push(Wheel::new(ctx, 305, p, yaw.offset(degrees(i * 60))))
                    }
                }
            }
            144 => {
                if let Some(q) = floor(ctx, p) {
                    if at(180) {
                        area(ctx, areas, ATTACK_DISU_62_306.0, q)
                    }
                    if at(210) {
                        for i in 0..8 {
                            self.wheels
                                .push(Wheel::new(ctx, 307, q, yaw.offset(degrees(i * 45))))
                        }
                    }
                    if at(390) {
                        for i in 0..12 {
                            self.wheels.push(Wheel::new(
                                ctx,
                                308 + (i % 2) as u16,
                                q,
                                yaw.offset(degrees(i * 30)),
                            ))
                        }
                    }
                }
            }
            _ => {}
        }
    }
}
