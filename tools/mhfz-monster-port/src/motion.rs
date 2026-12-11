use anyhow::{Context, Result, ensure};
use glam::Vec4;
use mhf_resource::{
    motion::{Channel, Keyframe, Motion, MotionArchive},
    rig::{Rig, rotation},
};
use mhgu_resource::lmt::{Track, Usage, Writer};

struct Key {
    frame: f32,
    value: f32,
    incoming: f32,
    outgoing: f32,
}

fn curve(channel: &Channel<'_>, axis: usize) -> Result<Vec<Key>> {
    let mut points = Vec::new();
    for i in 0..usize::from(channel.native_key_count()) {
        let (v, t, a, b) = match channel.key(i)? {
            Keyframe::I16Quad {
                value,
                frame,
                parameters: [a, b],
            }
            | Keyframe::Mixed12 {
                // Vita 810027EE selects Hermite interpolation only for 0x20000.
                unknown_00: 0x0002_0000,
                value,
                frame,
                parameters: [a, b],
            } => {
                // Vita 81007858 applies these units after sampling an integer channel.
                let unit = if (3..6).contains(&axis) {
                    core::f32::consts::TAU / 16384.
                } else {
                    1. / 16.
                };
                (
                    value as f32 * unit,
                    frame as f32,
                    a as f32 * unit,
                    b as f32 * unit,
                )
            }
            Keyframe::F32Quad {
                value_bits,
                frame_bits,
                parameter_bits: [a, b],
            } => (
                f32::from_bits(value_bits),
                f32::from_bits(frame_bits),
                f32::from_bits(a),
                f32::from_bits(b),
            ),
            _ => anyhow::bail!("unsupported MOT curve"),
        };
        ensure!([v, t, a, b].iter().all(|x| x.is_finite()), "nonfinite key");
        ensure!(
            points.last().is_none_or(|p: &Key| p.frame < t),
            "unordered channel"
        );
        points.push(Key {
            frame: t,
            value: v,
            incoming: a,
            outgoing: b,
        });
    }
    ensure!(!points.is_empty(), "empty channel");
    Ok(points)
}

// 81002A26 and 81002ED4 use the left outgoing and right incoming derivatives.
fn sample(keys: &[Key], t: f32) -> f32 {
    let i = keys.partition_point(|p| p.frame < t);
    if i == 0 {
        return keys[0].value;
    }
    let a = &keys[i - 1];
    let Some(b) = keys.get(i) else { return a.value };
    let span = b.frame - a.frame;
    let u = (t - a.frame) / span;
    let v = 1. - u;
    a.value * (1. + 2. * u) * v * v
        + b.value * (3. - 2. * u) * u * u
        + span * (a.outgoing * u * v * v - b.incoming * u * u * v)
}

