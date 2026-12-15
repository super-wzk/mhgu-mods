use super::{
    Ctx, Point,
    data::{DUST, FX, WIND},
    ptr, read, write,
};
use alloc::vec::Vec;
use core::sync::atomic::{AtomicBool, AtomicU32, Ordering};
use mhgu_sdk::{
    particle::{self, Anchor, DrawModel, ModelRenderer},
    sync::Shared,
};
static NEXT: AtomicU32 = AtomicU32::new(1);
struct Unit {
    owner: u32,
    id: u32,
    token: u32,
    action: bool,
    armor: bool,
    shot: Option<Point>,
}
static LIVE: Shared<Vec<Unit>> = Shared::new(Vec::new());
static OBSERVED: AtomicBool = AtomicBool::new(false);
static DRAWING: AtomicBool = AtomicBool::new(false);
static RENDERER: ModelRenderer = ModelRenderer { matches, draw };
extern "C" fn released(id: u32) {
    LIVE.with(|v| v.retain(|u| u.id != id))
}
unsafe extern "C" fn matches(params: u32) -> bool {
    // Only 124:9 e117/e118 have FZR on these two private meshes.
    // Other m21 entries include stationary warnings and stay on the
    // shared renderer. Keep the frontier_ prefix for the packet pass.
    unsafe {
        particle::model_path_starts_with(params, b"effect\\rust_hc84_private\\m0\0")
            || ((particle::model_path_starts_with(params, b"effect\\frontier_hc84_gu3\\m24\0")
                || particle::model_path_starts_with(params, b"effect\\frontier_hc84_gu3\\m21\0"))
                && read::<[u8; 3]>(params, 116) == *b"FZR")
    }
}
// Test-008: generator +8 is a child, not the Bank emitter. Match its two
// live slots under the release observer, copy position, unlock before drawing.
unsafe extern "C" fn draw(native: DrawModel, g: u32, _: u32, ctx: u32, gain: u32) -> u32 {
    let child = ptr(g, 8);
    if child == 0 {
        return 0;
    }
    let pos = LIVE.with(|v| {
        v.iter()
            .find(|u| u.shot.is_some() && (ptr(u.id, 0x150) == child || ptr(u.id, 0x154) == child))
            .and_then(|u| u.shot)
    });
    let Some([x, y, z]) = pos else { return 0 };
    let p = ptr(g, 0xb0);
    if p != 0 && ptr(p, 4) == 0 && read::<u16>(g, 0xd0) == 1 {
        for off in [0x20, 0x30] {
            write(p, off, [x, y, z, 0.])
        }
    }
    // Converted EFL owns tint, UV animation, rotation and material.
    unsafe { native(g, ctx, gain) }
}
pub fn prepare() -> bool {
    if !OBSERVED.load(Ordering::Acquire) && particle::observe_release(released) {
        OBSERVED.store(true, Ordering::Release)
    }
    if !DRAWING.load(Ordering::Acquire) && particle::bind_model(&RENDERER) {
        DRAWING.store(true, Ordering::Release)
    }
    unsafe {
        FX.preload();
        WIND.preload();
        DUST.preload()
    }
    OBSERVED.load(Ordering::Acquire) && DRAWING.load(Ordering::Acquire)
}
pub fn ready() -> bool {
    unsafe { FX.resource() != 0 && DUST.resource() != 0 && WIND.resource() != 0 }
}
fn emit(owner: u32, route: usize, pose: Anchor, action: bool, shot: Option<Point>) -> u32 {
    // Bank calls accepted once per PEL layer. A shot owns the entire
    // route, including units whose first generator is still pending.
    let mut token = 0;
    let (bank, key) = if route >= 100 {
        (&WIND, route - 100)
    } else if route == 99 {
        (&DUST, 0)
    } else {
        (&FX, route)
    };
    unsafe {
        bank.emit_tracked(key, pose, |id| {
            while token == 0 {
                token = NEXT.fetch_add(1, Ordering::Relaxed);
            }
            LIVE.with(|v| {
                v.push(Unit {
                    owner,
                    id,
                    token,
                    action,
                    armor: (100..103).contains(&route),
                    shot,
                })
            });
        })
    }
    token
}
fn stop(owner: u32, cond: impl Fn(&Unit) -> bool) {
    // stop_unit may synchronously call released. Never hold LIVE across it.
    while let Some(id) = LIVE.with(|v| {
        v.iter()
            .position(|u| u.owner == owner && cond(u))
            .map(|i| v.swap_remove(i).id)
    }) {
        unsafe { particle::stop_unit(id) }
    }
}
pub fn stop_armor(a: u32) {
    stop(a, |u| u.armor)
}
pub fn stop_action(a: u32) {
    stop(a, |u| u.action)
}
pub fn stop_all(a: u32) {
    stop(a, |_| true)
}
// A freed emitter address can be reused while the earlier shot still flies.
pub fn stop_shot(a: u32, token: u32) {
    stop(a, |u| u.token == token && u.shot.is_some())
}
pub fn move_shot(a: u32, token: u32, p: Point) {
    // Select live siblings in address order. The release observer can
    // compact LIVE between setters, so never keep an index or a lock.
    let mut last = 0;
    while let Some(id) = LIVE.with(|v| {
        let u = v
            .iter_mut()
            .filter(|u| u.id > last && u.owner == a && u.token == token && u.shot.is_some())
            .min_by_key(|u| u.id)?;
        u.shot = Some(p);
        Some(u.id)
    }) {
        last = id;
        unsafe { particle::move_world_unit(id, p) }
    }
}
pub fn drifting(c: &Ctx, route: usize, p: Point, yaw: u16) -> u32 {
    emit(
        c.actor_address(),
        route,
        Anchor::RotatedWorld(p, [0, yaw, 0]),
        false,
        Some(p),
    )
}
pub fn rush(c: &Ctx) {
    let scale = c.character().scale()[0];
    let position = c.world_offset([0., 400. * scale, 800. * scale]);
    emit(
        c.actor_address(),
        10,
        Anchor::ScaledWorld {
            position,
            angles: [0, c.yaw(), 0],
            scale,
        },
        true,
        None,
    );
}
pub fn residue(c: &Ctx, p: Point) {
    // 81E6A338: 149 and 150 share this emitter pair.
    world(c, 18, p, c.yaw());
    if unsafe { particle::random_u32() } & 1 != 0 {
        world(c, 17, p, c.yaw());
    }
}
// 62:88 uses a live muzzle but the initial yaw stays fixed. The GU
// attachment owns translation throughout the effect, including late layers.
fn muzzle(c: &Ctx, route: usize, pitch: u16, yaw: u16, tracked: Option<Point>) -> u32 {
    let Some(parent) = c.character().particle_parent() else {
        return 0;
    };
    emit(
        c.actor_address(),
        route,
        Anchor::JointAngles {
            parent,
            joint: 3,
            offset: None,
            angles: [pitch, yaw, 0],
        },
        true,
        tracked,
    )
}
pub fn cast(c: &Ctx, p: Point, beam: bool) -> u32 {
    if beam {
        return muzzle(c, 19, 0x2000, c.yaw(), Some(p));
    }
    emit(
        c.actor_address(),
        20,
        Anchor::RotatedWorld(p, [0, c.yaw(), 0]),
        true,
        Some(p),
    )
}
pub fn missile(c: &Ctx, p: Point, pitch: u16, yaw: u16) -> u32 {
    emit(
        c.actor_address(),
        0,
        Anchor::RotatedWorld(p, [pitch, yaw, 0]),
        false,
        Some(p),
    )
}
pub fn mouth(c: &Ctx, route: usize, pitch: u16, offset: u16) {
    muzzle(c, route, pitch, c.yaw().wrapping_add(offset), None);
}
pub fn world(c: &Ctx, route: usize, p: Point, yaw: u16) -> u32 {
    emit(
        c.actor_address(),
        route,
        Anchor::RotatedWorld(p, [0, yaw, 0]),
        false,
        None,
    )
}
pub fn motion(c: &Ctx, route: usize, joint: u8) {
    let a = c.actor_address();
    if joint == 1 {
        // The FZ root marker (0,150,1100) is not GU's retargeted muzzle.
        // Apply its two particle routes once at the same socket as 66:6.
        mouth(c, route, 182, 0);
    } else if joint == 39
        && let Some(parent) = c.character().particle_parent()
    {
        emit(
            a,
            route,
            Anchor::JointPose {
                parent,
                joint: 5,
                offset: None,
            },
            true,
            None,
        );
    }
}
pub fn ground(c: &Ctx, factor: f32) {
    let mut p = c.character().position();
    let floor = c.ground_height();
    if !floor.is_finite() || p[1] - floor > 1000. {
        return;
    }
    p[1] = floor;
    ground_at(c, p, factor);
}
pub fn ground_at(c: &Ctx, p: Point, factor: f32) {
    let size = c.character().scale()[0];
    // GU PEL 12 is already scaled by 1.5.
    emit(
        c.actor_address(),
        99,
        Anchor::ScaledWorld {
            position: p,
            angles: [0, c.yaw(), 0],
            scale: factor * size * size / 1.5,
        },
        true,
        None,
    );
}

