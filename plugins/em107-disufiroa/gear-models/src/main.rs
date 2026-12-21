//! Retain source weights, strip order and material indices. Both arms of
//! w17 use the complete original skeleton, as in the Tonfa port.
use anyhow::{Result, ensure};
use glam::Mat4;
use mhfz_resource::{
    fmod::Fmod,
    model::{TextureV, convert_part, extract_mesh, material_name},
    rig::Rig,
};
use mhgu_resource::model::{Bone, MeshGroup, encode_with_ids};
use std::{env, fs, path::Path};

fn skeleton(path: &Path) -> Result<(Vec<Bone>, Vec<u8>)> {
    let b = fs::read(path)?;
    let n = u16::from_le_bytes([b[6], b[7]]) as usize;
    let mut joints: Vec<Bone> = vec![];
    let mut ids = vec![];
    for i in 0..n {
        let p = 132 + 24 * i;
        ids.push(b[p]);
        let parent = (b[p + 1] != 255).then_some(b[p + 1]);
        let m = 132 + 24 * n + 64 * i;
        let local = Mat4::from_cols_array(&std::array::from_fn(|k| {
            f32::from_le_bytes(b[m + k * 4..m + k * 4 + 4].try_into().unwrap())
        }));
        let world = parent.map_or(local, |j| joints[j as usize].world * local);
        joints.push(Bone {
            parent,
            local,
            world,
        });
    }
    Ok((joints, ids))
}
fn main() -> Result<()> {
    let args: Vec<_> = env::args().collect();
    let dir = Path::new(&args[1]);
    let out = Path::new(&args[2]);
    let name = args[3].as_str();
    let rig = Rig::parse(&fs::read(dir.join("rig.fskl"))?)?;
    let bytes = fs::read(out.join("input.fmod"))?;
    if name == "wh673" {
        ensure!(rig.roots.len() == 2);
        for (i, r) in rig.roots.iter().enumerate() {
            fs::write(
                out.join(format!("{i}.mod")),
                convert_part(&bytes, &rig, TextureV::Source, Some(*r))?,
            )?;
        }
        return Ok(());
    }
    let f = Fmod::parse(&bytes)?;
    let mats: Vec<_> = f
        .materials()
        .enumerate()
        .map(|(i, _)| material_name(i))
        .collect();
    let mut total = 0;
    for hand in 0..=usize::from(!matches!(name, "wg681" | "wg683")) {
        let (mut bones, ids) = skeleton(&out.join(format!("base{hand}.mod")))?;
        // The FZ rig has an extra attachment root. GU's player already
        // provides it. Keep the GU logical slots and rest scale, with the
        // hinge translations of this exact model, not the donor mesh.
        if hand == 0 {
            ensure!(ids == [0, 1, 2] && bones[0].parent.is_none());
            let count = if name == "wi271" { 2 } else { 3 };
            for i in 1..count {
                let joint = &rig.joints[i + 1];
                let parent = joint.parent.unwrap() - 1;
                ensure!(bones[i].parent.map(usize::from) == Some(parent) && parent < i);
                bones[i].local.w_axis = joint.pos.extend(1.);
                bones[i].world = bones[parent].world * bones[i].local;
            }
        }
        let mut parts = vec![];
        for (object, o) in f.objects().enumerate() {
            let group = extract_mesh(o, Some(&rig), TextureV::Flip)?;
            let off = |m: u32| match name {
                "wi271" => object >= 2,
                "wg685" => matches!(m, 0 | 5),
                "wg687" => matches!(m, 0 | 4),
                _ => false,
            };
            let mut strips = group.strips;
            strips.retain(|&m, _| off(m) == (hand == 1));
            if strips.is_empty() {
                continue;
            }
            let mut remap = vec![u16::MAX; group.vertices.len()];
            for ix in strips.values().flatten().filter(|&&v| v != u16::MAX) {
                remap[*ix as usize] = 0;
            }
            let mut vertices = vec![];
            for (index, mut v) in group.vertices.into_iter().enumerate() {
                if remap[index] == u16::MAX {
                    continue;
                }
                remap[index] = vertices.len().try_into()?;
                for k in 0..4 {
                    let src = v.bones[k];
                    v.bones[k] = if hand == 1 {
                        0
                    } else {
                        ensure!((1..=3).contains(&src), "unexpected joint {src} in {name}");
                        src - 1
                    };
                    ensure!((v.bones[k] as usize) < bones.len());
                }
                vertices.push(v);
            }
            for ix in strips.values_mut().flatten().filter(|v| **v != u16::MAX) {
                *ix = remap[*ix as usize];
            }
            total += strips.len();
            parts.push(MeshGroup { vertices, strips });
        }
        ensure!(!parts.is_empty());
        fs::write(
            out.join(format!("{hand}.mod")),
            encode_with_ids(&bones, &parts, &mats, &ids)?,
        )?;
    }
    ensure!(total == mats.len());
    Ok(())
}
