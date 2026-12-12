// Single-model front end for knivesphere's mhxr2mhgu converter.
// Use exactly the same mesh selection and coordinate conversion as the w18 pack.
#[path = "../mhxr2mhgu/src/mod_v5.rs"]
mod mod_v5;
#[path = "../mhxr2mhgu/src/tex_v9.rs"]
mod tex_v9;

use anyhow::{Context, Result, ensure};
use mhgu_resource::{arc::{self, Asset}, mrl, tex};
use std::{env, fs, path::PathBuf};

fn main() -> Result<()> {
    let args: Vec<PathBuf> = env::args_os().skip(1).map(PathBuf::from).collect();
    ensure!(args.len() == 4, "usage: moru-axe-model MOD BM.tex em030_00.arc OUTPUT.arc");
    let mesh = mod_v5::convert(&fs::read(&args[0])?)?;
    let img = tex_v9::decode(&fs::read(&args[1])?)?;
    ensure!(mesh.bone_count == 6 && mesh.vertex_count == 2472, "unexpected axe geometry: {} bones, {} vertices", mesh.bone_count, mesh.vertex_count);
    let raw = fs::read(&args[2])?;
    let template = arc::entries(&raw)?.into_iter()
        .find(|e| e.kind == arc::MATERIAL && e.name.ends_with(r"\mod\em030_00"))
        .context("missing GU material template")?.unpack()?;
    let base = r"weapon\xr\moru\acaxe015";
    let paths = [format!("{base}_BM"), format!("{base}_spec")];
    let cutout = img.rgba.chunks_exact(4).any(|p| p[3] < 128);
    let materials: Vec<_> = mesh.material_names.into_iter()
        .map(|name| mrl::Material { name, albedo: 0, cutout }).collect();
    let mrl = mrl::encode(&template, &paths, &materials, 1)?;
    let [bm, spec] = paths;
    let assets = [
        Asset { name: bm, kind: arc::TEXTURE, data: tex::rgba8(img.width, img.height, &img.rgba)? },
        Asset { name: spec, kind: arc::TEXTURE, data: tex::rgba8(1, 1, &[0, 0, 0, 255])? },
        Asset { name: base.into(), kind: arc::MATERIAL, data: mrl },
        Asset { name: base.into(), kind: arc::MODEL, data: mesh.mod_bytes },
    ];
    fs::write(&args[3], arc::encode(&assets)?)?;
    Ok(())
}
