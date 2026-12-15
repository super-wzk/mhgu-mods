//! Frontier class 62. These objects outlive the casting motion.
use super::{Angle, Ctx, Point, Vec, data, fx};
use mhgu_sdk::{geometry::Bearing, monster::world::WorldAttack};

fn floor(c: &Ctx, [x, y, z]: Point) -> Option<Point> {
    Some([
        x,
        c.character()
            .floor_at([x, y + 1000., z])
            .filter(|y| y.is_finite())?,
        z,
    ])
}
fn contact(c: &mut Ctx, sub: u8, p: Point, elapsed: f32) -> Option<u32> {
    let &(_, row, _) = data::HITS.iter().find(|v| v.0 == sub)?;
    let id = c.spawn_world_attack(&WorldAttack {
        row,
        position: p,
        yaw: 0,
        scale: 1.,
        delay: 0.,
        elapsed,
        damage_flags: 0,
    });
    // HDE is independent of the SDK shell scan. Report the first
    // creation per type, never count acceptance as a hunter hit.
    use core::sync::atomic::{AtomicU32, Ordering};
    static SEEN: AtomicU32 = AtomicU32::new(0);
    let bit = 1 << (u32::from(sub == 93) * 2 + u32::from(id.is_some()));
    if SEEN.fetch_or(bit, Ordering::Relaxed) & bit == 0 {
        forge::log::prelude::info!(
            "HC wind 62:{} row={} created={}",
            sub,
            row,
            id.is_some() as u8
        );
    }
    id
}
struct Warning {
    p: Point,
    unit: u32,
    age: f32,
}
struct Burst {
    id: u32,
    remaining: f32,
}
struct Column {
    p: Point,
    yaw: u16,
    age: f32,
    units: Vec<u32>,
    id: Option<u32>,
}
impl Column {
    fn stop(&mut self, c: &mut Ctx) {
        for token in self.units.drain(..) {
            fx::stop_shot(c.actor_address(), token)
        }
        if let Some(id) = self.id.take() {
            c.cancel_world_attack(id)
        }
    }
    // 81E62718. One heading update per source tick, including the
    // warning phase. A fractional tick keeps the same velocity.
    fn advance(&mut self, c: &mut Ctx, dt: f32) -> bool {
        let end = (self.age + dt).min(301.);
        while self.age < end {
            let tick = self.age as u16;
            let next = end.min(tick as f32 + 1.);
            let (s, z) = Angle::from_units(self.yaw).sin_cos();
            let distance = 60. * (next - self.age);
            let [x, y, w] = self.p;
            let Some(q) = floor(c, [x + s * distance, y, w + z * distance]) else {
                return false;
            };
            self.p = q;
            self.age = next;
            if next == tick as f32 + 1. {
                if tick < 120 {
                    self.yaw = self.yaw.wrapping_add(0x16c)
                }
                match tick + 1 {
                    20 | 40 => self.units.push(fx::drifting(c, 15, q, self.yaw)),
                    60 => {
                        self.stop(c);
                        self.units.push(fx::drifting(c, 16, q, self.yaw));
                        self.id = contact(c, 93, q, 0.);
                    }
                    _ => {}
                }
            }
        }
        if end >= 301. {
            return false;
        }
        for &unit in &self.units {
            fx::move_shot(c.actor_address(), unit, self.p)
        }
        // A base sphere and a vertical capsule share one hit serial.
        // The SDK single-sphere sweep cannot represent this HTS group.
        if let Some(id) = self.id {
            c.sustain_world_attack(id, self.p)
        }
        true
    }
}

