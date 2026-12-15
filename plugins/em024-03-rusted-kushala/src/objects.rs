use super::{Ctx, Point, base, data::HDS, fx, ptr, read};
use alloc::vec::Vec;
use mhgu_sdk::{
    combat::collision::CachedHitShape,
    geometry::Angle,
    monster::world::{WorldCapsuleSweep, WorldShellAttack},
};
static SHAPE: CachedHitShape =
    CachedHitShape::new(c"shell\\em\\em024_00_shell00\\em024_00_00_hitsize");
pub fn preload() {
    unsafe { SHAPE.preload() }
}
pub fn ready() -> bool {
    unsafe { SHAPE.load() }
        .and_then(|s| s.rows_in_first_group(1))
        .is_some()
}
const _: () = assert!(size_of::<WorldCapsuleSweep>() == 40);
#[derive(Default)]
struct Contact {
    id: u32,
    power: u16,
    // At most one summary per object in the first cast. The SDK returns
    // 255 for a completed scan without contact, None for no scan.
    trace: bool,
    attempts: u32,
    accepted: u32,
    scans: u32,
    contact: Option<u8>,
}
impl Contact {
    fn new(trace: bool) -> Self {
        Self {
            trace,
            ..Self::default()
        }
    }
    fn observe(&mut self, c: &Ctx) -> Option<u8> {
        if self.id == 0 {
            return None;
        }
        let result = c.world_attack_contact(self.id);
        if self.trace
            && let Some(v) = result
        {
            self.scans += 1;
            if v != 255 {
                self.contact = Some(v);
            }
        }
        result
    }
    fn sweep(&mut self, c: &Ctx, row: usize, p: Point, q: Point, radius: f32, duration: f32) {
        if self.trace {
            self.attempts += 1;
        }
        if self.id == 0 {
            let Some(shape) = (unsafe { SHAPE.load() }) else {
                return;
            };
            let hit = WorldShellAttack {
                row: HDS[row],
                hts: shape.as_raw(),
                group: 0,
                targets: 31,
                monster_reaction: 255,
            };
            // SDK creates a class 2 shell with +110=1. 169548 returns
            // 1 for this route. Apply the living owner's C0528 rate once.
            let rate = read::<f32>(ptr(c.actor_address(), 0x1428), 900);
            let power = u16::from_le_bytes([hit.row[4], hit.row[5]]) as f32 * rate;
            if !power.is_finite() || (power <= 0. && row != 3) || power > 32767. {
                return;
            }
            let Some(id) = (unsafe { c.spawn_world_shell_attack(&hit) }) else {
                return;
            };
            self.id = id;
            self.power = power as u16;
        }
        let submitted = c.sweep_world_attack(
            self.id,
            &WorldCapsuleSweep {
                previous: p,
                current: q,
                radius,
                duration: duration * super::FRAMES_PER_TICK,
                power: self.power,
                amount: self.power,
                status_flags: 0,
            },
        );
        if self.trace && submitted {
            self.accepted += 1;
        }
    }
    fn cancel(&mut self, c: &mut Ctx, kind: &str) {
        if self.trace {
            forge::log::prelude::info!(
                "HC84 {} submitted={}/{} scans={} contact={:?} power={}",
                kind,
                self.accepted,
                self.attempts,
                self.scans,
                self.contact,
                self.power
            );
        }
        if self.id != 0 {
            c.cancel_world_attack(self.id);
            self.id = 0;
        }
    }
}
// Class 62:88 and 89 end with their source clip. The 149 children
// have their own effects and no confirmed mapping for reaction 88.
#[derive(Default)]
pub struct Cast {
    unit: u32,
    sub: u8,
    origin: Point,
    age: f32,
    hit: Contact,
    yaw: u16,
}
fn scatter(c: &Ctx, p: Point, r: f32) {
    let random =
        || ((unsafe { mhgu_sdk::particle::random_u32() } & 0xffff) as f32 / 32768. - 1.) * r;
    fx::residue(c, [p[0] + random(), p[1], p[2] + random()]);
}
impl Cast {
    pub fn start(&mut self, c: &Ctx, sub: u8) {
        let p = if sub == 88 {
            let Some(x) = c.character().joint_position(3) else {
                return;
            };
            x
        } else {
            c.simulation_position()
        };
        self.origin = p;
        self.sub = sub;
        self.yaw = c.yaw();
        self.unit = fx::cast(c, p, sub == 88);
        if sub == 89 {
            scatter(c, p, 1000.)
        }
    }
    pub fn advance(&mut self, c: &mut Ctx, dt: f32) {
        if self.sub == 0 || dt <= 0. {
            return;
        }
        let prev = self.age;
        self.age += dt;
        if self.sub == 89 {
            // 81E61250: keep contact for five ticks. Continue to shed
            // 149 every fourth tick until 32 is replaced.
            if prev < 5. {
                self.hit
                    .sweep(c, 5, self.origin, self.origin, 600., dt.min(5. - prev));
            } else if self.hit.id != 0 {
                self.hit.cancel(c, "armor")
            }
            for _ in (prev as u32 / 4)..(self.age as u32 / 4) {
                scatter(c, self.origin, 1000.)
            }
            return;
        }
        // 81E67718, 82771904. Length grows to 2000 in five
        // ticks. It is recomputed from the mouth, never integrated
        // as a free-flying projectile. Use a single retained sweep.
        let Some(p) = c.character().joint_position(3) else {
            self.stop(c);
            return;
        };
        // JointAngles follows joint 3 directly. Only the sweep reads p here.
        let (s, z) = Angle::from_units(self.yaw).sin_cos();
        let (v, h) = Angle::from_units(0x2000).sin_cos();
        let tip = |time: f32| {
            let d = 400. * time.min(5.);
            [p[0] + s * h * d, p[1] - v * d, p[2] + z * h * d]
        };
        let end = tip(self.age);
        if self.age >= 1. {
            self.hit.sweep(c, 4, p, end, 330., dt)
        }
        for tick in ((prev as u32 / 2 + 1) * 2..=self.age as u32).step_by(2) {
            let q = tip(tick as f32);
            if let Some(y) = c.character().floor_at([q[0], p[1], q[2]])
                && q[1] <= y
            {
                scatter(c, [q[0], y, q[2]], 400.)
            }
        }
    }
    pub fn stop(&mut self, c: &mut Ctx) {
        if self.sub != 0 {
            self.hit.cancel(c, "cast");
            fx::stop_shot(c.actor_address(), self.unit);
            *self = Self::default()
        }
    }
}
struct Downburst {
    p: Point,
    age: f32,
    hit: Contact,
}
impl Downburst {
    fn advance(&mut self, c: &mut Ctx, dt: f32) -> bool {
        let prev = self.age;
        self.age += dt;
        if prev >= 10. {
            self.hit.cancel(c, "9:30");
            return false;
        }
        // Source delay 10, duration 10 GU frames. The object survives
        // the transition out of 52.
        if prev < 5. && self.age >= 5. {
            fx::ground_at(c, self.p, 3.)
        }
        if self.age >= 5. {
            self.hit.sweep(c, 2, self.p, self.p, 350., dt.min(5.))
        }
        true
    }
}
// 81E35558 copies velocity and heading from the parent. 81E36676
// offsets the new sphere -600 along the heading; it cannot spawn children.
struct Wake {
    position: Point,
    velocity: Point,
    age: f32,
    hit: Contact,
}
impl Wake {
    fn advance(&mut self, c: &mut Ctx, dt: f32) -> bool {
        if self.age >= 4. {
            self.hit.cancel(c, "wake");
            return false;
        }
        let step = dt.min(4. - self.age);
        if step > 0. {
            let q = core::array::from_fn(|i| self.position[i] + self.velocity[i] * step);
            self.hit.sweep(c, 3, self.position, q, 330., step);
            self.position = q;
            self.age += step;
        }
        true
    }
}
struct Shot {
    position: Point,
    previous: Point,
    velocity: Point,
    yaw: u16,
    unit: u32,
    age: f32,
    hit: Contact,
    landed: Option<Point>,
}
struct Field {
    position: Point,
    yaw: u16,
    age: f32,
    blast: bool,
    marker: Option<u32>,
    hit: Contact,
}
impl Field {
    fn new(c: &Ctx, p: Point, yaw: u16, blast: bool, trace: bool) -> Self {
        fx::world(c, if blast { 3 } else { 4 }, p, yaw);
        Self {
            position: p,
            yaw,
            age: 0.,
            blast,
            marker: None,
            hit: Contact::new(trace),
        }
    }
    fn advance(&mut self, c: &mut Ctx, dt: f32) -> bool {
        if self.blast && self.hit.trace {
            self.hit.observe(c);
        }
        let prev = self.age;
        self.age += dt;
        if !self.blast {
            // Tick zero was emitted at creation. Catch every crossed multiple
            // once, even if the same advance also enters the burst window.
            let mut t = ((prev as u32 / 8) + 1) * 8;
            while t < 90 && t as f32 <= self.age {
                fx::world(c, 4, self.position, self.yaw);
                t += 8
            }
            if prev < 90. && self.age >= 90. {
                fx::world(c, 5, self.position, self.yaw);
                // The 62:151 marker is stationary and clocks 30 object
                // ticks after its warning. HDE records MAD1, HDS does not.
                self.marker = c.spawn_world_attack(&mhgu_sdk::monster::world::WorldAttack {
                    row: super::data::MARKER_ROW,
                    yaw: self.yaw,
                    position: self.position,
                    scale: 1.,
                    delay: 0.,
                    elapsed: (self.age - 90.) * super::FRAMES_PER_TICK,
                    damage_flags: 0,
                });
                if self.hit.trace {
                    forge::log::prelude::info!(
                        "HC84 marker HDE live={}",
                        self.marker.is_some() as u8
                    );
                }
            }
            if self.age >= 120. {
                self.stop(c);
                return false;
            }
        } else if prev >= 30. || (self.age >= 30. && prev >= 10.) {
            self.stop(c);
            return false;
        } else if self.age >= 10. {
            self.hit.sweep(c, 1, self.position, self.position, 600., dt);
        }
        true
    }
    fn stop(&mut self, c: &mut Ctx) {
        if let Some(id) = self.marker.take() {
            c.cancel_world_attack(id)
        }
        if self.blast {
            self.hit.cancel(c, "impact")
        }
    }
}
#[derive(Default)]
pub struct Objects {
    pub area: u8,
    shots: Vec<Shot>,
    wakes: Vec<Wake>,
    fields: Vec<Field>,
    pub wind: super::wind::Wind,
    rage: fx::Rage,
    bursts: Vec<Downburst>,
}
impl Objects {
    pub fn downburst(&mut self, c: &Ctx, trace: bool) {
        let y = c.ground_height();
        if c.simulation_position()[1] > y + 1000. || !y.is_finite() {
            return;
        }
        let [x, _, z] = c.world_offset([0., 0., 400. * c.character().scale()[2]]);
        let p = [x, y, z];
        fx::ground_at(c, p, 1.8);
        self.bursts.push(Downburst {
            p,
            age: 0.,
            hit: Contact::new(trace),
        })
    }
    pub fn launch(&mut self, c: &Ctx, trace: bool, pitch: u16, offset: u16) {
        self.area = c.character().area();
        let yaw = c.yaw().wrapping_add(offset);
        if let Some(p) = c
            .character()
            .joint_position(3)
            .filter(|p| p.iter().all(|x| x.is_finite()))
        {
            // 81E7236C: launch yaw uses the request offset, independent of head axes.
            let (s, z) = Angle::from_units(yaw).sin_cos();
            let (v, h) = Angle::from_units(pitch).sin_cos();
            self.shots.push(Shot {
                position: p,
                previous: p,
                velocity: [140. * s * h, -140. * v, 140. * z * h],
                yaw,
                unit: fx::missile(c, p, pitch, yaw),
                age: 0.,
                hit: Contact::new(trace),
                landed: None,
            });
        }
    }
    pub fn fire(&mut self, c: &Ctx, trace: bool) {
        let yaw = c.yaw();
        let initial = (self.shots.len(), self.fields.len());
        self.launch(c, trace, 182, 0);
        // Use the same roster slots as SDK hunter_positions. Pass the actual
        // hunter to 18192C so its floor mask (bridges, slopes) is retained.
        let manager = ptr(base(), 0x1885b58);
        if manager == 0 {
            return;
        }
        let at: unsafe extern "C" fn(u32, u32) -> u32 =
            unsafe { core::mem::transmute(base() + 0x276748) };
        for (slot, pos) in c.hunters_in_area().into_iter().enumerate() {
            let Some(mut p) = pos else { continue };
            let hunter = unsafe { at(manager, slot as u32) };
            if hunter == 0 {
                continue;
            }
            let Some((y, _)) = (unsafe { mhgu_sdk::character::Character::from_raw(hunter) })
                .and_then(|actor| actor.ground_heights(p))
                .filter(|(y, _)| y.is_finite())
            else {
                continue;
            };
            p[1] = y;
            self.fields.push(Field::new(c, p, yaw, false, trace));
        }
        if trace {
            forge::log::prelude::info!(
                "HC84 release shot={} markers={}",
                self.shots.len() - initial.0,
                self.fields.len() - initial.1
            );
        }
    }
    pub fn advance(&mut self, c: &mut Ctx, code: Option<u8>) {
        let dt = super::object_ticks();
        if dt <= 0. {
            return;
        }
        self.bursts.retain_mut(|b| b.advance(c, dt));
        self.rage.advance(c, dt, code);
        self.wind.advance(c, dt, matches!(code, Some(59 | 60)));
        self.wakes.retain_mut(|w| w.advance(c, dt));
        self.fields.retain_mut(|f| f.advance(c, dt));
        self.shots.retain_mut(|s| {
            let contact = s.hit.observe(c);
            if let Some(p) = s.landed {
                s.hit.cancel(c, "shot");
                self.fields.push(Field::new(c, p, s.yaw, true, s.hit.trace));
                return false;
            }
            if s.age >= 100. {
                s.hit.cancel(c, "shot");
                return false;
            }
            if contact == Some(2) {
                s.hit.cancel(c, "shot");
                fx::stop_shot(c.actor_address(), s.unit);
                return false;
            }
            let p = s.position;
            // Source delay 1, duration 99. Persistent velocity stays in
            // units per object tick. Only the last displacement is shortened.
            let step = dt.min(100. - s.age);
            let old_age = s.age;
            let mut q = core::array::from_fn(|i| p[i] + s.velocity[i] * step);
            s.age += step;
            if let Some(y) = c.character().floor_at(q).filter(|x| x.is_finite()) {
                if q[1] <= y {
                    let f = if p[1] > y {
                        (p[1] - y) / (p[1] - q[1])
                    } else {
                        0.
                    };
                    q = core::array::from_fn(|i| p[i] + (q[i] - p[i]) * f);
                    q[1] = c.character().floor_at(q).unwrap_or(y);
                    s.landed = Some(q);
                } else if s.age >= 100. {
                    s.landed = Some([q[0], y, q[2]])
                }
            }
            // 81E760C6: at a long update, create each child at its
            // actual crossing, with only the remaining fraction to advance.
            let mut tick = 9. + 4. * (((old_age - 5.).max(0.) / 4.) as u32 as f32);
            let travel = if s.landed.is_some() {
                let dot: f32 = (0..3).map(|k| (q[k] - p[k]) * s.velocity[k]).sum();
                (dot / (140. * 140.)).max(0.).min(step)
            } else {
                step
            };
            while tick <= old_age + travel {
                let (sn, cs) = Angle::from_units(s.yaw).sin_cos();
                let mut pos: Point =
                    core::array::from_fn(|i| p[i] + s.velocity[i] * (tick - old_age));
                pos[0] -= 600. * sn;
                pos[2] -= 600. * cs;
                let mut w = Wake {
                    position: pos,
                    velocity: s.velocity,
                    age: 0.,
                    hit: Contact::default(),
                };
                if w.advance(c, s.age - tick) {
                    self.wakes.push(w)
                }
                tick += 4.;
            }
            if s.age >= 1. && (s.age < 100. || old_age < 99.) {
                s.hit.sweep(c, 0, s.previous, q, 220., dt);
                s.previous = q;
            }
            s.position = q;
            fx::move_shot(c.actor_address(), s.unit, q);
            if s.landed.is_some() || s.age >= 100. {
                fx::stop_shot(c.actor_address(), s.unit);
            }
            true
        });
    }
    pub fn clear(&mut self, c: &mut Ctx) {
        self.rage = fx::Rage::default();
        self.wind.clear(c);
        for mut b in self.bursts.drain(..) {
            b.hit.cancel(c, "9:30")
        }
        for mut w in self.wakes.drain(..) {
            w.hit.cancel(c, "wake")
        }
        for mut s in self.shots.drain(..) {
            s.hit.cancel(c, "shot");
            fx::stop_shot(c.actor_address(), s.unit)
        }
        for mut f in self.fields.drain(..) {
            f.stop(c)
        }
    }
}
