//! Faithful PAC MFX parent/child particle emitter for Guanzorumu (`em240_00`).
//! Uses `particle::Effect` release-tracked handles so clearing or expiring a parent
//! stops any long-lived EFL layers (`life >= 6464`) immediately.

use alloc::vec::Vec;
use mhfz_sdk::effects::ChildClock;
use mhgu_sdk::{
    geometry::Bearing,
    monster::context::MonsterContext,
    particle::{Anchor, transform_offset},
};

use crate::{
    data,
    particle::Effect,
    port::{EFFECTS, child_tracks},
};

#[derive(Clone, Copy)]
struct Pose {
    position: [f32; 3],
    rotation: [u16; 3],
}

fn sample(ctx: &MonsterContext<'_>, row: data::Cue) -> Option<Pose> {
    let (_, _, bone, d, flags) = row;
    let m = ctx.character().joint_transform(bone as u16)?;
    let mut position = if flags & 1 != 0 {
        transform_offset(&m, d)
    } else {
        core::array::from_fn(|i| m[12 + i] + d[i])
    };
    if flags & 8 != 0
        && let Some(y) = ctx.character().floor_at(position)
    {
        position[1] = y;
    }
    let axis = Bearing::between_xz((0.0, 0.0), (m[8], m[10]));
    let pitch = Bearing::between_xz((0.0, 0.0), (-m[9], axis.distance))
        .yaw
        .units();
    Some(Pose {
        position,
        rotation: [pitch, axis.yaw.units(), 0],
    })
}

fn joint_anchor(parent: u32, row: data::Cue) -> Anchor {
    let (_, _, joint, offset, flags) = row;
    if flags & 1 != 0 {
        Anchor::JointPose {
            parent,
            joint,
            offset: Some(offset),
        }
    } else {
        Anchor::Joint {
            parent,
            joint,
            offset: Some(offset),
        }
    }
}

fn world_anchor(p: Pose, flags: u16, yaw: u16) -> Anchor {
    if flags & 0x80 != 0 {
        Anchor::RotatedWorld(p.position, p.rotation)
    } else {
        Anchor::World(p.position, yaw)
    }
}

struct Parent {
    row: data::Cue,
    pose: Pose,
    fx: Option<Effect>,
    clock: ChildClock,
    age: f32,
    life: f32,
}

impl Parent {
    fn drive(&mut self, ctx: &MonsterContext<'_>, dt: f32, visible: bool) -> bool {
        let (_, route, _, _, flags) = self.row;
        self.age += dt;
        if self.age >= self.life || !visible {
            return false;
        }
        if !self.fx.as_ref().is_some_and(Effect::alive) && child_tracks(route).is_empty() {
            return false;
        }
        let tracks = child_tracks(route);
        if flags & 0x80 == 0
            && (flags & 8 != 0 || !tracks.is_empty())
            && let Some(p) = sample(ctx, self.row)
        {
            self.pose = p;
            if flags & 8 != 0
                && let Some(fx) = &self.fx
            {
                fx.move_to(p.position, [0, ctx.yaw(), 0]);
            }
        }
        if !tracks.is_empty() {
            let p = self.pose;
            self.clock.advance(dt, tracks, self.life, |track| {
                if crate::shot::is_red_crack_route(track.route) {
                    return;
                }
                let point = track.world_position(p.position);
                let anchor = if flags & 0xA0 != 0 {
                    Anchor::RotatedWorld(point, p.rotation)
                } else {
                    Anchor::World(point, ctx.yaw())
                };
                unsafe {
                    EFFECTS.emit(track.route, anchor);
                }
            });
        }
        true
    }
}

#[derive(Default)]
pub struct Parents(Vec<Parent>);

impl Parents {
    pub fn clear(&mut self) {
        self.0.clear();
    }

    pub fn update(&mut self, ctx: &MonsterContext<'_>, active: bool, dt: f32) {
        self.0.retain_mut(|p| p.drive(ctx, dt, active));
    }

    pub fn spawn(&mut self, ctx: &MonsterContext<'_>, row: data::Cue, active: bool) {
        if !active {
            return;
        }
        let (_, route, _, _, flags) = row;
        // Block all red ground-crack decals (`t1` / `t32776` / Extreme `FX_1286_*` / `FX_463_*`).
        if crate::shot::is_red_crack_route(route) {
            return;
        }
        let tracks = child_tracks(route);
        let floor = flags & 0x88 == 8;
        let retained = floor || !tracks.is_empty();
        let owner = ctx.character().particle_parent();
        let anchor = if flags & 0x88 == 0 {
            let Some(parent) = owner else { return };
            Some(joint_anchor(parent, row))
        } else {
            None
        };
        if !retained && flags & 0xA8 == 0 {
            if let Some(a) = anchor {
                unsafe {
                    EFFECTS.emit(route, a);
                }
            }
            return;
        }
        let Some(p) = sample(ctx, row) else { return };
        let a = anchor.unwrap_or_else(|| world_anchor(p, flags, ctx.yaw()));
        if !retained {
            unsafe {
                EFFECTS.emit(route, a);
            }
            return;
        }
        if self.0.len() >= 24 {
            self.0.remove(0);
        }
        // Cap parent life to 180 frames (~3s) so 6464-frame looping tracks never linger across moves.
        let max_life = tracks
            .iter()
            .map(|t| ((t.delay as f32) + (t.life as f32)).min(180.0))
            .fold(90.0f32, f32::max);
        let fx = Effect::new(route, a);
        self.0.push(Parent {
            row,
            pose: p,
            fx,
            clock: ChildClock::default(),
            age: 0.0,
            life: max_life,
        });
    }
}
