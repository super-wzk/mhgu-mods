//! Vita 81FF1CE8. The two normal discharge controllers use model draws
//! from the monster's own mesh bank, outside the PAC emitter catalogue.
use super::{Blend, ParticleCompiler, Vita, model};
use anyhow::{Context, Result, ensure};
use std::fmt::Write;

pub fn append(compiler: &mut ParticleCompiler, vita: &Vita<'_>, names: &mut String) -> Result<()> {
    // selector, mesh, lifetime, low facing flags, rotation, scale, colour, V
    let specs = [
        (14, 21, 12, 0, 0x3eac, 0x3ed0, 0x3ef4, 0x3f08),
        (18, 18, 6, 2, 0x4054, 0x4078, 0x40ac, 0),
        (19, 21, 12, 0, 0x40cc, 0x40f0, 0x4114, 0x4130),
        (20, 6, 6, 2, 0x4144, 0x4168, 0x418c, 0),
        (21, 9, 12, 2, 0x41a0, 0x41c4, 0x41f8, 0),
        (22, 0, 6, 1, 0x4214, 0x4238, 0x425c, 0),
        (35, 27, 10, 0, 0x47f4, 0x4818, 0x483c, 0x4858),
        (36, 8, 8, 0, 0x486c, 0x4890, 0x48c4, 0),
        (37, 0, 16, 1, 0x48e0, 0x4904, 0x4938, 0),
        (38, 1, 8, 1, 0x4954, 0x4978, 0x49ac, 0),
        (39, 2, 16, 1, 0x49c8, 0x49ec, 0x4a20, 0),
        (40, 7, 8, 1, 0x4a3c, 0x4a60, 0x4a94, 0),
        (41, 24, 16, 1, 0x4ab0, 0x4ad4, 0x4af8, 0),
        (42, 11, 4, 1, 0x4b14, 0x4b38, 0x4b5c, 0),
        (43, 6, 10, 2, 0x4b7c, 0x4ba0, 0x4be4, 0),
        (87, 11, 4, 1, 0x4590, 0x45b4, 0x45d8, 0),
        (89, 7, 12, 0, 0x4c00, 0x4c24, 0x4c58, 0),
        (90, 2, 16, 0, 0x4c74, 0x4c98, 0x4ccc, 0),
        (93, 1, 16, 0, 0x4c74, 0x4c98, 0x4ce8, 0),
    ];
    const BASE: u32 = 0x82c90000;
    for (selector, mesh, life, facing, rot, size, color, v) in specs {
        let choices: &[u8] = match selector {
            18 => vita
                .at(BASE + 0x40c8)?
                .get(..3)
                .context("short model list")?,
            42 => vita
                .at(BASE + 0x4b78)?
                .get(..2)
                .context("short model list")?,
            87 => vita
                .at(BASE + 0x45f4)?
                .get(..2)
                .context("short model list")?,
            _ => core::slice::from_ref(&mesh),
        };
        ensure!(
            choices[0] == mesh,
            "unexpected model list for selector {selector}"
        );
        let scale = vita.vector_track(BASE + size)?;
        let colors = vita.color_track(BASE + color)?;
        let mut rotation = vita.vector_track(BASE + rot)?;
        if rotation.iter().all(|(_, r)| *r == [0.; 3]) {
            rotation.clear();
        }
        let mut uv = Vec::new();
        if v != 0 {
            for (t, value) in vita.scalar_track(BASE + v)? {
                uv.push((t, [0., value, 0.]));
            }
        }
        let mut routes = Vec::new();
        for &object in choices {
            let mut layer = model(
                1,
                object.into(),
                life,
                &scale,
                &colors,
                Blend::ReverseSubtract,
            );
            layer.camera_facing = facing == 1;
            // 81FF9EE2 applies selector 39's (0,0,300) in camera space.
            let depth = if selector == 39 { 300. } else { 0. };
            routes.push(compiler.model_particle_with_tracks(
                layer,
                &rotation,
                &uv,
                facing == 2,
                depth,
            )?);
        }
        writeln!(
            names,
            "pub const FX_COMMON_BLAST_{selector}:[usize;{}]={routes:?};",
            routes.len()
        )?;
    }
    Ok(())
}
