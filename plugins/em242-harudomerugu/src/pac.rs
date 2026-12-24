//! em242 PAC effects. Local adaptation of the release-tracked pose sampler.
use alloc::vec::Vec;
use mhfz_sdk::effects::ChildClock;
use mhgu_sdk::{
    geometry::Bearing,
    monster::context::MonsterContext,
    particle::{Anchor, transform_offset},
};

use crate::{

    particle::Effect,
    port::{EFFECTS, child_tracks},
};

#[derive(Clone, Copy)]
struct Pose {
    position: [f32; 3],
    rotation: [u16; 3],
}

fn sample(ctx: &MonsterContext<'_>, row: (u16,usize,i16,[f32;3],u16)) -> Option<Pose> {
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

fn joint_anchor(parent: u32, row: (u16,usize,i16,[f32;3],u16)) -> Anchor {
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
    // 81F4A8D2: C0 cases are snapshots. 80 uses joint pitch/yaw;
    // 40 supplies a zero rotation, including the 48 floor hits.
    if flags & 0x80 != 0 {
        Anchor::RotatedWorld(p.position, p.rotation)
    } else {
        Anchor::World(p.position, if flags&0x40!=0 {0}else{yaw})
    }
}

struct Parent {
    row: (u16,usize,i16,[f32;3],u16),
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
        if flags & 0xc0 == 0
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
pub struct Parents(Vec<Parent>, Vec<FloorSilver>);

// PAC 150/156 flags 8. Three identical waves, sampled on 0/8/16.
// After birth 81F4D5BC only moves particles for bit 2. Sharing the
// moving tail's unit dragged the earlier waves to the last sample.
struct FloorSilver {
    row:(u16,usize,i16,[f32;3],u16), age:f32, next:u8
}
impl FloorSilver {
    fn advance(&mut self,ctx:&MonsterContext<'_>,dt:f32)->bool{
        self.age+=dt;
        while self.next<3 && self.age>=self.next as f32*8. {
            let ago=self.age-self.next as f32*8.;
            self.next+=1;
            if ago<22. && let Some(p)=sample(ctx,self.row) {
                unsafe { FLOOR_SILVER.emit(0,Anchor::World(p.position,ctx.yaw())); }
            }
        }
        self.next<3
    }
}

impl Parents {
    pub fn clear(&mut self) {
        self.0.clear();self.1.clear();
    }

    pub fn update(&mut self, ctx: &MonsterContext<'_>, active: bool, dt: f32) {
        self.0.retain_mut(|p| p.drive(ctx, dt, active));
        self.1.retain_mut(|s| active && s.advance(ctx,dt));
    }

    pub fn spawn(&mut self, ctx: &MonsterContext<'_>, row: (u16,usize,i16,[f32;3],u16), active: bool, elapsed:f32) {
        if !active {
            return;
        }
        let (_, route, _, _, flags) = row;
        if flags==8 && route==crate::port::FX_1170_21 {
            let mut waves=FloorSilver{row,age:0.,next:0};
            if waves.advance(ctx,elapsed){self.1.push(waves);}
            return;
        }
        let tracks = child_tracks(route);
        // 81F482A4 may sample delayed layers again; only 81F4D5BC
        // flag 2 repositions particles after birth. Bit 8 chooses floor Y.
        let floor = flags & 0xc8 == 8;
        let retained = floor || flags & 2 != 0 || !tracks.is_empty();
        let owner = ctx.character().particle_parent();
        let anchor = if flags & 0xc8 == 0 && flags & 2 != 0 {
            let Some(parent) = owner else { return };
            Some(joint_anchor(parent, row))
        } else {
            None
        };
        // 81F4A8D2 emits even with flags=0. Sample at birth. The delayed
        // wide m27 layer reads J53 again, without inheriting later movement.
        if flags==0 && route==crate::port::FX_1172_8 && let Some(parent)=owner {
            let Some(p)=sample(ctx,row) else {return;};
            unsafe {
                EFFECTS.emit_with_anchors(route,|i|if i==2 {joint_anchor(parent,row)}
                    else {world_anchor(p,0,ctx.yaw())});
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
        // Motion events are a separate table from the code-spawned long-lived shells.
        // Floor-only particles retire via their actual release callback.
        let max_life = tracks.iter().map(|t| t.delay.saturating_add(t.life) as f32)
            .reduce(f32::max).unwrap_or(f32::INFINITY);
        let fx = Effect::new(route, a);
        let mut parent=Parent {
            row,
            pose: p,
            fx,
            clock: ChildClock::default(),
            age: 0.0,
            life: max_life,
        };
        if parent.drive(ctx, elapsed, active) { self.0.push(parent); }
    }
}

static FLOOR_SILVER:mhgu_sdk::particle::Bank=mhgu_sdk::particle::Bank::new(c"effect\\frontier_em242_00\\particles",&[233, 2, 33, 0]);
