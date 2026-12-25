//! Compose player equipment-change layers and fit them to GU equipment sockets
//! for paired (Starscourge) and two-handed single (Ruins, Rivers of Blood) weapons.
use super::{
    Grip, ease,
    ruins::support_grip,
    sheathe::{self, Plan},
};
use crate::blades::{Blades, SingleBlade};
use anyhow::{Result, ensure};
use eldenring_motion_port::{Bank, Hunter, Joint, Joint::*, Pose, Timing};
use eldenring_resource::hkx::{animation::Binding, sample::Sampler};
use glam::{Quat, Vec3};
use std::fmt::Write;

pub(super) const STARSCOURGE_SOURCES: [&str; 2] = ["a002_029106.hkx", "a002_029102.hkx"];
pub(super) const RUINS_SOURCE: &str = STARSCOURGE_SOURCES[0];

pub(super) const RIVERS_SOURCE: &str = "a003_029105.hkx";

const GRAB: usize = 10;
const DRAW_END: usize = 44;
const FULL_SIZE: usize = 23;
const ATTACK_START: usize = 6;
const ATTACK_RATE: usize = 2;
const ATTACK_GRAB: usize = (GRAB - ATTACK_START) / ATTACK_RATE;
const MERGE_START: usize = 7;
const MERGE_END: usize = 21;

fn starscourge_attacks(slot: u8) -> impl Iterator<Item = (u8, u8, &'static str)> {
    super::STARSCOURGE_CLIPS.iter().filter_map(move |clip| {
        let variant = match clip.name {
            "ADVANCING_CUTS" => slot + 2,
            "DASH" => slot + 3,
            "CRY" => slot + 4,
            "LIONS_CLAW" => 19,
            _ => return None,
        };
        Some((clip.slot, variant, clip.name))
    })
}

fn ruins_attacks(slot: u8) -> impl Iterator<Item = (u8, u8, &'static str)> {
    super::RUINS_CLIPS.iter().filter_map(move |clip| {
        let variant = match clip.name {
            "CROUCH_POKE" => slot + 2,
            "DASH" => slot + 3,
            "WAVE" => slot + 4,
            "LIONS_CLAW" => slot + 6,
            _ => return None,
        };
        Some((clip.slot, variant, clip.name))
    })
}

fn rivers_attacks(slot: u8) -> impl Iterator<Item = (u8, u8, &'static str)> {
    super::RIVERS_CLIPS.iter().filter_map(move |clip| {
        let variant = match clip.name {
            "CROUCH_POKE" => slot + 2,
            "DASH" => slot + 3,
            "CORPSE_1" => slot + 4,
            "LIONS_CLAW" => slot + 6,
            _ => return None,
        };
        Some((clip.slot, variant, clip.name))
    })
}

pub(super) fn starscourge_constants(out: &mut String, slot: u8) -> Result<()> {
    write_constants(out, slot, sheathe::STARSCOURGE, starscourge_attacks(slot))
}

pub(super) fn ruins_constants(out: &mut String, slot: u8) -> Result<()> {
    write_constants(out, slot, sheathe::RUINS, ruins_attacks(slot))
}

pub(super) fn rivers_constants(out: &mut String, slot: u8) -> Result<()> {
    write_constants(out, slot, sheathe::RIVERS, rivers_attacks(slot))
}

