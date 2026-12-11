//! FZ 81D5C4E8 clip callbacks, plus the action-entry shells for clips 17 and 54.
use crate::port::*;
use mhgu_sdk::{
    geometry::Angle,
    monster::{context::MonsterContext, world::WorldAttack},
    weapon::style::{particle::Anchor, sound::random_u32},
};

pub struct GroundBolt {
    contact: Option<u32>,
    row: u16,
    start: [f32; 3],
    position: [f32; 3],
    yaw: Angle,
    age: f32,
    steps: u16,
    arc_16: bool,
    arc_yaw: u16,
}

pub(super) fn attack_arc(ctx: &MonsterContext<'_>, clip: u16, frames: f32) {
    let sample = ctx.motion_sample();
    let (period, pairs) = match clip {
        119 => (8., 1),
        120 if sample < 46. => (8., 1),
        122 if (164.0..218.0).contains(&sample) => (2., 2),
        _ => return,
    };
    if !ctx.in_active_area()
        || ctx.entering_action()
        || crate::with_state(ctx, |s| s.body_clock % period >= frames)
    {
        return;
    }
    let Some(parent) = (unsafe { mhgu_sdk::weapon::style::particle::parent(ctx.actor_address()) })
    else {
        return;
    };
    let arcs = [
        FX_COMMON_ARC_13,
        FX_COMMON_ARC_14,
        FX_COMMON_ARC_15,
        FX_COMMON_ARC_16,
        FX_COMMON_ARC_17,
    ];
    for _ in 0..pairs {
        // 81D5F9F2 draws two independent groups. The other two call sites use group 4.
        let group = if clip == 122 {
            (unsafe { random_u32() }) as usize % FX_JOINT_GROUPS.len()
        } else {
            4
        };
        let mut points = FX_JOINT_GROUPS[group];
        if group == 3 && ctx.tail_detached() {
            points = &points
                [..points.partition_point(|&(joint, _)| !matches!(joint, JOINT_59 | JOINT_60))];
        }
        if points.is_empty() {
            continue;
        }
        let (joint, offset) = points[unsafe { random_u32() } as usize % points.len()];
        let offset = Some(offset);
        unsafe {
            EFFECTS.emit(
                arcs[random_u32() as usize % arcs.len()],
                Anchor::JointAngles {
                    parent,
                    joint,
                    offset,
                    angles: core::array::from_fn(|_| ((random_u32() % 360) * 65536 / 360) as u16),
                },
            );
            EFFECTS.emit(
                FX_COMMON_ARC_GLOW,
                Anchor::JointPose {
                    parent,
                    joint,
                    offset,
                },
            );
        }
    }
}

