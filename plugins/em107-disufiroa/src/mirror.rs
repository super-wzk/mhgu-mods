use super::*;
use crate::particle::Effect;
use mhgu_sdk::{
    geometry::{Bearing, world_offset},
    monster::world::WorldAttack,
};

#[derive(Default)]
pub struct Field {
    points: [Option<[f32; 3]>; 3],
    crystals: Vec<Crystal>,
    beams: Vec<Beam>,
    turn: [f32; 2],
}
struct Crystal {
    pos: [f32; 3],
    age: f32,
    contact: Option<f32>,
    hit: Option<u32>,
    _effect: Option<Effect>,
}
struct Beam {
    origin: [f32; 3],
    angle: Angle,
    age: f32,
    kind: u16,
    clip: u16,
    pitch: u16,
    life: f32,
    handle: Option<u32>,
    layers: Vec<Effect>,
    children: mhfz_sdk::effects::ChildClock,
}
fn facing(pos: [f32; 3], target: [f32; 3]) -> Bearing {
    Bearing::between_xz((pos[0], pos[2]), (target[0], target[2]))
}
impl Beam {
    fn new(origin: [f32; 3], angle: Angle, kind: u16, clip: u16, pitch: u16, life: f32) -> Self {
        let routes: &[usize] = match kind {
            179 => &[FX_1023_8, FX_1024_4],
            180 => &[],
            265 => &[FX_1075_6, FX_1075_35],
            291 | 322 => &[FX_1075_40, FX_1075_41],
            292 | 325 => &[FX_1075_27, FX_1075_35],
            _ => unreachable!(),
        };
        let layers = routes
            .iter()
            .filter_map(|&r| {
                Effect::new(r, Anchor::RotatedWorld(origin, [pitch, angle.units(), 0]))
            })
            .collect();
        Self {
            origin,
            angle,
            age: 0.,
            kind,
            clip,
            pitch,
            life,
            handle: None,
            layers,
            children: Default::default(),
        }
    }
    // 81E5DB58 uses the third column of the same world matrix as the muzzle.
    // The nine direct producers have zero relative yaw and a scripted pitch.
    fn anchor(ctx: &MonsterContext<'_>, kind: u16) -> Option<([f32; 3], Angle)> {
        let m = ctx.character().joint_transform(JOINT_34 as u16)?;
        let z = if kind == 180 { 1000. } else { 0. };
        let p = core::array::from_fn(|i| m[12 + i] + m[8 + i] * z);
        Some((p, Bearing::between_xz((0., 0.), (m[8], m[10])).yaw))
    }
    fn stop(&self, ctx: &MonsterContext<'_>) {
        if let Some(id) = self.handle {
            ctx.cancel_world_attack(id)
        }
    }
    fn update(
        &mut self,
        ctx: &mut MonsterContext<'_>,
        dt: f32,
        mirrors: &mut [Crystal],
        volley: &mut shot::Volley,
    ) -> bool {
        self.age += dt * 0.5;
        let life = self.life;
        if self.age > life {
            return false;
        }
        if !matches!(self.kind, 292 | 325) {
            let Some((p, yaw)) = Self::anchor(ctx, self.kind) else {
                return false;
            };
            self.origin = p;
            self.angle = yaw;
        }
        if matches!(self.kind, 179 | 265 | 291 | 322) {
            let parent = if self.kind == 179 {
                FX_1023_8
            } else if self.kind == 265 {
                FX_1075_6
            } else {
                FX_1075_40
            };
            self.children
                .advance(dt, child_tracks(parent), 2. * life, |pulse| unsafe {
                    let pos = pulse.world_position(self.origin);
                    let yaw = self.angle.units();
                    EFFECTS.emit(pulse.route, Anchor::RotatedWorld(pos, [self.pitch, yaw, 0]));
                });
        }
        for fx in &self.layers {
            fx.move_to(self.origin, [self.pitch, self.angle.units(), 0]);
        }
        let (rise, fall) = if self.kind == 265 {
            (10., 20.)
        } else {
            (2., 10.)
        };
        let n = self.age as u32;
        let fraction = (n as f32 / rise).min(1.) - (n as f32 - (life - fall + 2.)).max(0.) / fall;
        if n == 0 {
            return true;
        }
        let (row, range) = match self.kind {
            179 => (ATTACK_DISU_62_179, 4000.),
            180 => (ATTACK_DISU_62_180, 2500.),
            265 => (ATTACK_DISU_62_265, 4000.),
            291 => (ATTACK_DISU_62_291, 3000.),
            292 => (ATTACK_DISU_62_292, 6000.),
            322 => (ATTACK_DISU_62_322, 6000.),
            325 => (ATTACK_DISU_62_325, 6000.),
            _ => unreachable!(),
        };
        let length = range * fraction;
        let (sn, cs) = Angle::from_units(self.pitch).sin_cos();
        let end = world_offset(self.origin, self.angle, [0., -sn * length, cs * length]);
        // 81E677EC r7=object+68, passed to 81705200 at 81E67BB8.
        // Only the height-qualified path casts the original bone-to-tip segment.
        if self.kind == 265
            && volley.even_tick(dt)
            && let Some(y) = ctx.character().floor_at(self.origin)
            && end[1] <= y
        {
            let p = native::intersection(ctx, self.origin, end).unwrap_or([end[0], y, end[2]]);
            volley.ice(ctx, p);
        }
        if self.handle.is_none() {
            self.handle = ctx.spawn_world_attack(&WorldAttack {
                row: row.0,
                position: self.origin,
                yaw: self.angle.units(),
                scale: 1.,
                delay: 0.,
                elapsed: 0.,
                damage_flags: 0,
            });
        }
        // Same HDE sphere sweep as em110 lightning. Always sweep from the current origin.
        if let Some(id) = self.handle {
            ctx.sustain_world_attack(id, self.origin);
            if !ctx.sustain_world_attack_swept(id, end) {
                return false;
            }
        }
        if self.kind == 322 {
            let (sin, cos) = self.angle.sin_cos();
            for m in mirrors
                .iter_mut()
                .filter(|m| m.age >= 60. && m.contact.is_none())
            {
                let dx = m.pos[0] - self.origin[0];
                let dz = m.pos[2] - self.origin[2];
                let z = (dx * sin + dz * cos).clamp(0., length);
                let dy = self.origin[1] - m.pos[1];
                let h = dy - dy.clamp(0., 1000.);
                if (dx - z * sin) * (dx - z * sin) + (dz - z * cos) * (dz - z * cos) + h * h
                    <= 1050. * 1050.
                {
                    m.contact = Some(1.);
                    let back = self.angle.offset(32768);
                    unsafe {
                        EFFECTS.emit(
                            FX_1076_25,
                            Anchor::World(world_offset(m.pos, back, [0., 0., 1000.]), back.units()),
                        );
                    }
                }
            }
        }
        true
    }
}
impl Field {
    pub fn clear(&mut self, ctx: &MonsterContext<'_>) {
        for beam in self.beams.drain(..) {
            beam.stop(ctx)
        }
        for m in self.crystals.drain(..) {
            if let Some(id) = m.hit {
                ctx.cancel_world_attack(id)
            }
        }
        self.reset();
    }
    pub fn reset(&mut self) {
        self.points = [None; 3];
        self.turn = [0.; 2];
    }
    // Only a live 290 can produce this group. Never reconstruct its
    // origin from the current pose after it has left the ground.
    pub(crate) fn split(&mut self, mut p: [f32; 3], yaw: Angle) {
        p[1] += 100.;
        for d in [0x71c7, 0x5c72, 0x8e39, 0xa38e] {
            self.beams
                .push(Beam::new(p, yaw.offset(d), 292, 137, 0, 40.));
        }
    }
    pub fn events(&mut self, ctx: &mut MonsterContext<'_>, req: u8, clip: u16, a: f32, b: f32) {
        let passed = |t: f32| a <= t && b > t;
        let pos = ctx.simulation_position();
        let yaw = Angle::from_units(ctx.yaw());
        if matches!(clip, 52 | 121) {
            let rate = if ctx.is_enraged() { RAGE.2 } else { 1. };
            for (kind, at, duration) in [(179, 134., 63.), (180, 136., 62.)] {
                let (time, pitch, life) = if clip == 52 {
                    (at - 112., 0xe39, 127.)
                } else {
                    (at, 0, (duration / rate) as u32 as f32)
                };
                if passed(time)
                    && let Some((p, yaw)) = Beam::anchor(ctx, kind)
                {
                    self.beams.push(Beam::new(p, yaw, kind, clip, pitch, life));
                }
            }
            return;
        }
        if matches!(clip, 132 | 133 | 137) {
            let (at, kind, pitch, life) = match clip {
                132 => (386., 265, 0x11c7, 47.),
                133 => (236., 265, 0, 47.),
                _ => (264., 291, 0, 68.),
            };
            if passed(at)
                && let Some((p, yaw)) = Beam::anchor(ctx, kind)
            {
                self.beams.push(Beam::new(p, yaw, kind, clip, pitch, life));
            }
            return;
        }
        let side = if req == 45 { 0x5555 } else { -0x5555 };
        for (i, (t, delta)) in [(100., 0), (118., side), (142., -side)]
            .into_iter()
            .enumerate()
        {
            if passed(t) {
                let angle = yaw.offset(delta);
                let p = world_offset(pos, angle, [0., 0., 2000.]);
                self.points[i] = Some(p);
                let hit = shot::fixed(ctx, ATTACK_DISU_62_320.0, p);
                // 81E69ACA creates a free warning. Its short tails continue
                // when the owned 1079:0 body appears on tick 50.
                unsafe {
                    EFFECTS.emit(FX_1024_26, Anchor::World(p, angle.units()));
                }
                self.crystals.push(Crystal {
                    pos: p,
                    age: 0.,
                    contact: None,
                    hit,
                    _effect: None,
                });
            }
        }
        for (i, (start, end)) in [(436., 460.), (606., 622.)].into_iter().enumerate() {
            let Some(p) = self.points[i + 1] else {
                continue;
            };
            if passed(start) {
                self.turn[i] =
                    yaw.delta_to(facing(pos, p).yaw).unsigned_abs() as f32 / (end - start);
            }
            let t = (b.min(end) - a.max(start)).max(0.);
            if t > 0. {
                ctx.set_yaw(yaw.step_toward(facing(pos, p).yaw, (t * self.turn[i]) as u16))
            }
        }
        for t in [510., 670.] {
            if passed(t)
                && let Some((p, yaw)) = Beam::anchor(ctx, 322)
            {
                self.beams.push(Beam::new(p, yaw, 322, 147, 0, 35.));
            }
        }
    }
    pub fn update(
        &mut self,
        ctx: &mut MonsterContext<'_>,
        dt: f32,
        volley: &mut shot::Volley,
        clip: u16,
    ) {
        let pos = ctx.simulation_position();
        let yaw = Angle::from_units(ctx.yaw());
        self.crystals.retain_mut(|m| {
            let prev = m.age;
            m.age += dt * 0.5;
            if prev < 50. && m.age >= 50. {
                m._effect = Effect::new(FX_1079_0, Anchor::World(m.pos, 0));
            }
            if m.age >= 460.
                || facing(pos, m.pos).distance <= 1000.
                || m.contact.is_some_and(|n| n >= 31.)
            {
                if let Some(id) = m.hit.take() {
                    ctx.cancel_world_attack(id)
                }
                volley.shatter(ctx, m.pos);
                return false;
            }
            if let Some(n) = m.contact.as_mut() {
                let before = *n;
                *n += dt * 0.5;
                if before < 10. && *n >= 10. {
                    let mut p = m.pos;
                    p[1] += 100.;
                    for d in [0x71c7, 0x5c72, 0x8e39, 0xa38e] {
                        self.beams
                            .push(Beam::new(p, yaw.offset(d), 325, 147, 0, 20.));
                    }
                }
            }
            true
        });
        self.beams.retain_mut(|beam| {
            let keep = clip == beam.clip && beam.update(ctx, dt, &mut self.crystals, volley);
            if !keep {
                beam.stop(ctx)
            }
            keep
        })
    }
}