pub fn attack_fx(c: &Ctx, route: usize) {
    let pose = if route < 10 {
        Anchor::RotatedWorld(c.character().position(), [0, c.yaw(), 0])
    } else {
        let Some(m) = c.character().joint_transform(0) else {
            return;
        };
        let p = particle::transform_offset(&m, [0., 400., 0.]);
        let angles = if route == 12 {
            [0, c.yaw(), 0]
        } else {
            use mhgu_sdk::geometry::Bearing;
            let d = Bearing::between_xz((0., 0.), (m[8], m[10]));
            let pitch = Bearing::between_xz((0., 0.), (-m[9], d.distance)).yaw;
            [pitch.units(), d.yaw.units(), 0]
        };
        Anchor::RotatedWorld(p, angles)
    };
    emit(c.actor_address(), route, pose, true, None);
}
// 81C40F2E: phase continues through other moves, independently of
// the rage and wind-armor state transitions. 28:13 lasts 28 ticks.
#[derive(Default)]
pub struct Rage {
    phase: f32,
    pulse: Option<Pulse>,
}
struct Pulse {
    age: f32,
    mask: u32,
    scale: f32,
    moving: Vec<Puff>,
}
struct Puff {
    token: u32,
    start: f32,
    origin: Point,
    step: Point,
}
impl Rage {
    pub fn advance(&mut self, c: &Ctx, dt: f32, code: Option<u8>) {
        self.phase += dt;
        if self.phase >= 45. {
            while self.phase >= 45. {
                self.phase -= 45.;
            }
            if c.is_enraged()
                && matches!(
                    code,
                    Some(
                        1 | 2
                            | 3
                            | 5
                            | 6
                            | 7
                            | 11
                            | 15
                            | 24
                            | 26
                            | 30
                            | 31
                            | 34
                            | 37
                            | 43
                            | 70
                            | 75
                            | 80..=86 | 89
                    )
                )
                && ready()
            {
                self.pulse = Some(Pulse {
                    age: 0.,
                    mask: unsafe { particle::random_u32() },
                    scale: c.character().scale()[0],
                    moving: Vec::new(),
                });
            }
        }
        if let Some(pulse) = &mut self.pulse {
            let elapsed = if pulse.age == 0. { self.phase } else { dt };
            if elapsed > 0. {
                pulse.advance(c, elapsed)
            }
            if pulse.age >= 28. {
                self.pulse = None;
            }
        }
    }
}
impl Pulse {
    fn advance(&mut self, c: &Ctx, dt: f32) {
        let prev = self.age;
        self.age += dt;
        // 81FBB150: one fixed puff and five staggered ones. Sample
        // joint 39 (GU 5) at each birth, then move in the stored direction.
        for (i, start) in [0., 0., 5., 10., 15., 20.].into_iter().enumerate() {
            if prev >= start + 1.
                || self.age < start + 1.
                || self.age > start + if i == 0 { 20. } else { 8. }
            {
                continue;
            }
            let Some(m) = c.character().joint_transform(5) else {
                continue;
            };
            let origin = particle::transform_offset(&m, [0., 0., 100.]);
            let scale = if i == 0 {
                self.scale
            } else {
                self.scale * (1. - 0.16 * (i - 1) as f32)
            };
            let kind = if i == 0 {
                0
            } else {
                1 + ((self.mask >> i) & 1) as usize
            };
            let roll = unsafe { particle::random_u32() } as u16;
            let token = emit(
                c.actor_address(),
                103 + kind,
                Anchor::ScaledWorld {
                    position: origin,
                    angles: [0, 0, roll],
                    scale,
                },
                false,
                (i != 0).then_some(origin),
            );
            if i != 0 && token != 0 {
                use mhgu_sdk::geometry::Bearing;
                let facing = Bearing::between_xz((0., 0.), (m[8], m[10]));
                let pitch = Bearing::between_xz((0., 0.), (-m[9], facing.distance)).yaw;
                let (sp, cp) =
                    super::Angle::from_units(pitch.units().wrapping_sub(0x1000)).sin_cos();
                let (sy, cy) = facing.yaw.sin_cos();
                let rand = (unsafe { particle::random_u32() } & 1023) as f32 * 0.001;
                let speed = (70. + 20. * rand) * 0.125 * scale;
                self.moving.push(Puff {
                    token,
                    start,
                    origin,
                    step: [sy * cp * speed, -sp * speed, cy * cp * speed],
                });
            }
        }
        self.moving.retain(|p| {
            let age = self.age - p.start;
            if age > 8. {
                return false;
            }
            move_shot(
                c.actor_address(),
                p.token,
                core::array::from_fn(|i| p.origin[i] + p.step[i] * age),
            );
            true
        });
    }
}
pub fn armor(c: &Ctx, kind: usize, p: Point, yaw: u16, scale: f32) {
    let a = c.actor_address();
    let pose = if kind == 0 {
        let Some(parent) = c.character().particle_parent() else {
            return;
        };
        Anchor::JointYaw {
            parent,
            joint: 0,
            offset: None,
            yaw,
        }
    } else {
        Anchor::ScaledWorld {
            position: p,
            angles: [0, yaw, 0],
            scale,
        }
    };
    emit(a, 100 + kind, pose, false, None);
}
