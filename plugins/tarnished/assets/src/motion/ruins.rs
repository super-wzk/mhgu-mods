//! Fit the shared two-handed stance and the unique Wave of Destruction to GU.
use super::{AttackClock, Grip, Selection, blades, ease};
use anyhow::{Context, Result, ensure};
use eldenring_motion_port::{Bank, Hunter, Joint, Pose};
use glam::{Quat, Vec3};

pub(crate) const WAVE_HIT: usize = 70;
const PALM: Vec3 = Vec3::new(7., -1., 0.);

// Compose the spine in actor space so the attack keeps its hips, feet and travel.
fn upper_body(pose: &mut Pose, stance: Pose) {
    use Joint::*;
    pose.local[Waist] =
        (pose.local[Pelvis].conjugate() * stance.local[Pelvis] * stance.local[Waist]).normalize();
    for joint in [
        Chest,
        Neck,
        Head,
        LeftClavicle,
        LeftUpperArm,
        LeftForearm,
        LeftHand,
        RightClavicle,
        RightUpperArm,
        RightForearm,
        RightHand,
    ] {
        pose.local[joint] = stance.local[joint];
    }
}

// a668 starts and ends in a one-handed stance. Source frames 20 and 150
// are inside the two-handed interval. TAE 605 begins recovery at 182.
fn wave_stance(poses: &mut [Pose], idle: &Pose) -> Result<()> {
    ensure!(poses.len() > 182, "truncated Wave of Destruction");
    let raised = poses[20];
    let rising = poses[150];
    for (frame, pose) in poses.iter_mut().enumerate() {
        let stance = match frame {
            0..20 => idle.interpolate(&raised, ease(frame as f32 / 20.)),
            150.. => rising.interpolate(idle, ease((frame - 150) as f32 / 32.)),
            _ => continue,
        };
        upper_body(pose, stance);
    }
    Ok(())
}

// TAE 3900/3905 both open at frame 70. On the retargeted hunter the
// mesh first reaches the floor several ticks later. Move the downswing
// into the attack window and absorb the difference during the ground hold.
fn sync_impact(poses: &mut [Pose], sword: &blades::SingleBlade, body: &Hunter) -> Result<()> {
    const HIT: usize = WAVE_HIT;
    ensure!(poses.len() > HIT + 46, "truncated Ruins slam");
    let contact = (HIT..=85)
        .find(|&i| {
            let (p, q) = body.transforms(&poses[i]);
            sword
                .clearance
                .right
                .iter()
                .any(|v| (p[Joint::RightHand] + q[Joint::RightHand] * *v).y <= 1.)
        })
        .context("Wave of Destruction never reaches the floor")?;
    for i in HIT - 30..HIT + 30 {
        let offset = (contact - HIT) as f32 * ease((1. - i.abs_diff(HIT) as f32 / 30.).max(0.));
        let j = i + offset as usize;
        let root = poses[i].root;
        poses[i] = poses[j].interpolate(&poses[j + 1], offset.fract());
        poses[i].root = root;
    }
    Ok(())
}

// The bulky blade can push the right hand outwards during head clearance.
// Keep the left palm on the hilt, retaining its animated wrist orientation.
pub(super) fn support_grip(body: &Hunter, pose: &mut Pose, grip: &Grip, weight: f32) -> Result<()> {
    use Joint::*;
    let (p, q) = body.transforms(pose);
    let origin = p[RightHand] + q[RightHand] * grip.position;
    let axis = q[RightHand] * grip.rotation * Vec3::Y;
    let palm = q[LeftHand] * PALM;
    let along = (p[LeftHand] + palm - origin).dot(axis).clamp(-20., -12.);
    let target = origin + axis * along - palm;
    let target = p[LeftHand].lerp(target, weight);
    let reach = body.offset(LeftForearm).length() + body.offset(LeftHand).length();
    let extra = target.distance(p[LeftUpperArm]) - reach;
    if extra > 0. {
        // Rotate the clavicle toward the hilt before clamping the elbow.
        let clavicle = p[LeftUpperArm] - p[LeftClavicle];
        let turn =
            Quat::from_rotation_arc(clavicle.normalize(), (target - p[LeftClavicle]).normalize());
        let adjust = Quat::IDENTITY.slerp(turn, (extra / clavicle.length()).min(0.35));
        pose.local[LeftClavicle] = (q[Chest].conjugate() * adjust * q[LeftClavicle]).normalize();
    }
    body.place_limb(pose, LeftHand, target, q[LeftHand])?;
    Ok(())
}

pub(super) fn fit(
    body: &Hunter,
    blade: &blades::SingleBlade,
    grip: &Grip,
    poses: &mut Vec<Pose>,
    selection: &Selection,
    clock: Option<&AttackClock>,
    wave_idle: Option<Pose>,
) -> Result<()> {
    if let Some(idle) = wave_idle {
        wave_stance(poses, &idle)?;
    }
    if let Some(clock) = clock {
        blade.clearance.apply(body, poses);
        clock.resample(poses);
    } else {
        // Clearance smooths over nearby frames. Pad across the loop boundary
        // so the same shoulder pose is solved on both sides of the seam.
        let end = poses.len() - 1;
        const PAD: usize = 16;
        ensure!(end > PAD, "short Ruins stance loop");
        let mut padded = [&poses[end - PAD..end], poses, &poses[1..=PAD]].concat();
        blade.clearance.apply(body, &mut padded);
        poses.copy_from_slice(&padded[PAD..=PAD + end]);
    }
    if wave_idle.is_some() {
        sync_impact(poses, blade, body)?;
    }
    for (frame, pose) in poses.iter_mut().enumerate() {
        // The shared ash releases the support hand during its native recovery.
        let weight = if selection.name == "LIONS_CLAW" {
            ease((124. - frame as f32) / 8.)
        } else {
            1.
        };
        if weight > 0. {
            support_grip(body, pose, grip, weight)?;
        }
    }
    Ok(())
}

pub(super) fn check(body: &Hunter, bank: &Bank<'_>, grip: &Grip) -> Result<()> {
    use Joint::*;
    for (slot, first) in [(0, 0), (1, 0), (8, 0), (10, 40), (14, 20)] {
        let poses = bank.poses(slot)?;
        for (frame, pose) in poses.iter().enumerate().skip(first) {
            let (p, q) = body.transforms(pose);
            let origin = p[RightHand] + q[RightHand] * grip.position;
            let axis = q[RightHand] * grip.rotation * Vec3::Y;
            let palm = p[LeftHand] + q[LeftHand] * PALM - origin;
            ensure!(
                palm.cross(axis).length() < 1. && (-21.0..-11.0).contains(&palm.dot(axis)),
                "Ruins grip mismatch at {slot}:{frame}"
            );
            if slot < 2 || slot == 10 || (slot == 8 && frame == 0) || frame >= 138 {
                ensure!(
                    axis.z < -0.5 && axis.y > 0.35,
                    "Ruins shoulder stance at {slot}:{frame}"
                );
            }
        }
        if slot < 2 {
            let (start, _) = body.transforms(&poses[0]);
            let (end, _) = body.transforms(poses.last().unwrap());
            for hand in [LeftHand, RightHand] {
                ensure!(
                    start[hand].distance(end[hand]) < 0.5,
                    "Ruins wrist seam at {slot}"
                );
            }
        }
    }
    Ok(())
}
