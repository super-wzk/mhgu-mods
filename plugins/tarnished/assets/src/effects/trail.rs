//! Approximate FXR 450861's live 10012 strips with delayed GU world meshes.
use crate::{asset, motion::BakedMotions, source::Player};
use anyhow::{Context, Result, ensure};
use eldenring_resource::{
    fxr::Fxr,
    tpf::{Dds, Tpf},
};
use glam::{Vec2, Vec3};
use mhgu_resource::{
    arc::{self, Asset},
    model::{self, MeshGroup, Vertex},
    mrl,
    particle::{self, Blend, Key, Orientation, Template},
    tex,
};
use std::collections::BTreeMap;

const SECTIONS: usize = 3;
const PREFIX: &str = r"er\tarnished_fx_rivers";

// Config, tint, radial extent (outer and inner edge measured from the grip).
// The gradient, bright rim and streaks share a sweep, but have distinct UVs.
const STRIPS: [(usize, [u8; 3], [f32; 2]); 3] = [
    (7, [155, 4, 12], [1.75, 0.15]),
    (9, [255, 48, 35], [1.66, 0.65]),
    (11, [244, 14, 25], [1.84, 0.55]),
];

fn atlas(source: &Player, fx: &Fxr<'_>, config: usize, assets: &mut Vec<Asset>) -> Result<String> {
    let id = super::trail_texture(fx, config)?;
    let file = format!("s{id:05}_a.tpf");
    let tpf = Tpf::parse(source.sfx.get(&file).with_context(|| file.clone())?)?;
    let dds = Dds::parse(tpf.textures.first().context("missing trail DDS")?.data)?;
    let path = format!(r"{PREFIX}\trail{id}");
    assets.push(asset(
        &path,
        arc::TEXTURE,
        tex::rgba8_unmipped(dds.header.width, dds.header.height, &dds.rgba8()?)?,
    ));
    Ok(path)
}

fn ribbon(name: &str, sweep: &[[Vec3; 2]], section: usize, radii: [f32; 2]) -> Result<Vec<u8>> {
    let mut vertices = Vec::new();
    let mut colors = Vec::new();
    let end = sweep.len() - 1;
    let first = section * end / SECTIONS;
    let last = (section + 1) * end / SECTIONS;
    // Interpolate the blade direction on the sphere: even at 60 Hz a fast
    // cut can rotate more than 60 degrees between consecutive samples.
    for sample in first * 4..=last * 4 {
        let i = (sample / 4).min(end - 1);
        let t = (sample - i * 4) as f32 / 4.;
        let [a, b] = sweep[i];
        let [c, d] = sweep[i + 1];
        let grip = a.lerp(c, t);
        let shaft = (b - a).slerp(d - c, t);
        let u = sample as f32 / (end * 4) as f32;
        let fade = (u * 6.).min((1. - u) * 6.).min(1.);
        // Keep the rear wind-up faint and the extended edge within the
        // forward reach of the hit. Preserve the angle down to the ground.
        let fade = fade * ((grip.z + shaft.z + 30.) / 90.).clamp(0., 1.);
        let mut outer = radii[0];
        if shaft.z > 0. {
            outer = outer.min((290. - grip.z) / shaft.z);
        }
        if shaft.y < 0. {
            outer = outer.min((1. - grip.y) / shaft.y);
        }
        for (row, radius) in [outer, radii[1].min(outer)].into_iter().enumerate() {
            let position = grip + shaft * radius;
            vertices.push(Vertex {
                position,
                normal: Vec3::Z,
                uv: Vec2::new(u, row as f32),
                tangent: Vec3::X,
                bitangent: Vec3::Y,
                bones: [0; 4],
                weights: [1., 0., 0., 0.],
            });
            colors.push(model::particle_rgba([1., 1., 1., fade]));
        }
    }
    let strip = (0..vertices.len() as u16).collect();
    let mesh = MeshGroup {
        vertices,
        strips: BTreeMap::from([(0, strip)]),
    };
    model::particle_mesh(&mesh, &[name.to_owned()], Some(&colors))
}

pub(super) fn append(
    source: &Player,
    motion: &BakedMotions,
    template: &Template,
    assets: &mut Vec<Asset>,
    paths: &mut Vec<String>,
    routes: &mut Vec<u8>,
) -> Result<()> {
    ensure!(
        routes.len() == 4 * crate::motion::FIRST_TRAIL,
        "unexpected blood trail route"
    );
    let fx = Fxr::parse(&source.sfx["f000450861.fxr"])?;
    let atlases = STRIPS
        .iter()
        .map(|&(cfg, ..)| atlas(source, &fx, cfg, assets))
        .collect::<Result<Vec<_>>>()?;
    for sweep in &motion.trails {
        routes.extend((paths.len() as u16).to_le_bytes());
        routes.extend(((SECTIONS * STRIPS.len()) as u16).to_le_bytes());
        for section in 0..SECTIONS {
            let delay = (section * (sweep.len() - 1) / SECTIONS) as u32;
            for (&(config, [r, g, b], radii), texture) in STRIPS.iter().zip(&atlases) {
                let id = paths.len();
                let name = format!("fx{id}");
                let path = format!(r"{PREFIX}\{name}");
                let material = mrl::EffectMaterial {
                    name: &name,
                    atlas: texture.clone(),
                    wrap: false,
                    cull: mrl::EffectCull::None,
                    color: [1.; 4],
                    emission: [0.; 3],
                };
                assets.push(asset(
                    &path,
                    arc::MATERIAL,
                    mrl::encode_effects(&[material])?,
                ));
                assets.push(asset(
                    &path,
                    arc::MODEL,
                    ribbon(&name, sweep, section, radii)?,
                ));
                let blend = if config == 9 {
                    Blend::Add
                } else {
                    Blend::Alpha
                };
                let keys = [(0, 150), (1, 235), (3, 180), (7, 0)].map(|(frame, alpha)| Key {
                    frame,
                    position: [0.; 3],
                    rotation: [0.; 3],
                    scale: [1.; 3],
                    color: [r, g, b, alpha],
                    uv: [0.; 2],
                });
                let efl =
                    template.emit_oriented(&path, blend, Orientation::World, 1, delay, &keys)?;
                let emitter = format!(r"{PREFIX}\e{id}");
                assets.push(asset(&emitter, particle::EFL, efl));
                paths.push(emitter);
            }
        }
    }
    Ok(())
}
