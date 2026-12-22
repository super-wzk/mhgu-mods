//! Private backport from super-wzk/mhgu-mods ede5fde308c021e2d3b2810a59f84e47855260ab.
//! crates/mhgu-resource/src/{mrl.rs,mrl/particle.rs,model.rs}.
//! Keep the common SDK and the skinned/stage material writers untouched.
use super::binary::Fields;
use mhgu_resource::{arc::TEXTURE, model::MeshGroup};
const ALBEDO: u32 = 0xcd06f371;
const APP_SHADER_PACKAGE: u32 = 0xb2d3_4c60;
const BS_BLEND_ALPHA: u32 = 0x23ba_f188; // BSBlendAlpha (SRC_ALPHA, INV_SRC_ALPHA)
const CB_MATERIAL_HASH: u32 = 0x6c80_1214; // CBMaterial constant buffer (floats 8..15 = UV0 matrix)
const DS_ZTEST_WRITE: u32 = 0xb813_91b9; // DSZTestWrite (Z-test + Z-write)
const FEAT_TRANSPARENCY_ALPHA: u32 = 0x8e54_a573; // FTransparencyAlpha (MaterialStd)
const GLOBALS: u32 = 0x7b2c_216d;
const MAT_STAGE_STD: u32 = 0x5fb0_ebe4; // nDraw::MaterialStd (lit stage terrain and particles)
const RS_MESH: u32 = 0x108c_f1c2; // RSMesh (cull back)
const RS_MESH_CN: u32 = 0x9233_31d0; // RSMeshCN (cull none / two-sided)
const SAMPLER_ALBEDO_HASH: u32 = 0xcaa7_9222; // SSAlbedoMap (wrap)
const SPECULAR: u32 = 0x0ed1b385;
fn shader(index: u32, name: &str) -> u32 {
    (!crc32fast::hash(name.as_bytes()) << 12) | index
}

use anyhow::{Result, ensure};

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[allow(dead_code)]
pub enum EffectCull {
    None,
    Front,
    Back,
}

impl EffectCull {
    fn state(self) -> u32 {
        match self {
            Self::None => RS_MESH_CN,
            Self::Front => shader(0x1cf, "RSMeshCF"),
            Self::Back => RS_MESH,
        }
    }
}

/// A model draw binds one atlas. The emitter supplies its own animated tint,
/// blend state, fog and depth fade when GU submits the draw.
pub struct EffectMaterial<'a> {
    pub name: &'a str,
    pub atlas: String,
    pub wrap: bool,
    pub cull: EffectCull,
    /// Texture multiplier (RGB) and material opacity (A).
    pub color: [f32; 4],
    /// Added to vertex RGB before modulation by the texture and emitter.
    pub emission: [f32; 3],
}

const COMMAND_COUNT: usize = 27;
const MATERIAL_OFFSET: usize = (COMMAND_COUNT * 12).next_multiple_of(16);
const GLOBALS_OFFSET: usize = MATERIAL_OFFSET + 128;
const BLOCK_SIZE: usize = GLOBALS_OFFSET + 320;

fn commands(texture: u32, wrap: bool) -> [[u32; 3]; COMMAND_COUNT] {
    let bind = |kind, key: u32, value| [(key << 20) | kind, value, key];
    let feature = |key, value| bind(0, key, value);
    let unchanged = |key| feature(key, key);
    let primary = shader(0x5c2, "FUVPrimary");
    let sampler = if wrap {
        shader(0x17e, "SSWrapLinear")
    } else {
        shader(0x184, "SSClampLinear")
    };
    let specular = shader(0x235, "SSSpecularMap");
    [
        unchanged(shader(0x65f, "FVertexDisplacement")),
        feature(
            shader(0x5ef, "FUVTransformPrimary"),
            shader(0x5ec, "FUVTransformOffset"),
        ),
        bind(1, CB_MATERIAL_HASH, MATERIAL_OFFSET as u32),
        feature(
            shader(0x5f0, "FUVTransformSecondary"),
            shader(0x5ed, "FUVTransformOffset2"),
        ),
        unchanged(shader(0x5f1, "FUVTransformUnique")),
        feature(
            shader(0x5f2, "FUVTransformExtend"),
            shader(0x5ee, "FUVTransformOffset3"),
        ),
        unchanged(shader(0x588, "FOcclusion")),
        unchanged(shader(0x590, "FBump")),
        feature(shader(0x57d, "FAlbedo"), shader(0x57e, "FAlbedoMap")),
        bind(1, GLOBALS, GLOBALS_OFFSET as u32),
        bind(3, ALBEDO, texture),
        bind(2, SAMPLER_ALBEDO_HASH, sampler),
        feature(shader(0x57b, "FUVAlbedoMap"), primary),
        feature(shader(0x572, "FTransparency"), FEAT_TRANSPARENCY_ALPHA),
        unchanged(shader(0x5e4, "FShininess")),
        unchanged(shader(0x569, "FLighting")),
        unchanged(shader(0x567, "FBRDF")),
        feature(
            shader(0x5a7, "FDiffuse"),
            shader(0x5c0, "FDiffuseVertexColorMD"),
        ),
        feature(shader(0x5de, "FSpecular"), shader(0x5df, "FSpecularMap")),
        unchanged(shader(0x5d7, "FReflect")),
        bind(3, SPECULAR, 0),
        bind(2, specular, specular),
        feature(shader(0x5db, "FUVSpecularMap"), primary),
        unchanged(shader(0x5dd, "FChannelSpecularMap")),
        feature(shader(0x5d3, "FFresnel"), shader(0x5d4, "FFresnelSchlick")),
        // This permutation makes C90B50 bind CBPrimEflEmu even if emission is black.
        feature(
            shader(0x5e8, "FEmission"),
            shader(0x5ea, "FEmissionConstantEflEmu"),
        ),
        unchanged(shader(0x5f3, "FDistortion")),
    ]
}

