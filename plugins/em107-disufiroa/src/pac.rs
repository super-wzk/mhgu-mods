//! One entry per accepted PAC row and loop. The owning Controller is spawn-local.
use super::*;
use mhfz_sdk::effects::ChildClock;
use mhgu_sdk::{geometry::Bearing, particle::transform_offset};
use particle::Effect;

#[derive(Default)]
pub(super) struct Parents(Vec<Parent>, Vec<Delayed>);

// All units in this group were accepted by GU with their native delay.
// Update only the waiting ones, and never issue a second emission at birth.
struct Delayed {
    row: data::Cue,
    age: f32,
    units: Vec<(u16, Effect)>,
}
impl Delayed {
    fn advance(&mut self, ctx: &MonsterContext<'_>, dt: f32) -> bool {
        let previous = self.age;
        self.age += dt;
        self.units.retain(|(_, fx)| fx.alive());
        if self.units.iter().any(|(at, _)| previous < *at as f32)
            && let Some(p) = sample(ctx, self.row)
        {
            for (at, fx) in &self.units {
                if previous < *at as f32 {
                    fx.move_to(p.position, p.rotation);
                }
            }
        }
        !self.units.is_empty()
    }
}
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
    // 81F4AA96 and 81F48AF8. atan2(-Y, hypot(X,Z)), atan2(X,Z), zero roll.
    let axis = Bearing::between_xz((0., 0.), (m[8], m[10]));
    let pitch = Bearing::between_xz((0., 0.), (-m[9], axis.distance))
        .yaw
        .units();
    Some(Pose {
        position,
        rotation: [pitch, axis.yaw.units(), 0],
    })
}
fn joint(parent: u32, row: data::Cue) -> Anchor {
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
fn world(p: Pose, flags: u16, yaw: u16) -> Anchor {
    if flags & 0x80 != 0 {
        Anchor::RotatedWorld(p.position, p.rotation)
    } else {
        Anchor::World(p.position, yaw)
    }
}

struct Parent {
    row: data::Cue,
    history: bool,
    pose: Pose,
    fx: Option<Effect>,
    ground_wide: Option<Effect>,
    clock: ChildClock,
    age: f32,
    life: f32,
    suspended: bool,
}
impl Parent {
    fn drive(&mut self, ctx: &MonsterContext<'_>, dt: f32, visible: bool) -> bool {
        let (_, route, _, _, flags) = self.row;
        self.age += dt;
        if self.age >= self.life {
            return false;
        }
        if !visible {
            if !self.history {
                return false;
            }
            self.fx = None;
            self.ground_wide = None;
            self.suspended = true;
        } else if self.suspended {
            // Reconstruct only surviving rows. The short burst uses the
            // captured world sample. A persistent crystal reattaches.
            let anchor = if child_tracks(route).is_empty() || flags & 0x88 != 0 {
                world(self.pose, flags, ctx.yaw())
            } else if let Some(owner) = ctx.character().particle_parent() {
                joint(owner, self.row)
            } else {
                return true;
            };
            // The selector starts on the last completed Frontier tick.
            // The parent and ChildClock keep the original unrounded time.
            self.fx = Effect::new(resume_route(route, self.age as u16), anchor);
            self.suspended = false;
        }
        if visible
            && !self.fx.as_ref().is_some_and(Effect::alive)
            && !self.ground_wide.as_ref().is_some_and(Effect::alive)
        {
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
            if let Some(wide) = &self.ground_wide
                && pac_layers(route)
                    .iter()
                    .any(|l| l.2 && self.age - dt < f32::from(l.3))
            {
                wide.move_to(p.position, p.rotation);
            }
        }
        if !tracks.is_empty() {
            let p = self.pose;
            self.clock.advance(dt, tracks, self.life, |track| {
                if !visible {
                    return;
                }
                let point = track.world_position(p.position);
                let anchor = if flags & 0xa0 != 0 {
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
impl Parents {
    pub fn update(
        &mut self,
        ctx: &MonsterContext<'_>,
        clip: u16,
        now: f32,
        playing: bool,
        active: bool,
        dt: f32,
    ) {
        self.1.retain_mut(|group| active && group.advance(ctx, dt));
        let frozen_pose_ended = match clip {
            131 => false,
            143 => playing && now >= 290.,
            _ => true,
        };
        self.0.retain_mut(|p| {
            // 819F85F4 stops reconstructing the frozen pose at 143:290.
            // Apply that boundary to live crystals as well. Their 6000-frame
            // fallback would otherwise carry them through the entire rise.
            // Leave the short flashes and the 300/302 shatter cues alone.
            let crystal = matches!(p.row.1, FX_2000_0 | FX_2000_1 | FX_2000_4);
            if p.history && frozen_pose_ended && (crystal || (p.suspended && active)) {
                return false;
            }
            if p.history && !matches!(clip, 131 | 143) && !child_tracks(p.row.1).is_empty() {
                return false;
            }
            // Keep the return pending across a native blend. A normal 131 -> 143
            // transition retains its live parents and does not resubmit them.
            let visible = active && (!p.suspended || playing);
            p.drive(ctx, dt, visible)
        });
    }
    pub fn spawn(&mut self, ctx: &MonsterContext<'_>, clip: u16, row: data::Cue, active: bool) {
        let (time, route, _, _, flags) = row;
        let history = clip == 131 || (clip == 143 && time < 290);
        if !active && !history {
            return;
        }
        let tracks = child_tracks(route);
        let floor = flags & 0x88 == 8;
        let retained = history || floor || !tracks.is_empty();
        let owner = ctx.character().particle_parent();
        let anchor = if flags & 0x88 == 0 && active {
            let Some(parent) = owner else { return };
            Some(joint(parent, row))
        } else {
            None
        };
        if !retained && flags & 0xa8 == 0 {
            if let Some(a) = anchor {
                unsafe {
                    EFFECTS.emit(route, a);
                }
            }
            return;
        }
        let Some(p) = sample(ctx, row) else { return };
        let a = anchor.unwrap_or_else(|| world(p, flags, ctx.yaw()));
        let layers = pac_layers(route);
        if !retained && route == FX_1078_14 && flags == 0x21 {
            // PAC 998. FAN_BASE aliases each of the 33 original selectors.
            let mut delayed = Delayed {
                row,
                age: 0.,
                units: Vec::new(),
            };
            for &(lo, hi, wide, delay, _) in layers {
                let anchor = if wide {
                    Anchor::RotatedWorld(p.position, p.rotation)
                } else {
                    a
                };
                for layer in lo..hi {
                    let single = FAN_BASE + usize::from(layer);
                    if wide && delay != 0 {
                        if let Some(fx) = Effect::new(single, anchor) {
                            delayed.units.push((delay, fx));
                        }
                    } else {
                        unsafe {
                            EFFECTS.emit(single, anchor);
                        }
                    }
                }
            }
            if !delayed.units.is_empty() {
                self.1.push(delayed);
            }
            return;
        }
        if !retained {
            if flags & 0x20 != 0 && flags & 0x80 == 0 {
                // Expansion can exceed 32 layers. Only wide definitions get
                // this world rotation, narrow layers keep the native joint.
                unsafe {
                    EFFECTS.emit_with_anchors(route, |layer| {
                        if layers
                            .iter()
                            .any(|&(lo, hi, wide, _, _)| wide && (lo..hi).contains(&(layer as u16)))
                        {
                            Anchor::RotatedWorld(p.position, p.rotation)
                        } else {
                            a
                        }
                    });
                }
            } else {
                unsafe {
                    EFFECTS.emit(route, a);
                }
            }
            return;
        }
        let life = layers
            .iter()
            .map(|&(_, _, _, delay, life)| f32::from(delay) + f32::from(life))
            .chain(tracks.iter().map(|t| (t.delay + t.life) as f32))
            .fold(0., f32::max);
        // Four 0x29 parents have mixed short and wide ground layers.
        // The same sampled point drives both masks, each layer spawns once.
        let (fx, ground_wide) = if !active {
            (None, None)
        } else if floor && flags & 0x20 != 0 && EFFECTS.layer_count(route).is_some_and(|n| n <= 32)
        {
            let wide = layers
                .iter()
                .filter(|r| r.2)
                .flat_map(|r| r.0..r.1)
                .fold(0u32, |mask, i| mask | (1 << i));
            (
                Effect::follow(route, a, !wide),
                Effect::follow(route, Anchor::RotatedWorld(p.position, p.rotation), wide),
            )
        } else {
            (Effect::new(route, a), None)
        };
        let mut parent = Parent {
            row,
            history,
            pose: p,
            fx,
            ground_wide,
            age: 0.,
            life,
            suspended: !active,
            clock: Default::default(),
        };
        if parent.drive(ctx, 0., active) {
            self.0.push(parent);
        }
    }
}
