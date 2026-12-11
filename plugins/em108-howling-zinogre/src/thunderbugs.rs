//! Vita family 146 shell 7. The ball and its children have separate clocks.
use super::{ACTORS, OwnedEffect, fx, port, state};
use alloc::vec::Vec;
use mhgu_sdk::monster::world::WorldAttack;
use mhgu_sdk::{
    geometry::Angle, monster::context::MonsterContext, weapon::style::particle::Anchor,
};

impl port::ChildEmitter {
    pub(crate) fn pulse(self, age: f32) -> Option<u32> {
        let elapsed = age - self.delay as f32;
        (elapsed >= 0. && elapsed < self.life as f32).then(|| elapsed as u32 / self.interval)
    }
}

#[derive(Default)]
pub(super) struct Swarm {
    shots: Vec<Shot>,
    clouds: Vec<Cloud>,
}

struct Shot {
    core: OwnedEffect,
    children: OwnedEffect,
    contact: Option<u32>,
    swept: bool,
    position: [f32; 3],
    heading: u16,
    horizontal_step: [f32; 2],
    vertical: f32,
    turn: i16,
    turn_basis: [f32; 2],
    ticks_left: u16,
    ticks: u16,
    remainder: f32,
}

impl Shot {
    fn advance(&mut self, ctx: &MonsterContext<'_>, delta: f32) -> bool {
        self.remainder += delta;
        while self.remainder >= 2. {
            if self.ticks_left == 0
                || ctx
                    .floor_at(self.position)
                    .is_some_and(|y| self.position[1] < y)
            {
                return false;
            }
            self.remainder -= 2.;
            self.ticks_left -= 1;
            self.ticks += 1;
            // 81E18C98 rotates the initial velocity. 81E19708 rotates it again
            // by the SDT row-7 turn before 8183EBA8 integrates each tick.
            self.heading = self.heading.wrapping_add_signed(self.turn);
            let [sin, cos] = self.turn_basis;
            let [x, z] = self.horizontal_step;
            self.horizontal_step = [x * cos + z * sin, z * cos - x * sin];
            self.position[0] += self.horizontal_step[0];
            self.position[1] += self.vertical;
            self.position[2] += self.horizontal_step[1];
            if self.swept
                && let Some(id) = self.contact
            {
                if !ctx.sustain_world_attack_swept(id, self.position) {
                    ctx.sustain_world_attack(id, self.position);
                }
            }
        }
        self.ticks_left > 0
    }
}

struct Cloud {
    center: [f32; 3],
    age: f32,
}

pub(crate) fn update(ctx: &mut MonsterContext<'_>) {
    // Read the old area before state() replaces it. Use no engine calls while
    // the actor-state lock is held, including the effect release callback.
    let Some(slot) = ctx.roster_slot() else {
        return;
    };
    let Some((mut bugs, area)) = ACTORS.with(|actors| {
        let actor = actors[slot].as_mut()?;
        (actor.actor == ctx.actor_address()).then(|| (core::mem::take(&mut actor.bugs), actor.area))
    }) else {
        return;
    };
    if bugs.shots.is_empty() && bugs.clouds.is_empty() {
        return;
    }
    // 81E1854A creates shells with mode 8. 81EC71DA only checks the
    // owner's action or clip on mode bits 2 and 4 respectively.
    if ctx.health().0 == 0 || ctx.area() != area {
        for shot in bugs.shots {
            if let Some(id) = shot.contact {
                ctx.cancel_world_attack(id);
            }
        }
        return;
    }
    let delta = mhgu_sdk::combat::collision::scene_frames();
    bugs.shots.retain_mut(|shot| {
        let before = shot.ticks;
        if !shot.advance(ctx, delta) {
            if let Some(id) = shot.contact {
                ctx.cancel_world_attack(id);
            }
            return false;
        }
        if !ctx.in_active_area() {
            shot.core = OwnedEffect::default();
            shot.children = OwnedEffect::default();
        } else if shot.ticks != before {
            // Vita 81E1978E turns the shell that owns the 1230:3 effect and its attached 1230:4 child.
            shot.core.move_to(shot.position, Some(shot.heading));
            shot.children.move_to(shot.position, Some(shot.heading));
        }
        if shot.ticks != before
            && let Some(id) = shot.contact
            && !shot.swept
        {
            ctx.sustain_world_attack(id, shot.position);
        }
        true
    });
    bugs.clouds.retain_mut(|cloud| {
        let before = cloud.age;
        cloud.age += delta;
        // 1231:30, short definition 36, child track 14. Its own mesh is transparent.
        if cloud.age >= (port::CHILD_1231_30.delay + port::CHILD_1231_30.life) as f32 {
            return false;
        }
        if port::CHILD_1231_30.pulse(cloud.age) != port::CHILD_1231_30.pulse(before) {
            fx(ctx, port::CHILD_1231_30.route, cloud.center, 1.);
        }
        true
    });
    state(ctx, |s| s.bugs = bugs);
}

pub(super) const fn marked(frame: u32) -> bool {
    matches!(frame, 0 | 26 | 60 | 64 | 72 | 88)
        || (frame >= 60 && frame <= 90 && (frame - 60) % port::PARAM_BUG_193_INTERVAL as u32 == 0)
}