fn write_constants(
    out: &mut String,
    slot: u8,
    plan: Plan,
    attacks: impl Iterator<Item = (u8, u8, &'static str)>,
) -> Result<()> {
    writeln!(
        out,
        "pub const TRANSFER: Transfer = Transfer {{\n\
         draw: {slot}, sheathe: {}, grab: {GRAB}., full_size: {FULL_SIZE}.,\n\
         moving_sheathe: {}, stow: {:?},\n\
         attack_start: {ATTACK_START}., attack_rate: {ATTACK_RATE}., attacks: &[",
        slot + 1,
        plan.moving,
        plan.stow
    )?;
    for (_, variant, name) in attacks {
        writeln!(out, "({name}, {variant}),")?;
    }
    writeln!(out, "] }};")?;
    Ok(())
}

fn attack_overlay(
    body: &Hunter,
    clearance: &eldenring_motion_port::HandClearance,
    draw: &[Pose],
    source: &[Pose],
    hip_draw: bool,
) -> Result<Vec<Pose>> {
    let mut poses = source.to_vec();
    for (i, pose) in poses.iter_mut().take(MERGE_END).enumerate() {
        let sample = &draw[(ATTACK_START + i * ATTACK_RATE).min(DRAW_END)];
        let weight = ease((i as f32 - MERGE_START as f32) / (MERGE_END - MERGE_START) as f32);
        for joint in [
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
            pose.local[joint] = sample.local[joint]
                .slerp(pose.local[joint], weight)
                .normalize();
        }
        if hip_draw && i < MERGE_START {
            // Dash, poke, Corpse Piler and Lion's Claw turn the pelvis
            // differently. Preserve the draw wrist relative to that pelvis.
            let (p, q) = body.transforms(pose);
            let (draw_p, draw_q) = body.transforms(sample);
            let align = q[Pelvis] * draw_q[Pelvis].conjugate();
            let wrist = p[Pelvis] + align * (draw_p[RightHand] - draw_p[Pelvis]);
            let release =
                ease((i as f32 - ATTACK_GRAB as f32) / (MERGE_START - ATTACK_GRAB) as f32);
            body.place_limb(
                pose,
                RightHand,
                wrist.lerp(p[RightHand], release),
                (align * draw_q[RightHand]).slerp(q[RightHand], release),
            )?;
        }
        if i > MERGE_START {
            // Arc the sword around the helmet as the torso turns.
            let (p, q) = body.transforms(pose);
            let spread = 8. * (4. * weight * (1. - weight));
            let target = p[RightHand] - q[Chest] * Vec3::X * spread;
            body.place_limb(pose, RightHand, target, q[RightHand])?;
        }
    }
    clearance.apply(body, &mut poses[MERGE_START + 1..MERGE_END]);
    Ok(poses)
}

fn fit_paired(body: &Hunter, blades: &Blades, poses: &mut [Pose]) -> Result<()> {
    blades.clearance.apply(body, &mut poses[GRAB..]);
    for (i, pose) in poses.iter_mut().enumerate().take(30).skip(4) {
        let frame = i as f32;
        let since_grab = frame - GRAB as f32;
        let grab = ease((since_grab + 7.) / 7.) * ease((14. - since_grab) / 13.);
        let spread = ease((since_grab - 1.) / 7.) * ease((30. - frame) / 12.);
        let (p, q) = body.transforms(pose);
        for target in &blades.targets {
            let hand = target.hand;
            let grip = p[hand] + q[hand] * target.grip;
            let back = p[Chest] + q[Chest] * target.back;
            let mut rotation = q[hand].slerp(q[Chest] * target.wrist, grab);
            let arc = if hand == LeftHand {
                let tip = Quat::from_rotation_x(20f32.to_radians() * spread);
                rotation = q[Chest] * tip * q[Chest].conjugate() * rotation;
                Vec3::new(12., 0., -8.)
            } else {
                Vec3::new(-12., 0., 0.)
            };
            let position = grip.lerp(back, grab) + q[Chest] * arc * spread;
            body.place_limb(pose, hand, position - rotation * target.grip, rotation)?;
        }
    }
    Ok(())
}

fn fit_single(body: &Hunter, blade: &SingleBlade, poses: &mut [Pose], mount: Joint) -> Result<()> {
    blade.clearance.apply(body, &mut poses[GRAB..]);
    let target = &blade.target;
    for (i, pose) in poses.iter_mut().enumerate().take(30).skip(4) {
        let frame = i as f32;
        let since_grab = frame - GRAB as f32;
        let grab = ease((since_grab + 7.) / 7.) * ease((14. - since_grab) / 13.);
        let spread = ease((since_grab - 1.) / 7.) * ease((30. - frame) / 12.);
        let (p, q) = body.transforms(pose);
        let hand = target.hand;
        let grip = p[hand] + q[hand] * target.grip;
        let back = p[mount] + q[mount] * target.back;
        let rotation = q[hand].slerp(q[mount] * target.wrist, grab);
        let arc = if mount == Pelvis {
            Vec3::new(-10., 6., 24.)
        } else {
            Vec3::new(-12., 4., 0.)
        };
        let position = grip.lerp(back, grab) + q[mount] * arc * spread;
        body.place_limb(pose, hand, position - rotation * target.grip, rotation)?;
    }
    let (p, q) = body.transforms(&poses[GRAB]);
    let hand = p[target.hand] + q[target.hand] * target.grip;
    let stored = p[mount] + q[mount] * target.back;
    ensure!(
        hand.distance(stored) < 1.,
        "draw handoff gap {}",
        hand.distance(stored)
    );
    Ok(())
}

pub(super) fn bake_starscourge(
    body: &Hunter,
    bank: &mut Bank<'_>,
    layers: &[(Sampler, Binding<'_>); 2],
    blades: &Blades,
    slot: u8,
) -> Result<()> {
    let [right, left] = [0, 1].map(|i| {
        let mut clip = super::ground_clip(STARSCOURGE_SOURCES[i], slot);
        clip.root_scale = 0.;
        bank.sample(&clip, &layers[i].0, &layers[i].1, &Timing::default())
    });
    let (mut draw, left) = (right?, left?);
    ensure!(
        draw.len() == DRAW_END + 1 && left.len() == draw.len(),
        "unexpected paired weapon change duration"
    );
    for (pose, other) in draw.iter_mut().zip(left) {
        for joint in [LeftClavicle, LeftUpperArm, LeftForearm, LeftHand] {
            pose.local[joint] = other.local[joint];
        }
    }
    fit_paired(body, blades, &mut draw)?;
    for (source, variant, name) in starscourge_attacks(slot) {
        let poses = attack_overlay(body, &blades.clearance, &draw, bank.poses(source)?, false)?;
        bank.add_poses(variant, &format!("draw into {name}"), poses)?;
    }
    sheathe::bake(
        body,
        bank,
        slot + 1,
        sheathe::STARSCOURGE,
        &blades.targets,
        &blades.clearance,
        draw[GRAB],
        draw[0],
    )?;
    bank.add_poses(slot, "paired draw", draw)?;
    Ok(())
}

pub(super) fn bake_ruins(
    body: &Hunter,
    bank: &mut Bank<'_>,
    layer: &(Sampler, Binding<'_>),
    blade: &SingleBlade,
    grip: &Grip,
    slot: u8,
) -> Result<()> {
    bake_single(
        body,
        bank,
        layer,
        blade,
        slot,
        Some(grip),
        ruins_attacks(slot),
    )
}

pub(super) fn bake_rivers(
    body: &Hunter,
    bank: &mut Bank<'_>,
    layer: &(Sampler, Binding<'_>),
    blade: &SingleBlade,
    slot: u8,
) -> Result<()> {
    bake_single(body, bank, layer, blade, slot, None, rivers_attacks(slot))
}

fn bake_single(
    body: &Hunter,
    bank: &mut Bank<'_>,
    layer: &(Sampler, Binding<'_>),
    blade: &SingleBlade,
    slot: u8,
    shoulder_grip: Option<&Grip>,
    attacks: impl Iterator<Item = (u8, u8, &'static str)>,
) -> Result<()> {
    let source = if shoulder_grip.is_some() {
        RUINS_SOURCE
    } else {
        RIVERS_SOURCE
    };
    let mut clip = super::ground_clip(source, slot);
    clip.root_scale = 0.;
    let mut draw = bank.sample(&clip, &layer.0, &layer.1, &Timing::default())?;
    ensure!(
        draw.len() == DRAW_END + 1,
        "unexpected 2H weapon change duration {}",
        draw.len()
    );
    let hip_draw = shoulder_grip.is_none();
    // Both equipment-change clips return to one hand. Finish at each
    // weapon's own two-handed idle.
    let idle = bank.poses(0)?[0];
    for (i, pose) in draw.iter_mut().enumerate().skip(20) {
        *pose = pose.interpolate(&idle, ease((i - 20) as f32 / (DRAW_END - 20) as f32));
    }
    fit_single(
        body,
        blade,
        &mut draw,
        if hip_draw { Pelvis } else { Chest },
    )?;
    if let Some(grip) = shoulder_grip {
        for (i, pose) in draw.iter_mut().enumerate().skip(24) {
            support_grip(body, pose, grip, ease((i - 24) as f32 / 16.))?;
        }
    }
    for (source, variant, name) in attacks {
        let mut poses =
            attack_overlay(body, &blade.clearance, &draw, bank.poses(source)?, hip_draw)?;
        if let Some(grip) = shoulder_grip {
            for (i, pose) in poses.iter_mut().enumerate().take(MERGE_END).skip(10) {
                support_grip(body, pose, grip, ease((i - 10) as f32 / 9.))?;
            }
        }
        {
            let (p, q) = body.transforms(&poses[ATTACK_GRAB]);
            let hand = p[RightHand] + q[RightHand] * blade.target.grip;
            let joint = if hip_draw { Pelvis } else { Chest };
            let mount = p[joint] + q[joint] * blade.target.back;
            ensure!(
                hand.distance(mount) < 1.,
                "{name} handoff gap {}",
                hand.distance(mount)
            );
        }
        bank.add_poses(variant, &format!("draw into {name}"), poses)?;
    }
    let plan = if hip_draw {
        sheathe::RIVERS
    } else {
        sheathe::RUINS
    };
    sheathe::bake(
        body,
        bank,
        slot + 1,
        plan,
        std::slice::from_ref(&blade.target),
        &blade.clearance,
        draw[GRAB],
        draw[0],
    )?;
    bank.add_poses(slot, "two-handed draw", draw)?;
    Ok(())
}
