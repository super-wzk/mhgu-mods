//! A severed FMOD object becomes a GU static model and an independently loaded tail.
use anyhow::{Context, Result, bail, ensure};
use glam::{Vec2, Vec3, Vec4};
use mhgu_resource::{
    arc::{self, Asset},
    lmt::{Track, Usage, Writer},
    model::{self, MeshGroup},
};
use serde::Deserialize;
use std::collections::{BTreeMap, BTreeSet};

#[derive(Deserialize)]
#[serde(deny_unknown_fields)]
pub(super) struct Profile {
    pub object: usize,
    pub attached_object: Option<usize>,
    #[serde(default)]
    pub attached_materials: Vec<u32>,
    pub rule: u32,
    pub joint: u16,
}

pub(super) fn visibility_group(
    profile: &Profile,
    groups: &mut Vec<MeshGroup>,
    object_count: usize,
    detached: &[usize],
    has_appearance_rules: bool,
) -> Result<usize> {
    match (
        profile.attached_object,
        profile.attached_materials.is_empty(),
    ) {
        (Some(object), true) => {
            ensure!(
                object < object_count && !detached.contains(&object),
                "missing attached tail mesh"
            );
            Ok((0..object).filter(|i| !detached.contains(i)).count())
        }
        (None, false) => {
            ensure!(
                !has_appearance_rules,
                "tail material split requires the default draw layout"
            );
            let mut remaining: BTreeSet<_> = profile.attached_materials.iter().copied().collect();
            ensure!(
                remaining.len() == profile.attached_materials.len(),
                "duplicate tail materials"
            );
            let index = groups.len();
            let mut tail = MeshGroup {
                vertices: Vec::new(),
                strips: BTreeMap::new(),
            };
            for group in &mut *groups {
                let mut remap = BTreeMap::new();
                for &material in &profile.attached_materials {
                    let Some(strip) = group.strips.remove(&material) else {
                        continue;
                    };
                    ensure!(
                        remaining.remove(&material),
                        "tail material {material} spans multiple source objects"
                    );
                    let mut indices = Vec::with_capacity(strip.len());
                    for i in strip {
                        if i == u16::MAX {
                            indices.push(i);
                            continue;
                        }
                        let new = if let Some(&index) = remap.get(&i) {
                            index
                        } else {
                            let v = &group.vertices[usize::from(i)];
                            let index = u16::try_from(tail.vertices.len())?;
                            ensure!(index != u16::MAX, "too many tail vertices");
                            tail.vertices.push(mhgu_resource::model::Vertex {
                                position: v.position,
                                normal: v.normal,
                                uv: v.uv,
                                tangent: v.tangent,
                                bitangent: v.bitangent,
                                bones: v.bones,
                                weights: v.weights,
                            });
                            remap.insert(i, index);
                            index
                        };
                        indices.push(new);
                    }
                    tail.strips.insert(material, indices);
                }
                ensure!(
                    !group.strips.is_empty(),
                    "tail split removed all materials from an object"
                );
            }
            ensure!(remaining.is_empty(), "missing tail materials {remaining:?}");
            groups.push(tail);
            Ok(index)
        }
        _ => bail!("select one attached tail object or a set of attached materials"),
    }
}

pub(super) fn model_assets(
    name: &str,
    mut group: MeshGroup,
    names: &[String],
    material: Vec<u8>,
    carve_offset: [i16; 3],
    assets: &mut Vec<Asset>,
) -> Result<()> {
    // The child faces its landing point. Rebase the Frontier vertices from the
    // release joint into that frame, preserving their offset from the carve.
    let [x, y, z] = carve_offset.map(f32::from);
    let heading = Vec2::new(x, z)
        .try_normalize()
        .context("zero tail landing distance")?;
    let rotate = |p: Vec3| {
        Vec3::new(
            heading.y * p.x - heading.x * p.z,
            p.y,
            heading.x * p.x + heading.y * p.z,
        )
    };
    for v in &mut group.vertices {
        // 81F9164E places the detached model at ground + row[36] + 30.
        v.position = rotate(v.position + Vec3::new(-x, y + 30., -z));
        v.normal = rotate(v.normal);
    }
    let tail = format!("{name}_tail");
    assets.push(Asset {
        name: tail.clone(),
        kind: arc::MATERIAL,
        data: material,
    });
    assets.push(Asset {
        name: tail,
        kind: arc::MODEL,
        data: model::static_prop(&group, names)?,
    });
    Ok(())
}

// GU 70CB4 binds the option bank on the child. 74038 plays slot 1 and rescales
// its final Z to the horizontal landing distance. Supply a nonzero reference
// distance even for Frontier's immediate placement at the sever joint.
pub(super) fn motion(em: &str) -> Result<Asset> {
    let mut lmt = Writer::new(2)?;
    lmt.clip(
        1,
        2,
        &[Track {
            bone: 255,
            usage: Usage::RootTranslation,
            samples: vec![Vec4::ZERO, Vec4::Z],
        }],
    )?;
    Ok(Asset {
        kind: arc::MOTION,
        name: format!(r"enemy\em_option\mot\{em}_option"),
        data: lmt.finish(),
    })
}