impl GroundBolt {
    pub fn update(&mut self, ctx: &mut MonsterContext<'_>, frames: f32) -> bool {
        if !ctx.locally_owned() {
            self.contact = None;
        }
        self.age += frames;
        let wide = self.row == ATTACK_SHELL_58.0;
        // Row 58 advances the shell's byte counter twice per update. At 201
        // it retires the shell before the next draw (81E5B48A / 81E5B81C).
        let limit = if wide { 100 } else { 21 };
        let (sin, cos) = self.yaw.sin_cos();
        let mut live = true;
        while self.age >= 2. * f32::from(self.steps) {
            let tick = self.steps;
            if tick == limit {
                live = false;
                break;
            }
            let (x, z) = if wide {
                (0., 125. * f32::from(tick + 1))
            } else {
                // 81E5A476 uses 8276AC34/8276AC84 and divides successive
                // offsets by their tick difference. These are those endpoints.
                let t = f32::from(tick);
                let (x, z) = if tick <= 3 {
                    (0., 500. * t / 3.)
                } else if tick <= 8 {
                    let fraction = (t - 3.) / 5.;
                    (500. * fraction, 500. - 200. * fraction)
                } else {
                    let fraction = (t - 8.) / 12.;
                    (500. + 500. * fraction, 300. + 1500. * fraction)
                };
                let mirror = if self.row == ATTACK_SHELL_5.0 || self.row == ATTACK_SHELL_7.0 {
                    -1.
                } else {
                    1.
                };
                (mirror * x, z)
            };
            let mut position = [
                self.start[0] + x * cos + z * sin,
                self.position[1],
                self.start[2] + z * cos - x * sin,
            ];
            let probe = [position[0], position[1] + 500., position[2]];
            let Some(floor) = ctx.floor_at(probe) else {
                live = false;
                break;
            };
            if tick != 0 && (floor - self.position[1]).abs() > if wide { 300. } else { 100. } {
                live = false;
                break;
            }
            position[1] = floor;
            let trail_position = if wide { position } else { self.position };
            self.position = position;
            self.steps += 1;
            if ctx.in_active_area() {
                let jitter = if wide { 100 } else { 400 };
                let random = || (unsafe { random_u32() } % jitter) as f32 - jitter as f32 * 0.5;
                let (dx, dz) = (random(), random());
                let trail = [
                    trail_position[0] + dx,
                    trail_position[1],
                    trail_position[2] + dz,
                ];
                let scale = if wide { 0.5 } else { 1. };
                let mist = [FX_COMMON_13, FX_COMMON_14, FX_COMMON_15]
                    [unsafe { random_u32() } as usize % 3];
                unsafe {
                    for (route, yaw) in [(FX_COMMON_2, 0), (mist, random_u32() as u16)] {
                        EFFECTS.emit(
                            route,
                            Anchor::ScaledWorld {
                                position: trail,
                                angles: [0, yaw, 0],
                                scale,
                            },
                        );
                    }
                }
                let (counter, mesh_interval) = if wide { (tick * 2 + 1, 3) } else { (tick, 6) };
                if counter.is_multiple_of(mesh_interval) {
                    self.arc_16 = unsafe { random_u32() } & 1 != 0;
                }
                if !wide && tick.is_multiple_of(6) {
                    self.arc_yaw = unsafe { random_u32() } as u16;
                }
                if self.age < 2. * f32::from(self.steps) {
                    let visual = [position[0] + dx, floor, position[2] + dz];
                    let arcs = if self.arc_16 {
                        FX_COMMON_BOLT_ARC_16
                    } else {
                        FX_COMMON_BOLT_ARC_17
                    };
                    let arc = arcs[usize::from((counter + 1) % 6)];
                    unsafe {
                        EFFECTS.emit(FX_COMMON_BOLT_CORE, Anchor::World(visual, 0));
                        EFFECTS.emit(FX_COMMON_BOLT_GLOW, Anchor::World(visual, 0));
                        EFFECTS.emit(arc, Anchor::World(visual, self.arc_yaw));
                    }
                }
                if wide && tick % 15 == 0 {
                    crate::BASE.play_monster_at(
                        ctx,
                        63 + (unsafe { random_u32() } & 3) as u8,
                        position,
                    );
                }
            }
        }
        if let Some(id) = self.contact {
            if live {
                ctx.sustain_world_attack(id, self.position);
            } else {
                ctx.cancel_world_attack(id);
            }
        }
        live
    }
}

pub const fn markers(clip: u16) -> &'static [u32] {
    match clip {
        17 => &[0],
        22 => &[50],
        54 => &[0],
        55 => &[126],
        105 => &[106],
        110 => &[70],
        112 => &[82],
        114 => &[72, 80, 86],
        115 => &[72, 76],
        116 => &[60],
        118 => &[30],
        120 => &[46],
        123 => &[138],
        124 => &[70],
        128 => &[94, 180],
        129 => &[132, 166],
        130 => &[108],
        136 => &[88],
        137 => &[132],
        138 => &[80, 130],
        140 => &[66],
        141 => &[70],
        143 => &[46],
        158 => &[68],
        165 => &[184],
        166 => &[74, 270, 290],
        167 => &[108, 110, 270],
        168 => &[
            92, 112, 116, 210, 230, 260, 262, 264, 266, 268, 280, 282, 284, 286, 288, 300, 302,
            304, 306, 308,
        ],
        _ => &[],
    }
}