pub(super) fn marker(ctx: &mut MonsterContext<'_>, clip: u16, frame: u32, late: f32) {
    if ctx.health().0 == 0 || !late.is_finite() || late < 0. {
        return;
    }
    // 81B3A0A2, 81B44518 and 81B44BB4 cache a heading in +86.
    // 193 reads the actor's current heading for each pair.
    if matches!((clip, frame), (151, 0) | (156, 60) | (164, 26)) {
        state(ctx, |s| s.bug_yaw = Some((clip, ctx.yaw())));
        return;
    }
    if (clip, frame) == (177, 148) && port::CHILD_1231_30.pulse(late).is_some() {
        let center = ctx.position();
        fx(ctx, port::CHILD_1231_30.route, center, 1.);
        state(ctx, |s| s.bugs.clouds.push(Cloud { center, age: late }));
        return;
    }
    if !matches!(
        (clip, frame),
        (151, 72) | (156, 88) | (164, 64) | (193, 60..=90)
    ) || clip == 193 && (frame - 60) % port::PARAM_BUG_193_INTERVAL as u32 != 0
    {
        return;
    }
    let yaw = state(ctx, |s| s.bug_yaw.filter(|(pose, _)| *pose == clip))
        .flatten()
        .map_or(ctx.yaw(), |(_, angle)| angle);

    let joint = if clip == 151 {
        port::JOINT_25
    } else {
        port::JOINT_4
    };
    let Some(mut origin) = ctx.joint_position(joint as u16) else {
        return;
    };
    if clip != 151 {
        origin[1] = ctx
            .floor_at([origin[0], 1000., origin[2]])
            .unwrap_or(ctx.ground_height())
            + 150.;
    }
    let facing = ctx.yaw();
    let mut shots = Vec::new();
    let mut launch = |position, offset: i32, speed, vertical, clockwise, ticks_left| {
        let heading = yaw.wrapping_add(offset as u16);
        if late >= 2. * f32::from(ticks_left) {
            return;
        }
        let (sin, cos) = Angle::from_units(heading).sin_cos();
        // 1.5 degrees from SDT. The Vita adds 0.5 before truncating either sign.
        let turn = ((if clockwise { -1. } else { 1. }) * port::TURN_FLYING_BUG * 65536. / 360.
            + 0.5) as i16;
        let (turn_sin, turn_cos) = Angle::from_units(turn as u16).sin_cos();
        let mut shot = Shot {
            core: Default::default(),
            children: Default::default(),
            contact: None,
            swept: clip == 151,
            position,
            heading,
            horizontal_step: [speed * sin, speed * cos],
            vertical,
            ticks_left,
            ticks: 0,
            turn,
            turn_basis: [turn_sin, turn_cos],
            remainder: 0.,
        };
        // Advance to the current pose *before* registering the contact or
        // allocating an emitter. Expired/grounded shells leave no stale hit.
        if !shot.advance(ctx, late) {
            return;
        }
        shot.contact = ctx.spawn_world_attack(&WorldAttack {
            row: port::ATTACK_FLYING_BUG.0,
            position: shot.position,
            yaw: shot.heading,
            scale: port::SCALE_FLYING_BUG,
            elapsed: late,
            delay: 0.,
            damage_flags: 0,
        });
        (shot.core, shot.children) = if ctx.in_active_area() {
            (
                OwnedEffect::emit(port::FX_1230_3, Anchor::World(shot.position, shot.heading)).0,
                OwnedEffect::emit(
                    port::CHILD_1230_3.route,
                    Anchor::World(shot.position, shot.heading),
                )
                .0,
            )
        } else {
            (OwnedEffect::default(), OwnedEffect::default())
        };
        shots.push(shot);
    };
    match clip {
        151 => {
            // 81B3F126, vectors at 82C5715C.
            for i in 0..8 {
                let alternate = i % 2 != 0;
                launch(
                    origin,
                    3641 - 1091 * i,
                    200.,
                    if alternate { -5. } else { -3. },
                    alternate,
                    150,
                );
            }
        }
        156 | 164 => {
            // 81B3F39E / 81B3F79A, level 3, variant 11. Each group has its own yaw and origin.
            let right = clip == 164;
            let (speed, vertical) = if right {
                (port::PARAM_BUG_164_SPEED, port::PARAM_BUG_164_DY)
            } else {
                (port::PARAM_BUG_156_SPEED, port::PARAM_BUG_156_DY)
            };
            let (outer, inner) = if right {
                ([-3640, -6371, -1819, -9101], [-7281, -12742, -3640, -18203])
            } else {
                ([-5460, -8191, -3640, -10922], [-2730, -4004, -1819, -5460])
            };
            for offset in outer {
                launch(origin, offset, speed, vertical, right, 120);
            }
            for offset in inner {
                launch(origin, offset, 2. * speed, vertical, right, 120);
            }
            let (sin, cos) = Angle::from_units(facing).sin_cos();
            origin[0] -= 500. * sin;
            origin[2] -= 500. * cos;
            for offset in inner {
                launch(
                    origin,
                    offset,
                    speed * if right { 1.8 } else { 2.2 },
                    30.,
                    right,
                    120,
                );
            }
        }
        193 => {
            // 81B3FB88 emits two every EMD[193]+32 frames, for sixteen pairs.
            let pair = ((frame - 60) / port::PARAM_BUG_193_INTERVAL as u32) as i32;
            for (degrees, vertical) in [
                (150 - 25 * pair, port::PARAM_BUG_193_DY),
                (162 - 25 * pair, -port::PARAM_BUG_193_DY),
            ] {
                let offset = (degrees as f32 * 65536. / 360. + 0.5) as i32;
                launch(
                    origin,
                    offset,
                    port::PARAM_BUG_193_SPEED,
                    vertical,
                    true,
                    120,
                );
            }
        }
        _ => unreachable!(),
    }
    state(ctx, |s| s.bugs.shots.append(&mut shots));
}