#[derive(Default)]
pub struct Wind {
    marks: Vec<Warning>,
    bursts: Vec<Burst>,
    columns: Vec<Column>,
}
impl Wind {
    pub fn mark(&mut self, c: &Ctx, p: Point) -> bool {
        if let Some(p) = floor(c, p) {
            self.marks.push(Warning {
                p,
                unit: fx::drifting(c, 13, p, 0),
                age: 0.,
            });
            return true;
        }
        false
    }
    // 81C412B0. Joint 31 in em060_b maps to GU 50.
    pub fn fan(&mut self, c: &Ctx) {
        let Some([a, _, b]) = c.character().joint_position(50) else {
            return;
        };
        let [x, y, z] = c.simulation_position();
        let base = Bearing::between_xz((x, z), (a, b));
        let r = base.distance + 400.;
        for offset in [0, 9102, 58256] {
            let (s, w) = Angle::from_units(base.yaw.units().wrapping_add(offset)).sin_cos();
            self.mark(c, [x + r * s, y, z + r * w]);
        }
    }
    // 3:58, 82C693E4. Snapshot each hunter once, without later homing.
    pub fn cast(&mut self, c: &Ctx, prev: f32, t: f32) {
        for (i, (x, z)) in [
            (760., 300.),
            (-420., 210.),
            (650., -800.),
            (-100., 700.),
            (200., -550.),
            (-800., 0.),
        ]
        .into_iter()
        .enumerate()
        {
            let stamp = 4. * i as f32;
            if (prev == 0. || prev < stamp) && stamp <= t {
                self.mark(c, c.world_offset([x, 0., z]));
            }
        }
        if prev < 20. && t >= 20. {
            for p in c.hunters_in_area().into_iter().flatten() {
                self.mark(c, p);
            }
        }
        if prev < 60. && t >= 60. {
            for k in 0..4u16 {
                let axis = c.yaw().wrapping_add(k * 0x4000);
                let (s, w) = Angle::from_units(axis).sin_cos();
                let [x, y, z] = c.simulation_position();
                let Some(p) = floor(c, [x + s * 1000., y, z + w * 1000.]) else {
                    continue;
                };
                let yaw = axis.wrapping_add(0x1555);
                self.columns.push(Column {
                    p,
                    yaw,
                    age: 0.,
                    id: None,
                    units: alloc::vec![fx::drifting(c, 15, p, yaw)],
                });
            }
        }
    }
    pub fn trigger(&mut self, c: &mut Ctx, elapsed: f32) {
        self.detonate(c, Some(elapsed))
    }
    fn detonate(&mut self, c: &mut Ctx, forced: Option<f32>) {
        self.marks.retain(|m| {
            if forced.is_none() && m.age < 61. {
                return true;
            }
            let elapsed = forced.unwrap_or((m.age - 61.) * super::FRAMES_PER_TICK);
            fx::stop_shot(c.actor_address(), m.unit);
            fx::world(c, 14, m.p, 0);
            // HDE already carries the 20-frame delay and 6-frame window.
            if let Some(id) = contact(c, 91, m.p, elapsed) {
                self.bursts.push(Burst {
                    id,
                    remaining: 26. - elapsed,
                })
            }
            false
        });
    }
    pub fn advance(&mut self, c: &mut Ctx, dt: f32, casting: bool) {
        self.bursts.retain_mut(|b| {
            b.remaining -= dt * super::FRAMES_PER_TICK;
            if b.remaining <= 0. {
                c.cancel_world_attack(b.id);
                return false;
            }
            true
        });
        for m in &mut self.marks {
            m.age += dt;
            if casting {
                m.age = m.age.min(61.)
            }
        }
        if !casting {
            self.detonate(c, None)
        }
        self.columns.retain_mut(|col| {
            if col.advance(c, dt) {
                return true;
            }
            col.stop(c);
            false
        });
    }
    pub fn clear(&mut self, c: &mut Ctx) {
        for m in self.marks.drain(..) {
            fx::stop_shot(c.actor_address(), m.unit)
        }
        for b in self.bursts.drain(..) {
            c.cancel_world_attack(b.id)
        }
        for mut col in self.columns.drain(..) {
            col.stop(c)
        }
    }
}