pub fn tick(ctx: &mut MonsterContext<'_>, clip: u16, stamp: u32, frame: f32) {
    let elapsed = (frame - stamp as f32).max(0.);
    match (clip, stamp) {
        (17, 0) => {
            ctx.spawn_attached_attack(ATTACK_SHELL_47.0, elapsed);
        }
        (22, 50) => {
            world(ctx, ATTACK_SHELL_54.0, -1, 0.0, 0, elapsed);
        }
        (54, 0) => {
            world(ctx, ATTACK_SHELL_77.0, -1, 0.0, 0, elapsed);
        }
        (55, 126) => {
            ctx.spawn_attached_attack(ATTACK_SHELL_21.0, elapsed);
        }
        (105, 106) => {
            ctx.spawn_attached_attack(ATTACK_SHELL_22.0, elapsed);
        }
        (110, 70) => crate::ball::Ball::launch(ctx, elapsed),
        (112, 82) => {
            ctx.spawn_attached_attack(ATTACK_SHELL_38.0, elapsed);
            ctx.spawn_attached_attack(ATTACK_SHELL_53.0, elapsed);
        }
        (114, 72) => {
            world(ctx, ATTACK_SHELL_55.0, -1, 0.0, 0, elapsed);
        }
        (114, 80) => {
            ctx.spawn_attached_attack(ATTACK_SHELL_42.0, elapsed);
        }
        (114, 86) => {
            world(ctx, ATTACK_SHELL_4.0, JOINT_23, 0.0, 0, elapsed);
            world(ctx, ATTACK_SHELL_5.0, JOINT_23, 0.0, 0, elapsed);
        }
        (115, 72) => {
            ctx.spawn_attached_attack(ATTACK_SHELL_44.0, elapsed);
            world(ctx, ATTACK_SHELL_55.0, -1, 0.0, 0, elapsed);
        }
        (115, 76) => {
            world(ctx, ATTACK_SHELL_6.0, JOINT_60, 500.0, 0, elapsed);
            world(ctx, ATTACK_SHELL_7.0, JOINT_60, 500.0, 0, elapsed);
        }
        (116, 60) => {
            ctx.spawn_attached_attack(ATTACK_SHELL_29.0, elapsed);
        }
        (118, 30) => {
            ctx.spawn_attached_attack(ATTACK_SHELL_30.0, elapsed);
        }
        (120, 46) => {
            ctx.spawn_attached_attack(ATTACK_SHELL_31.0, elapsed);
        }
        (123, 138) => {
            ctx.spawn_attached_attack(ATTACK_SHELL_60.0, elapsed);
            world(ctx, ATTACK_SHELL_67.0, -1, 0.0, 0, elapsed);
        }
        (124, 70) => {
            ctx.spawn_attached_attack(ATTACK_SHELL_61.0, elapsed);
        }
        (128, 94) => {
            ctx.spawn_attached_attack(ATTACK_SHELL_62.0, elapsed);
        }
        (128, 180) => {
            ctx.spawn_attached_attack(ATTACK_SHELL_63.0, elapsed);
        }
        (129, 132) => {
            ctx.spawn_attached_attack(ATTACK_SHELL_59.0, elapsed);
        }
        (129, 166) => {
            world(ctx, ATTACK_SHELL_58.0, JOINT_13, 0.0, 32768, elapsed);
            world(ctx, ATTACK_SHELL_58.0, JOINT_13, 0.0, 23666, elapsed);
            world(ctx, ATTACK_SHELL_58.0, JOINT_13, 0.0, 41870, elapsed);
            world(ctx, ATTACK_SHELL_58.0, JOINT_13, 0.0, 0, elapsed);
            world(ctx, ATTACK_SHELL_58.0, JOINT_13, 0.0, 9102, elapsed);
            world(ctx, ATTACK_SHELL_58.0, JOINT_13, 0.0, 56435, elapsed);
        }
        (130, 108) => {
            ctx.spawn_attached_attack(ATTACK_SHELL_72.0, elapsed);
        }
        (136, 88) => {
            world(ctx, ATTACK_SHELL_58.0, JOINT_13, 100.0, 50973, elapsed);
            world(ctx, ATTACK_SHELL_58.0, JOINT_13, 100.0, 56435, elapsed);
            world(ctx, ATTACK_SHELL_58.0, JOINT_13, 100.0, 60076, elapsed);
            world(ctx, ATTACK_SHELL_58.0, JOINT_23, 100.0, 14564, elapsed);
            world(ctx, ATTACK_SHELL_58.0, JOINT_23, 100.0, 9102, elapsed);
            world(ctx, ATTACK_SHELL_58.0, JOINT_23, 100.0, 5461, elapsed);
        }
        (137, 132) => {
            ctx.spawn_attached_attack(ATTACK_SHELL_74.0, elapsed);
        }
        (138, 80) => {
            ctx.spawn_attached_attack(ATTACK_SHELL_75.0, elapsed);
        }
        (138, 130) => {
            ctx.spawn_attached_attack(ATTACK_SHELL_76.0, elapsed);
        }
        (140, 66) => {
            world(ctx, ATTACK_SHELL_28.0, -1, 0.0, 0, elapsed);
            world(ctx, ATTACK_SHELL_57.0, -1, 0.0, 0, elapsed);
        }
        (141, 70) => {
            ctx.spawn_attached_attack(ATTACK_SHELL_24.0, elapsed);
        }
        (143, 46) => {
            ctx.spawn_attached_attack(ATTACK_SHELL_26.0, elapsed);
        }
        (158, 68) => {
            ctx.spawn_attached_attack(ATTACK_SHELL_35.0, elapsed);
        }
        (165, 184) => {
            world(ctx, ATTACK_SHELL_84.0, -1, 0.0, 0, elapsed);
        }
        (166, 74) => {
            ctx.spawn_attached_attack(ATTACK_SHELL_78.0, elapsed);
        }
        (166, 270) => {
            ctx.spawn_attached_attack(ATTACK_SHELL_80.0, elapsed);
        }
        (166, 290) => {
            world(ctx, ATTACK_SHELL_79.0, -1, 0.0, 0, elapsed);
        }
        (167, 108) => {
            ctx.spawn_attached_attack(ATTACK_SHELL_81.0, elapsed);
            ctx.spawn_attached_attack(ATTACK_SHELL_85.0, elapsed);
        }
        (167, 110) => {
            ctx.spawn_attached_attack(ATTACK_SHELL_78.0, elapsed);
        }
        (167, 270) => {
            ctx.spawn_attached_attack(ATTACK_SHELL_82.0, elapsed);
            ctx.spawn_attached_attack(ATTACK_SHELL_86.0, elapsed);
        }
        (168, 92 | 112) if ctx.in_active_area() => {
            for joint in [JOINT_12, JOINT_22] {
                if let Some(position) = ctx.joint_position(joint as u16) {
                    storm_dust(ctx, at_floor(ctx, position));
                }
            }
        }
        (168, 116) => {
            if let (Some(left), Some(right)) = (
                ctx.joint_position(JOINT_12 as u16),
                ctx.joint_position(JOINT_22 as u16),
            ) {
                let center = core::array::from_fn(|i| (left[i] + right[i]) * 0.5);
                let position = at_floor(ctx, center);
                let contact = ctx.spawn_world_attack(&WorldAttack {
                    row: ATTACK_STORM_COLUMN.0,
                    position,
                    yaw: ctx.yaw(),
                    scale: 1.,
                    delay: 0.,
                    elapsed,
                    damage_flags: 0,
                });
                crate::with_state(ctx, |s| s.storm_column = contact);
                if ctx.in_active_area() {
                    unsafe { EFFECTS.emit(FX_164_10, Anchor::World(position, ctx.yaw())) };
                }
            }
        }
        (168, 210) => {
            if let Some(position) = ctx.joint_position(JOINT_51 as u16) {
                let awake = crate::with_state(ctx, |s| s.awake);
                let (row, route, end) = if awake {
                    (ATTACK_STORM_HEAD_AWAKE.0, FX_164_20, 246.)
                } else {
                    (ATTACK_STORM_HEAD.0, FX_164_14, 250.)
                };
                let contact = ctx.spawn_world_attack(&WorldAttack {
                    row,
                    position,
                    yaw: ctx.yaw(),
                    scale: 1.,
                    delay: 0.,
                    elapsed,
                    damage_flags: 0,
                });
                crate::with_state(ctx, |s| s.storm_head = contact.map(|id| (id, end)));
                if ctx.in_active_area() {
                    unsafe { EFFECTS.emit(route, Anchor::World(position, ctx.yaw())) };
                }
            }
        }
        (168, 230) => {
            if let Some(contact) = crate::with_state(ctx, |s| s.storm_column.take()) {
                ctx.cancel_world_attack(contact);
            }
        }
        (168, 260..=308) => {
            if stamp == 280 {
                ctx.spawn_world_attack(&WorldAttack {
                    row: ATTACK_STORM_LANE.0,
                    position: ctx.simulation_position(),
                    yaw: ctx.yaw(),
                    scale: 1.,
                    delay: 0.,
                    elapsed,
                    damage_flags: 0,
                });
            }
            if !ctx.in_active_area() {
                return;
            }
            let distance = 1000. + ((stamp - 260) % 20 / 2) as f32 * 700.;
            let mut position = at_floor(ctx, ctx.world_offset([0., 0., distance]));
            position[1] += 2000.;
            unsafe { EFFECTS.emit(FX_164_12, Anchor::World(position, ctx.yaw())) };
        }
        _ => {}
    }
}