fn write_block(out: &mut Vec<u8>, material: &EffectMaterial<'_>, texture: u32) {
    let start = out.len();
    for cmd in commands(texture, material.wrap) {
        for field in cmd {
            out.u32(field);
        }
    }
    out.align(16);
    // C90B50 multiplies CBMaterial.fDiffuseColor into CBPrimEflEmu.
    // Keep it neutral and tint only once via $Globals.fAlbedoColor.
    let [r, g, b, opacity] = material.color;
    out.floats([1., 1., 1., opacity]);
    out.floats([1., 1., 1., 10.]); // fReflectiveColor, fTransparencyVolume
    for _ in 0..3 {
        out.floats([1., 0., 0., 0., 0., 1., 0., 0.]); // identity UV transforms
    }
    debug_assert_eq!(out.len(), start + GLOBALS_OFFSET);
    // Only the active registers of this permutation are populated. The
    // unbound specular map contributes zero even in the fog variants.
    out.floats([0., r, g, b]); // fAlphaClipThreshold, fAlbedoColor
    out.resize(start + GLOBALS_OFFSET + 160, 0);
    out.floats([1.; 4]); // fFresnelSchlick, fFresnelSchlickRGB
    out.floats([0., 0., 0., 16.]); // fSpecularColor, fShininess
    out.floats(material.emission);
    out.resize(start + BLOCK_SIZE, 0);
}

/// Write the texture table, draw records and constant buffers in material order.
pub fn encode_effects(materials: &[EffectMaterial<'_>]) -> Result<Vec<u8>> {
    ensure!(
        (1..=4096).contains(&materials.len()),
        "invalid particle material count"
    );
    let count = materials.len() as u32;
    let rows = 28 + 76 * materials.len();
    let mut out = b"MRL\0".to_vec();
    for field in [0x22, count, count, APP_SHADER_PACKAGE, 28, rows as u32] {
        out.u32(field);
    }
    for material in materials {
        let path = &material.atlas;
        ensure!(
            !path.is_empty() && path.len() < 64 && path.is_ascii() && !path.contains('\0'),
            "invalid particle texture path {path:?}"
        );
        out.u32(TEXTURE);
        out.u32(0);
        out.u32(0);
        out.extend_from_slice(path.as_bytes());
        out.resize(out.len() + 64 - path.len(), 0);
    }
    out.resize(rows + 60 * materials.len(), 0);
    out.align(16);
    for (i, material) in materials.iter().enumerate() {
        ensure!(
            !material.name.is_empty() && material.name.len() < 128 && !material.name.contains('\0'),
            "invalid particle material name {:?}",
            material.name
        );
        ensure!(
            material
                .color
                .iter()
                .chain(&material.emission)
                .all(|v| v.is_finite()),
            "nonfinite particle color for {}",
            material.name
        );
        let row = rows + 60 * i;
        out.patch(row, MAT_STAGE_STD);
        out.patch(row + 4, !crc32fast::hash(material.name.as_bytes()));
        out.patch(row + 8, BLOCK_SIZE as u32);
        out.patch(row + 12, BS_BLEND_ALPHA);
        out.patch(row + 16, DS_ZTEST_WRITE);
        out.patch(row + 20, material.cull.state());
        out.patch(row + 24, COMMAND_COUNT as u32);
        out.patch(row + 28, 0x9190_0000); // translucent model-particle pass
        out.patch(row + 52, out.len() as u32);
        write_block(&mut out, material, i as u32 + 1);
    }
    Ok(out)
}

/// The particle shader decodes UNORM8 x as x / (1.001 - x) for RGB.
/// Invert that operation for linear colors and pass alpha through unchanged.
pub fn particle_rgba([r, g, b, a]: [f32; 4]) -> [u8; 4] {
    let [r, g, b] = [r, g, b].map(|c| {
        let c = c.clamp(0., 1.);
        (255. * 1.001 * c / (1. + c)).round() as u8
    });
    [r, g, b, (255. * a.clamp(0., 1.)).round() as u8]
}


// The pinned writer builds the same IANonSkinBC layout, but its public
// API clamps RGB to 127. Preserve geometry, normals and baked sheet UVs.
pub fn particle_mesh(
    mesh: &MeshGroup,
    names: &[String],
    colors: Option<&[[u8; 4]]>,
) -> Result<Vec<u8>> {
    let mut data = mhgu_resource::model::static_colored(mesh, names, None)?;
    let field = |at| u32::from_le_bytes(data[at..at + 4].try_into().unwrap()) as usize;
    let count = mesh.vertices.len();
    let (start, end) = (field(52), field(56));
    ensure!(field(12) == count && start + count * 24 == end && end <= data.len(),
            "unexpected particle vertex layout");
    ensure!(colors.is_none_or(|c| c.len() == count), "particle color count mismatch");
    let neutral = particle_rgba([1.; 4]);
    for (i, vertex) in data[start..end].chunks_exact_mut(24).enumerate() {
        vertex[20..24].copy_from_slice(&colors.map_or(neutral, |c| c[i]));
    }
    Ok(data)
}
