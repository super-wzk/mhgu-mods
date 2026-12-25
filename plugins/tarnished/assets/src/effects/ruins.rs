//! The original FXR 450115 config 3 draws a trail along the weapon.
//! GU can follow the wrist rigidly because the sword does not deform.
use crate::asset;
use anyhow::Result;
use glam::{Vec2, Vec3};
use mhgu_resource::{
    arc::{self, Asset},
    model::{self, MeshGroup, Vertex},
    mrl,
    particle::{self, Blend, Key, Orientation, Template},
};
use std::collections::BTreeMap;

pub(super) const CHARGE: u32 = crate::motion::WAVE_HIT as u32 - 24;

pub(super) fn blade_arc(
    axis: Vec3,
    atlas: &str,
    template: &Template,
    assets: &mut Vec<Asset>,
) -> Result<String> {
    let path = r"er\tarnished_fx_ruins\blade";
    let name = "blade";
    let material = mrl::EffectMaterial {
        name,
        atlas: atlas.to_owned(),
        wrap: false,
        cull: mrl::EffectCull::None,
        color: [1.; 4],
        emission: [0.; 3],
    };
    assets.push(asset(
        path,
        arc::MATERIAL,
        mrl::encode_effects(&[material])?,
    ));
    let mut vertices = Vec::new();
    let mut indices = Vec::new();
    // Distribute four strips around the actual FLVER 300 -> 301 axis.
    // The stone blade is thick, so wrap the arcs around its exterior.
    let (a, b) = axis.normalize().any_orthonormal_pair();
    for (side, lift) in [(a, b), (-a, -b), (b, -a), (-b, a)] {
        if !indices.is_empty() {
            indices.push(u16::MAX);
        }
        for i in 0..=8 {
            let u = i as f32 / 8.;
            let envelope = (u * 5.).min((1. - u) * 5.).min(1.);
            let center = axis * u + lift * (13. + 12. * envelope);
            for v in [0., 1.] {
                indices.push(vertices.len() as u16);
                vertices.push(Vertex {
                    position: center + side * ((v - 0.5) * (18. + 30. * envelope)),
                    normal: lift,
                    uv: Vec2::new(u, v / 16.),
                    tangent: axis.normalize(),
                    bitangent: side,
                    bones: [0; 4],
                    weights: [1., 0., 0., 0.],
                });
            }
        }
    }
    let mesh = MeshGroup {
        vertices,
        strips: BTreeMap::from([(0, indices)]),
    };
    assets.push(asset(
        path,
        arc::MODEL,
        model::particle_mesh(&mesh, &[name.into()], None)?,
    ));
    // Advance the lightning atlas every two frames (FXR action 300).
    let keys = (0..=CHARGE)
        .map(|frame| {
            let strength = (frame as f32 / 9.).min(1.);
            Key {
                frame,
                position: [0.; 3],
                rotation: [0.; 3],
                scale: [1.; 3],
                color: [190, 139, 255, (strength * 220.) as u8],
                uv: [0., ((frame / 2) % 16) as f32 / 16.],
            }
        })
        .collect::<Vec<_>>();
    let efl = template.emit_oriented(path, Blend::Add, Orientation::World, 1, 0, &keys)?;
    assets.push(asset(path, particle::EFL, efl));
    Ok(path.into())
}
