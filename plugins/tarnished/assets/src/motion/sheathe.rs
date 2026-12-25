//! Stow the weapon from its own stance. The draw and sheathe clips share
//! a fitted contact pose, but have independent paths and equipment timing.
use super::ease;
use crate::blades::DrawTarget;
use anyhow::{Result, ensure};
use eldenring_motion_port::{Bank, HandClearance, Hunter, Joint, Joint::*, Pose};
use glam::{Quat, Vec3};

const END: usize = 60;

#[derive(Clone, Copy)]
pub(super) struct Plan {
    pub moving: u8,
    pub stow: [[u8; 3]; 2],
    mount: Joint,
}

// Inner sword first, then the outer one. The katana reaches its scabbard
// scale before the final slide along the sheath.
pub(super) const STARSCOURGE: Plan = Plan {
    moving: 20,
    stow: [[14, 32, 34], [22, 42, 44]],
    mount: Chest,
};
pub(super) const RUINS: Plan = Plan {
    moving: 17,
    stow: [[19, 39, 41]; 2],
    mount: Chest,
};
pub(super) const RIVERS: Plan = Plan {
    moving: 19,
    stow: [[10, 26, 44]; 2],
    mount: Pelvis,
};

fn ramp(frame: f32, first: f32, last: f32) -> f32 {
    ease((frame - first) / (last - first))
}

fn gait(walk: &[Pose], frame: usize) -> Pose {
    // The last sample repeats the first, one stride farther forward.
    let period = walk.len() - 1;
    let mut pose = walk[frame % period];
    pose.root += (walk[period].root - walk[0].root) * (frame / period) as f32;
    pose
}

fn back_arc(body: &Hunter, pose: &mut Pose, target: &DrawTarget, t: f32, dock: f32) -> Result<()> {
    let hand = target.hand;
    let left = hand == LeftHand;
    let u = ramp(t, if left { 5. } else { 3. }, dock - 1.);
    if t > dock {
        return Ok(());
    }
    let (p, q) = body.transforms(pose);
    let bow = 4. * u * (1. - u);
    let side = if left { 1. } else { -1. };
    let arc = Vec3::new(side * 19., 10., if left { -6. } else { 2. }) * bow;
    let turn = Quat::from_rotation_x(if left { 0.38 * bow } else { 0. });
    let wrist = q[Chest] * turn * target.wrist;
    let grip = p[Chest] + q[Chest] * target.back;
    let rotation = q[hand].slerp(wrist, u);
    let position = p[hand].lerp(grip - rotation * target.grip, u) + q[Chest] * arc;
    body.place_limb(pose, hand, position, rotation)?;
    Ok(())
}

fn hip_slide(
    body: &Hunter,
    pose: &mut Pose,
    target: &DrawTarget,
    t: f32,
    start: Quat,
) -> Result<()> {
    let [_, aligned, dock] = RIVERS.stow[0].map(f32::from);
    let (p, q) = body.transforms(pose);
    let axis = q[Pelvis] * target.stored_axis;
    let socket = p[Pelvis] + q[Pelvis] * target.back;
    let guide = ramp(t, 2., 19.) * (1. - ramp(t, dock + 2., 60.));
    // Brace the mouth with the left palm, behind the guard.
    let palm = socket + axis * 16.;
    let wrist = palm - q[LeftHand] * Vec3::new(7., -1., 0.);
    body.place_limb(pose, LeftHand, p[LeftHand].lerp(wrist, guide), q[LeftHand])?;

    if t > dock {
        return Ok(());
    }
    let align = ramp(t, 4., aligned);

    let sweep = Vec3::new(-37., 22., 19.) * (4. * align * (1. - align));
    let grip = socket - axis * (49. * (1. - ramp(t, aligned, dock - 1.)));
    // Go through a forward-facing blade to keep the wrist on the same
    // rotation arc even when the walking pelvis changes direction.
    let local_axis = target.wrist.conjugate() * target.stored_axis;
    let turn = Quat::from_rotation_arc(start * local_axis, Vec3::Z) * start;
    let rotation = q[Pelvis]
        * start
            .slerp(turn, align)
            .slerp(turn.slerp(target.wrist, align), align);
    let position = p[RightHand].lerp(grip - rotation * target.grip, align) + sweep;
    body.place_limb(pose, RightHand, position, rotation)?;
    Ok(())
}