pub(super) fn at_floor(ctx: &MonsterContext<'_>, mut position: [f32; 3]) -> [f32; 3] {
    if let Some(y) = ctx.floor_at([position[0], position[1] + 500., position[2]]) {
        position[1] = y;
    }
    position
}

fn storm_dust(ctx: &MonsterContext<'_>, position: [f32; 3]) {
    for _ in 0..10 {
        let roll = || unsafe { random_u32() };
        let scale = 3. * (1. + (roll() & 0x3ff) as f32 * 0.001);
        unsafe {
            EFFECTS.emit(
                FX_COMMON_73,
                Anchor::ScaledWorld {
                    position,
                    scale,
                    angles: [
                        roll() as u16,
                        ctx.yaw().wrapping_add(roll() as u16),
                        roll() as u16,
                    ],
                },
            );
        }
    }
}

fn world(ctx: &mut MonsterContext<'_>, row: u16, joint: i16, height: f32, yaw: u16, elapsed: f32) {
    let mut position = u16::try_from(joint)
        .ok()
        .and_then(|joint| ctx.joint_position(joint))
        .unwrap_or_else(|| ctx.simulation_position());
    position[1] += height;
    let heading = Angle::from_units(ctx.yaw()).offset(i32::from(yaw));
    let travel = if row == ATTACK_SHELL_4.0 || row == ATTACK_SHELL_5.0 {
        Some(heading.offset(-16384))
    } else if row == ATTACK_SHELL_6.0 || row == ATTACK_SHELL_7.0 {
        Some(heading.offset(32768))
    } else if row == ATTACK_SHELL_58.0 {
        Some(heading)
    } else {
        None
    };
    let contact = ctx.spawn_world_attack(&WorldAttack {
        row,
        yaw: heading.units(),
        position,
        scale: 1.1,
        delay: 0.,
        elapsed: if travel.is_some() { 0. } else { elapsed },
        damage_flags: 0,
    });
    if let Some(yaw) = travel
        && ctx.in_active_area()
    {
        let mut bolt = GroundBolt {
            contact,
            row,
            start: position,
            position,
            yaw,
            age: 0.,
            steps: 0,
            arc_16: false,
            arc_yaw: 0,
        };
        if bolt.update(ctx, elapsed) {
            crate::with_state(ctx, |s| s.ground_bolts.push(bolt));
        }
    }
}