fn pose(
    writer: &mut Writer,
    slot: usize,
    layers: &[(u16, Motion<'_>)],
    rig: &Rig,
    root: usize,
    travel: Option<usize>,
) -> Result<()> {
    let mut tracks = Vec::new();
    // Some channels stop early. Hold their last value through the longest channel.
    let mut end = None::<u32>;
    let mut decoded = Vec::new();
    for (tag, motion) in layers {
        let order = rig.bind(motion.tracks.len(), Some(*tag), Some(root))?;
        for (tr, joint) in motion.tracks.iter().zip(order) {
            let mut curves: [Option<Vec<Key>>; 9] = Default::default();
            for c in &tr.channels {
                let axis = c.target_slot().context("invalid channel mask")? as usize;
                ensure!(
                    (0..9).contains(&axis) && curves[axis].is_none(),
                    "unexpected or repeated channel"
                );
                let keys = curve(c, axis)?;
                let last = keys.last().unwrap().frame;
                ensure!(
                    (0.0..=65535.0).contains(&last) && last.fract() == 0.,
                    "invalid end frame"
                );
                end = Some(end.unwrap_or(0).max(last as u32));
                curves[axis] = Some(keys);
            }
            decoded.push((joint, curves));
        }
    }
    let end = end.context("missing animation keys")?;
    for (joint, curves) in decoded {
        let bind = &rig.joints[joint];
        for (first, usage, rest) in [
            (0, Usage::Scale, bind.scale),
            (3, Usage::Rotation, bind.angles),
            (6, Usage::Translation, bind.pos),
        ] {
            if curves[first..first + 3].iter().all(Option::is_none) {
                continue;
            }
            let mut samples = Vec::new();
            for frame in 0..=end {
                let mut v = rest;
                for axis in 0..3 {
                    if let Some(c) = &curves[first + axis] {
                        v[axis] = sample(c, frame as f32);
                    }
                }
                let mut value = if usage == Usage::Rotation {
                    Vec4::from_array(rotation(v).to_array())
                } else {
                    v.extend(0.)
                };
                if usage == Usage::Rotation
                    && samples.last().is_some_and(|p: &Vec4| p.dot(value) < 0.)
                {
                    value = -value;
                }
                samples.push(value);
            }
            if samples.iter().all(|v| *v == samples[0]) {
                samples.truncate(1);
            }
            if travel == Some(joint) && usage == Usage::Translation {
                // Vita 81007BCE subtracts the two samples of the root's child.
                // Keep the motion carrier at bind position. Its authored world travel
                // can begin thousands of units from zero in a continuation clip.
                let origin = samples[0];
                let path = samples.iter().map(|value| *value - origin).collect();
                tracks.push(Track {
                    bone: 255,
                    usage: Usage::RootTranslation,
                    samples: path,
                });
                samples.clear();
                samples.push(bind.pos.extend(0.));
            }
            tracks.push(Track {
                bone: joint.try_into()?,
                usage,
                samples,
            });
        }
    }
    writer.clip(slot, end + 1, &tracks)
}

pub(super) fn convert(
    bytes: &[u8],
    rig: &Rig,
    profile: &super::Profile,
) -> Result<(Vec<u8>, usize)> {
    let root = profile.root;
    let tag = profile.tag;
    let selected = profile.motion_groups.as_deref();
    let travel = if profile.root_motion {
        let root_index = *rig.roots.get(root).context("missing movement root")?;
        Some(
            rig.joints[root_index]
                .child
                .context("movement root has no child")?,
        )
    } else {
        None
    };
    let bank = MotionArchive::from_directory(bytes)?;
    ensure!(
        bank.groups.iter().all(|g| g.motion_offsets.len() <= 100),
        "overlapping source clip groups"
    );
    let mut omissions = std::collections::BTreeSet::new();
    for &slot in &profile.omitted_motion_slots {
        ensure!(
            omissions.insert(slot) && bank.motion_by_native_id(slot)?.is_some(),
            "invalid or duplicate omitted MOT slot {slot}"
        );
    }
    if !profile.synchronized_motion_tags.is_empty() {
        ensure!(
            selected.is_none(),
            "synchronized motions select their own groups"
        );
        let mut tags = vec![tag];
        for &tag in &profile.synchronized_motion_tags {
            ensure!(!tags.contains(&tag), "duplicate synchronized MOT tag {tag}");
            tags.push(tag);
        }
        return synchronized(&bank, rig, root, &tags, travel, &omissions);
    }
    if let Some(groups) = selected {
        ensure!(!groups.is_empty(), "motion_groups is empty");
        for (i, &group) in groups.iter().enumerate() {
            ensure!(group < bank.groups.len(), "missing MOT group {group}");
            ensure!(!groups[..i].contains(&group), "duplicate MOT group {group}");
        }
    }
    let slots = bank
        .groups
        .iter()
        .enumerate()
        .map(|(i, g)| i * 100 + g.motion_offsets.len())
        .max()
        .context("missing motion groups")?;
    let mut writer = Writer::new(slots)?;
    let mut count = 0;
    for (group, dir) in bank.groups.iter().enumerate() {
        if selected.is_some_and(|groups| !groups.contains(&group)) {
            continue;
        }
        for index in 0..dir.motion_offsets.len() {
            if omissions.contains(&(group * 100 + index)) {
                continue;
            }
            if let Some(m) = bank.motion(group, index)? {
                pose(
                    &mut writer,
                    group * 100 + index,
                    &[(tag, m)],
                    rig,
                    root,
                    travel,
                )
                .with_context(|| format!("MOT {group}/{index}"))?;
                count += 1;
            }
        }
    }
    ensure!(count > 0, "selected groups contain no motion clips");
    Ok((writer.finish(), count))
}

fn synchronized(
    bank: &MotionArchive<'_>,
    rig: &Rig,
    root: usize,
    tags: &[u16],
    travel: Option<usize>,
    omissions: &std::collections::BTreeSet<usize>,
) -> Result<(Vec<u8>, usize)> {
    let limit = 2 * tags.len();
    ensure!(
        bank.groups.len() >= limit
            && bank.groups[limit..]
                .iter()
                .all(|g| g.motion_offsets.iter().all(Option::is_none)),
        "MOT groups do not match the configured channels"
    );
    ensure!(
        omissions.iter().all(|slot| *slot < 200),
        "omit the base slot of a synchronized motion"
    );
    let motion = |layer, clip| {
        let id: usize = 200 * layer + clip;
        if id % 100 < bank.groups[id / 100].motion_offsets.len() {
            bank.motion_by_native_id(id)
        } else {
            Ok(None)
        }
    };
    let mut writer = Writer::new(200)?;
    let mut count = 0;
    for clip in 0..200 {
        if omissions.contains(&clip) {
            continue;
        }
        let sources = (0..tags.len())
            .map(|layer| motion(layer, clip))
            .collect::<Result<Vec<_>, _>>()?;
        if sources.iter().all(Option::is_none) {
            continue;
        }
        let layers = sources
            .into_iter()
            .zip(tags.iter().copied())
            .enumerate()
            .map(|(layer, (source, tag))| {
                // 817315F8 resolves a missing channel-local slot to slot 1.
                let source = match source {
                    Some(motion) => motion,
                    None => motion(layer, 1)?.context("missing MOT fallback slot")?,
                };
                Ok((tag, source))
            })
            .collect::<Result<Vec<_>>>()?;
        pose(&mut writer, clip, &layers, rig, root, travel)
            .with_context(|| format!("synchronized MOT {clip}"))?;
        count += 1;
    }
    ensure!(count > 0, "selected groups contain no motion clips");
    Ok((writer.finish(), count))
}
