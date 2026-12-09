//! Shared Frontier emitter and particle mesh conversion.
#[path = "hunter_fx/native.rs"]
pub mod native;
#[path = "hunter_fx/sheet.rs"]
pub mod sheet;
use crate::model;
use anyhow::{Context, Result, ensure};
use mhf_resource::{
    fmod::{ADDRESS_WORD, FILTER_WORD, Fmod},
    image, pac,
};
use mhgu_resource::{
    arc::{self, Asset},
    tex,
};
use std::collections::{BTreeMap, btree_map::Entry};
const CHARGE_AURA_MESH: u16 = 66;
pub fn half(data: &[u8], at: usize) -> Result<u16> {
    Ok(u16::from_le_bytes(
        data.get(at..at + 2)
            .context("short effect record")?
            .try_into()?,
    ))
}

// The first generator in w00_000 uses mask 1. Use its EFL proof for our
// single-generator lists, including GU's attachment and lifetime defaults.
pub fn particle_proof(weapon: &[arc::Entry<'_>]) -> Result<[u8; 160]> {
    let pel = weapon
        .iter()
        .find(|e| e.kind == 0x5a525c16 && e.name == r"effect\pel\pl\w00_000")
        .context("missing great sword proof list")?
        .unpack()?;
    ensure!(
        pel.starts_with(b"PEL\0\x0f\0\0\0"),
        "unexpected native PEL version"
    );
    let mut tail = &pel[8..];
    for _ in 0..3 {
        let count = u32::from_le_bytes(tail.get(..4).context("short PEL group")?.try_into()?);
        tail = &tail[4..];
        for _ in 0..count {
            let (len, rest) = tail.split_first().context("short PEL name")?;
            let (name, rest) = rest
                .split_at_checked(usize::from(*len))
                .context("short PEL name")?;
            let (len, rest) = rest.split_first().context("short PEL script")?;
            let (_, rest) = rest
                .split_at_checked(usize::from(*len))
                .context("short PEL script")?;
            let (body, next) = rest.split_at_checked(160).context("short PEL record")?;
            tail = next;
            if name == br"effect\pl\w00\w00_000"
                && body[61] == 0
                && body[72..76] == 1u32.to_le_bytes()
            {
                return Ok(body.try_into()?);
            }
        }
    }
    anyhow::bail!("missing great sword EFL proof for generator 0")
}

pub fn srgb_to_linear_f32(s: f32) -> f32 {
    let s = s.clamp(0., 1.);
    if s <= 0.04045 {
        s / 12.92
    } else {
        ((s + 0.055) / 1.055).powf(2.4)
    }
}

pub fn srgb_to_linear_u8(c: u8) -> u8 {
    (srgb_to_linear_f32(f32::from(c) / 255.) * 255.).round() as u8
}

/// Convert sRGB RGB channels to linear space for GU's RGBA8_UNORM effect TEX,
/// keeping the alpha channel untouched.
pub fn linearize_rgba(src: &[u8]) -> Vec<u8> {
    let mut out = src.to_vec();
    for [r, g, b, _] in out.as_chunks_mut::<4>().0 {
        *r = srgb_to_linear_u8(*r);
        *g = srgb_to_linear_u8(*g);
        *b = srgb_to_linear_u8(*b);
    }
    out
}

fn charge_aura_texture(source: &image::Image) -> Result<Vec<u8>> {
    // The sprite has opaque near-black texels. Smoothly fade their coverage
    // between RGB intensities 12 and 96 while preserving the bright core.
    let mut rgba = source.rgba.clone();
    for [red, green, blue, alpha] in rgba.as_chunks_mut::<4>().0 {
        let intensity = f32::from((*red).max(*green).max(*blue));
        let t = ((intensity - 12.) / (96. - 12.)).clamp(0., 1.);
        let coverage = t * t * (3. - 2. * t);
        *alpha = (f32::from(*alpha) * coverage).round() as u8;
        *red = srgb_to_linear_u8(*red);
        *green = srgb_to_linear_u8(*green);
        *blue = srgb_to_linear_u8(*blue);
    }
    tex::rgba8_unmipped(source.width, source.height, &rgba)
}

pub fn mesh_assets(
    bytes: &[u8],
    images: &[u8],
    mrl: &[u8],
    playback: &native::Compiler,
    namespace: &str,
    mask_aura: bool,
    bindings: &mut String,
) -> Result<Vec<Asset>> {
    mesh_bank_assets(
        bytes,
        images,
        mrl,
        playback,
        namespace,
        mask_aura,
        bindings,
        0..usize::MAX,
    )
}

#[allow(clippy::too_many_arguments)]
pub fn mesh_bank_assets(
    bytes: &[u8],
    images: &[u8],
    mrl: &[u8],
    playback: &native::Compiler,
    namespace: &str,
    mask_aura: bool,
    bindings: &mut String,
    ids: core::ops::Range<usize>,
) -> Result<Vec<Asset>> {
    let model = Fmod::parse(bytes)?;
    let objects: Vec<_> = model.objects().collect();
    let mats: Vec<_> = model.materials().collect();
    let textures: Vec<_> = model.textures().collect();
    let mut atlases = BTreeMap::new();
    let mut assets = Vec::new();
    for &id in playback.meshes.range(ids.clone()) {
        let local = id - ids.start;
        let obj = *objects.get(local).context("missing effect mesh")?;
        let mut mesh = model::static_mesh(obj).with_context(|| format!("effect mesh {id}"))?;
        // The model converter uses OBJ-style flipped V for skinned assets.
        // Effect atlases retain the original top-down PNG orientation: flipping
        // V selects a different sprite, not a vertically mirrored copy.
        let original_uv = &obj.uvs().context("missing FX UV")?.values;
        for (vertex, uv) in mesh.vertices.iter_mut().zip(original_uv) {
            vertex.uv = glam::Vec2::from_array(*uv);
        }
        let render = model
            .rendering_block(local)?
            .context("missing FX render state")?;
        ensure!(
            render.words[FILTER_WORD] == 0,
            "unsupported FX texture filter"
        );
        let wrap = match render.words[ADDRESS_WORD] {
            0 => true,
            1 => false,
            mode => anyhow::bail!("unsupported FX texture addressing {mode}"),
        };
        let path = format!(r"effect\{namespace}\m{id}");
        let mut names = Vec::new();
        let mut material_atlases = Vec::new();
        let mut images_used = Vec::new();
        // FMOD stores colours as floating-point byte values (0..255).
        let mut colors = obj.colors().map(|c| {
            c.values
                .iter()
                .map(|rgba| rgba.map(|x| x / 255.))
                .collect::<Vec<_>>()
        });
        for (index, strip) in std::mem::take(&mut mesh.strips) {
            let mat = mats.get(index as usize).context("missing FX material")?;
            // MHF-Z 81013748 multiplies particle tint by material diffuse (color_10).
            if mat.color_10 != [0.; 4] && mat.color_10 != [1.; 4] {
                let buf = colors.get_or_insert_with(|| vec![[1.; 4]; mesh.vertices.len()]);
                let mut seen = vec![false; buf.len()];
                for &vi in &strip {
                    let vi = usize::from(vi);
                    if let Some(done) = seen.get_mut(vi)
                        && !*done
                    {
                        *done = true;
                        for (c, m) in buf[vi].iter_mut().zip(mat.color_10) {
                            *c *= m;
                        }
                    }
                }
            }
            mesh.strips.insert(u32::try_from(names.len())?, strip);
            let [ordinal] = mat.texture_indices.as_slice() else {
                anyhow::bail!("expected one effect atlas");
            };
            let img = textures
                .get(*ordinal as usize)
                .context("missing FX texture binding")?
                .image_id;
            let atlas = format!(r"effect\{namespace}\t{}", img as usize + ids.start);
            let png = match atlases.entry(img) {
                Entry::Occupied(entry) => entry.into_mut(),
                Entry::Vacant(entry) => {
                    let png = image::decode(&pac::member(images, img as usize)?)?;
                    let linear = linearize_rgba(&png.rgba);
                    assets.push(Asset {
                        name: atlas.clone(),
                        kind: arc::TEXTURE,
                        data: tex::rgba8_unmipped(png.width, png.height, &linear)?,
                    });
                    entry.insert(png)
                }
            };
            let material_atlas = if id == usize::from(CHARGE_AURA_MESH) && mask_aura {
                let masked_atlas = format!("{path}_alpha");
                assets.push(Asset {
                    name: masked_atlas.clone(),
                    kind: arc::TEXTURE,
                    data: charge_aura_texture(png)?,
                });
                masked_atlas
            } else {
                atlas
            };
            let name = model::material_name(index as usize);
            names.push(name);
            images_used.push(img);
            material_atlases.push(material_atlas);
            bindings.push_str(&format!("{id}\t{index}\t0\t{img}\n"));
        }
        assets.push(Asset {
            name: path.clone(),
            kind: arc::MATERIAL,
            data: mhgu_resource::mrl::effect_set(mrl, &names, &material_atlases, wrap)?,
        });
        if let Some(buf) = &mut colors {
            for rgba in buf {
                for ch in &mut rgba[..3] {
                    *ch = srgb_to_linear_f32(*ch);
                }
            }
        }
        assets.push(Asset {
            name: path,
            kind: arc::MODEL,
            data: mhgu_resource::model::static_colored(&mesh, &names, colors.as_deref())?,
        });
        for sheet in playback.sheets.iter().filter(|s| usize::from(s.mesh) == id) {
            let [img] = images_used.as_slice() else {
                anyhow::bail!("animated atlas spans multiple materials on FX mesh {id}");
            };
            let png = atlases.get(img).context("missing FX sheet image")?;
            let path = sheet.path(namespace);
            assets.push(Asset {
                name: path.clone(),
                kind: arc::TEXTURE,
                data: sheet.texture(&mut mesh, original_uv, png, wrap)?,
            });
            assets.push(Asset {
                name: path.clone(),
                kind: arc::MATERIAL,
                data: mhgu_resource::mrl::effect(mrl, &names[0], &path, false)?,
            });
            assets.push(Asset {
                name: path,
                kind: arc::MODEL,
                data: mhgu_resource::model::static_colored(&mesh, &names, colors.as_deref())?,
            });
        }
        for sheet in playback.tile_sheets.iter().filter(|s| usize::from(s.mesh) == id) {
            let [img] = images_used.as_slice() else {
                anyhow::bail!("animated atlas spans multiple materials on FX mesh {id}");
            };
            let png = atlases.get(img).context("missing FX sheet image")?;
            let path = sheet.path(namespace);
            assets.push(Asset {
                name: path.clone(),
                kind: arc::TEXTURE,
                data: sheet.texture(&mut mesh, original_uv, png)?,
            });
            assets.push(Asset {
                name: path.clone(),
                kind: arc::MATERIAL,
                data: mhgu_resource::mrl::effect(mrl, &names[0], &path, false)?,
            });
            assets.push(Asset {
                name: path,
                kind: arc::MODEL,
                data: mhgu_resource::model::static_colored(&mesh, &names, colors.as_deref())?,
            });
        }
    }
    Ok(assets)
}