pub(super) fn bake(
    body: &Hunter,
    bank: &mut Bank<'_>,
    slot: u8,
    plan: Plan,
    targets: &[DrawTarget],
    clearance: &HandClearance,
    contact: Pose,
    mut rest: Pose,
) -> Result<()> {
    // The equipment change begins with the old weapon still on the shoulder.
    // Relax both empty arms at the end of the return.
    let (p, q) = body.transforms(&rest);
    let wrist = q[Chest].conjugate() * q[LeftHand];
    let mirror = Quat::from_xyzw(wrist.x, -wrist.y, -wrist.z, wrist.w);
    body.place_limb(
        &mut rest,
        RightHand,
        p[Chest] + q[Chest] * Vec3::new(-31., -30., 9.),
        q[Chest] * mirror,
    )?;
    for moving in [false, true] {
        let walk = bank.poses(1)?;
        let idle = bank.poses(0)?[0];
        let start = if moving { walk[0] } else { idle };
        let (_, q) = body.transforms(&start);
        let wrist = q[Pelvis].conjugate() * q[RightHand];
        let mut poses = Vec::with_capacity(END + 1);
        for frame in 0..=END {
            let base = if moving { gait(walk, frame) } else { idle };
            let t = frame as f32;
            let dock = f32::from(plan.stow[0][2]);
            let lean = ramp(t, 2., dock - 6.);
            let relax = ramp(t, dock + 1., END as f32);
            let mut pose = start.interpolate(&contact, lean).interpolate(&rest, relax);
            // Keep the pelvis, feet and actual travel from the selected gait.
            pose.root = base.root;
            pose.pelvis = base.pelvis;
            for j in [
                Pelvis, LeftThigh, LeftCalf, LeftFoot, RightThigh, RightCalf, RightFoot,
            ] {
                pose.local[j] = base.local[j];
            }
            // The left sword comes over the shoulder last. A support
            // hand instead releases the pommel early and can brace the sheath.
            let (reach, release) = if targets.len() == 2 {
                let left = f32::from(plan.stow[1][2]);
                (ramp(t, 6., left - 4.), ramp(t, left + 1., END as f32))
            } else {
                (ramp(t, 1., 17.), relax)
            };
            for j in [LeftClavicle, LeftUpperArm, LeftForearm, LeftHand] {
                pose.local[j] = start.local[j]
                    .slerp(contact.local[j], reach)
                    .slerp(rest.local[j], release)
                    .normalize();
            }
            if plan.mount == Chest {
                // Duck forward as the inner blade passes behind the helmet.
                let tuck = ramp(t, 14., 29.) * (1. - ramp(t, dock + 1., 58.));
                pose.local[Neck] = Quat::from_rotation_x(tuck * 0.33) * pose.local[Neck];
            }
            poses.push(pose);
        }
        for (i, target) in targets.iter().enumerate() {
            let dock = f32::from(plan.stow[i][2]);
            for (frame, pose) in poses.iter_mut().enumerate() {
                if plan.mount == Pelvis {
                    hip_slide(body, pose, target, frame as f32, wrist)?;
                } else {
                    back_arc(body, pose, target, frame as f32, dock)?;
                }
            }
        }

        for (i, target) in targets.iter().enumerate() {
            let mesh = if i == 0 {
                &clearance.right
            } else {
                &clearance.left
            };
            check(body, &poses, target, plan.mount, plan.stow[i], mesh)?;
        }
        bank.add_poses(
            if moving { plan.moving } else { slot },
            if moving { "moving sheathe" } else { "sheathe" },
            poses,
        )?;
    }
    Ok(())
}

// Check the actual wrist-space mesh at its animated scale. Applying the
// full-size attack clearance solver here would push the hand off the mount.
fn check(
    body: &Hunter,
    poses: &[Pose],
    target: &DrawTarget,
    mount: Joint,
    stow: [u8; 3],
    mesh: &[Vec3],
) -> Result<()> {
    let hand = target.hand;
    let [first, last, dock] = stow.map(f32::from);
    let mut previous = body.transforms(&poses[0]);
    for (i, pose) in poses.iter().enumerate() {
        let t = i as f32;
        let (p, q) = body.transforms(pose);
        ensure!(
            p[hand].distance(previous.0[hand]) < 18.
                && q[hand].angle_between(previous.1[hand]) < 0.5,
            "discontinuous {hand:?} return at frame {i}"
        );
        previous = (p, q);
        if t > dock {
            continue;
        }
        let grip = p[hand] + q[hand] * target.grip;
        let socket = p[mount] + q[mount] * target.back;
        if t >= dock - 1. {
            ensure!(
                grip.distance(socket) < 0.1
                    && q[hand].angle_between(q[mount] * target.wrist) < 0.01,
                "missed {hand:?} handoff at frame {i}"
            );
        }
        if mount == Pelvis && t >= last {
            let axis = q[mount] * target.stored_axis;
            let palm = p[LeftHand] + q[LeftHand] * Vec3::new(7., -1., 0.);
            ensure!(
                (grip - socket).cross(axis).length() < 0.1
                    && palm.distance(socket + axis * 16.) < 0.25,
                "off-axis scabbard at frame {i}"
            );
        }
        let scale = 1. - ramp(t, first, last) * (1. - target.stored_ratio);
        ensure!(
            mesh.iter().all(|v| {
                let point = grip + q[hand] * (*v - target.grip) * scale;
                point.y >= 0. && point.distance_squared(p[Head]) >= 16. * 16.
            }),
            "blade clips head or floor at {hand:?} frame {i}"
        );
    }
    Ok(())
}
