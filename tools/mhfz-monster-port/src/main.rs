//! Convert a profile-selected standard-detail Frontier monster to GU 1.4.
mod appearance;
mod behavior;
mod bindings;
mod body_phases;
mod combat;
mod effects;
mod gathering;
mod legacy_ai;
mod motion;
mod sound;
mod tail;
use anyhow::{Context, Result, ensure};
use clap::Parser;
use glam::{Vec2, Vec3};
use mhf_resource::{
    fmod::{Component, Fmod, Object},
    image, pac,
    rig::Rig,
};
use mhgu_resource::{
    arc::{self, Asset},
    model::{self, Bone, MeshGroup, Vertex},
    mrl, tex,
};
use std::{
    collections::BTreeMap,
    fs,
    path::{Path, PathBuf},
};

#[derive(Parser)]
#[command(
    about = "Convert standard-detail Frontier monster resources and supported Vita selectors to GU ARC and SDK bindings"
)]
struct Args {
    #[arg(long)]
    profile: PathBuf,
    #[arg(long)]
    dat: PathBuf,
    #[arg(long)]
    romfs: PathBuf,
    #[arg(long)]
    output: PathBuf,
    #[arg(long)]
    vita: Option<PathBuf>,
    /// Python with Unicorn 2 for Vita action tracing.
    #[arg(long, default_value = "python3")]
    python: PathBuf,
}
#[derive(serde::Deserialize)]
#[serde(deny_unknown_fields)]
struct Profile {
    target: u8,
    #[serde(default)]
    target_variant: u8,
    pac: String,
    model_member: usize,
    #[serde(default)]
    detached_objects: Vec<usize>,
    appearance: Option<appearance::Profile>,
    body_phases: Option<body_phases::Profile>,
    tail: Option<tail::Profile>,
    gathering: Option<gathering::Profile>,
    textures_member: usize,
    motion_member: usize,
    motion_groups: Option<Vec<usize>>,
    #[serde(default)]
    synchronized_motion_tags: Vec<u16>,
    #[serde(default)]
    omitted_motion_slots: Vec<usize>,
    root: usize,
    tag: u16,
    #[serde(default)]
    root_motion: bool,
    behavior: Option<Behavior>,
    legacy_ai: Option<legacy_ai::Profile>,
    combat: Option<combat::Profile>,
    effects: Option<effects::Profile>,
    sound: Option<sound::Profile>,
}
#[derive(serde::Deserialize)]
#[serde(deny_unknown_fields)]
struct Behavior {
    source: u8,
    selector: usize,
    ai_descriptor: u32,
    distances: u32,
    actor_vtable: u32,
    motion_table: u32,
    variant: u8,
    selector_action: Option<(u8, u8)>,
    opening: Option<Opening>,
    #[serde(default)]
    initial_actor_bytes: Vec<(u16, u8)>,
    #[serde(default)]
    directional_actions: Vec<(u8, u8)>,
    #[serde(default)]
    runtime_actions: Vec<(u8, u8)>,
    #[serde(default)]
    allow_partial_traces: bool,
}
#[derive(serde::Deserialize)]
#[serde(deny_unknown_fields)]
struct Opening {
    action: (u8, u8),
    wait_clip: u16,
}
fn mesh(object: &Object<'_>, rig: &Rig) -> Result<MeshGroup> {
    object.validate_geometry()?;
    let positions = &object.positions().context("missing positions")?.values;
    let normals = &object.normals().context("missing normals")?.values;
    let uvs = &object.uvs().context("missing UVs")?.values;
    let weights = &object.weights().context("missing weights")?.vertices;
    let mut palette = None;
    let mut materials = None;
    let mut assignment = None;
    for component in &object.components {
        match component {
            Component::BoneMap(v) => palette = Some(&v.values),
            Component::MaterialList(v) => materials = Some(&v.values),
            Component::MaterialMap(v) => assignment = Some(&v.values),
            _ => {}
        }
    }
    let palette = palette.context("missing bone palette")?;
    let materials = materials.context("missing material palette")?;
    let assignment = assignment.context("missing strip materials")?;
    let mut vertices = Vec::with_capacity(positions.len());
    for (i, &point) in positions.iter().enumerate() {
        let influences = &weights[i].influences;
        ensure!(
            (1..=4).contains(&influences.len()),
            "unrepresentable skin influences"
        );
        let mut bones = [0; 4];
        let mut normalized = [0.; 4];
        for (slot, w) in influences.iter().enumerate() {
            let id = palette
                .get(w.bone_index as usize)
                .context("invalid bone palette index")?;
            bones[slot] = (*rig
                .by_id
                .get(&u16::try_from(*id)?)
                .context("missing bone")?)
            .try_into()?;
            ensure!(
                w.weight.is_finite() && w.weight >= 0.,
                "invalid skin weight"
            );
            normalized[slot] = w.weight / 100.;
        }
        ensure!(
            (normalized.iter().sum::<f32>() - 1.).abs() < 1e-4,
            "invalid weight sum"
        );
        vertices.push(Vertex {
            position: Vec3::from_array(point),
            normal: Vec3::from_array(normals[i]).normalize_or_zero(),
            uv: Vec2::from_array(uvs[i]),
            bones,
            weights: normalized,
            tangent: Vec3::ZERO,
            bitangent: Vec3::ZERO,
        });
    }
    let faces = object.faces().context("missing geometry")?;
    let mut strips: BTreeMap<u32, Vec<u16>> = BTreeMap::new();
    ensure!(
        assignment.len() == faces.strips().count(),
        "strip assignment count"
    );
    for ((_, strip), &index) in faces.strips().zip(assignment) {
        let material = materials
            .get(index as usize)
            .context("invalid local material")?;
        let out = strips.entry(*material).or_default();
        if !out.is_empty() {
            out.push(u16::MAX);
        }
        if strip.reversed() {
            out.push(u16::try_from(
                *strip.indices.first().context("empty strip")?,
            )?);
        }
        for &idx in &strip.indices {
            out.push(u16::try_from(idx)?);
        }
    }
    Ok(MeshGroup { vertices, strips })
}

fn publish(path: &Path, arc: &[u8], bindings: &str) -> Result<()> {
    let dir = path
        .parent()
        .filter(|p| !p.as_os_str().is_empty())
        .unwrap_or(Path::new("."));
    let companion = path.with_extension("bindings.rs");
    ensure!(
        path != companion,
        "ARC and bindings would overwrite the same file"
    );
    fs::create_dir_all(dir)?;
    let stage = tempfile::tempdir_in(dir)?;
    let new_arc = stage.path().join("enemy.arc");
    let new_bindings = stage.path().join("bindings.rs");
    fs::write(&new_arc, arc)?;
    fs::write(&new_bindings, bindings)?;
    // Serialize cooperating writers in this directory during the two renames.
    #[cfg(unix)]
    let directory = fs::File::open(dir)?;
    #[cfg(unix)]
    directory.lock()?;
    let previous = stage.path().join("previous.rs");
    let replaced = companion.try_exists()?;
    if replaced {
        fs::copy(&companion, &previous)?;
    }
    fs::rename(new_bindings, &companion)?;
    if let Err(e) = fs::rename(new_arc, path) {
        if replaced {
            fs::rename(previous, &companion)?;
        } else {
            fs::remove_file(&companion)?;
        }
        return Err(e.into());
    }
    Ok(())
}

fn main() -> Result<()> {
    let args = Args::parse();
    let profile: Profile = toml::from_str(
        &fs::read_to_string(&args.profile)
            .with_context(|| format!("read profile {}", args.profile.display()))?,
    )
    .with_context(|| format!("parse profile {}", args.profile.display()))?;
    ensure!(profile.target != 0, "invalid target species ID");
    ensure!(profile.target_variant <= 15, "invalid target variant ID");
    let em = format!("em{:03}", profile.target);
    let em_var = format!("{em}_{:02}", profile.target_variant);
    let dir = format!(r"enemy\{em}\{em_var}");
    let pac =
        pac::decode(fs::read(args.dat.join(&profile.pac)).with_context(|| profile.pac.clone())?)?;
    let pair = pac::member(&pac, profile.model_member)?;
    let geometry = pac::member(&pair, 0)?;
    let f = Fmod::parse(&geometry)?;
    let rig = Rig::parse(&pac::member(&pair, 1)?)?;
    let object_count = f.objects().count();
    for (i, index) in profile.detached_objects.iter().enumerate() {
        ensure!(
            *index < object_count && !profile.detached_objects[..i].contains(index),
            "invalid detached object index {index}"
        );
    }
    ensure!(
        object_count > profile.detached_objects.len(),
        "no body objects remain"
    );
    let mut groups = f
        .objects()
        .enumerate()
        .filter(|(i, _)| !profile.detached_objects.contains(i))
        .map(|(i, o)| mesh(o, &rig).with_context(|| format!("model object {i}")))
        .collect::<Result<Vec<_>>>()?;
    ensure!(profile.appearance.is_none() || profile.body_phases.is_none(), "conflicting body visibility layouts");
    if profile.body_phases.is_some() && let Some(tail) = &profile.tail {
        ensure!(tail.attached_object.is_none() && tail.attached_materials.is_empty(),
            "phased bodies select their attached tail through the visibility directory");
    }
    let tail_group = profile.tail.as_ref().filter(|_| profile.body_phases.is_none()).map(|tail| {
        tail::visibility_group(
            tail, &mut groups, object_count, &profile.detached_objects, profile.appearance.is_some(),
        )
    }).transpose()?;
    let bones = rig
        .joints
        .iter()
        .map(|b| {
            Ok(Bone {
                parent: b.parent.map(u8::try_from).transpose()?,
                local: b.local,
                world: b.world,
            })
        })
        .collect::<Result<Vec<_>>>()?;
    let textures = pac::member(&pac, profile.textures_member)?;
    let images = f.textures().collect::<Vec<_>>();
    let image_count = u32::from_le_bytes(
        textures
            .get(..4)
            .context("truncated image directory")?
            .try_into()?,
    ) as usize;
    let mut assets = Vec::new();
    let mut paths = Vec::new();
    let mut alpha = Vec::new();
    for i in 0..image_count {
        let mut img = image::decode(&pac::member(&textures, i)?)?;
        if profile.body_phases.as_ref().is_some_and(|p| p.inverse_image == i) {
            for pixel in img.rgba.chunks_exact_mut(4) {
                for channel in &mut pixel[..3] {
                    *channel = 255 - *channel;
                }
                pixel[3] = 255;
            }
        }
        let name = format!(r"{dir}\tex\{em_var}_{i:02}");
        alpha.push(img.rgba.as_chunks::<4>().0.iter().any(|p| p[3] < 128));
        paths.push(name.clone());
        assets.push(Asset {
            name,
            kind: arc::TEXTURE,
            data: tex::rgba8(img.width, img.height, &img.rgba)?,
        });
    }
    let specular = paths.len();
    let black = format!(r"{dir}\tex\black");
    paths.push(black.clone());
    assets.push(Asset {
        name: black,
        kind: arc::TEXTURE,
        data: tex::rgba8(4, 4, &[0, 0, 0, 255].repeat(16))?,
    });
    let mut materials = Vec::new();
    for (i, mat) in f.materials().enumerate() {
        let &[idx] = mat.texture_indices.as_slice() else {
            anyhow::bail!("expected one texture for material {i}")
        };
        let image = images
            .get(idx as usize)
            .context("invalid texture reference")?
            .image_id as usize;
        let name = format!("{em_var}_{i:02}");
        materials.push(mrl::Material {
            name,
            albedo: image,
            cutout: *alpha.get(image).context("missing texture")?,
        });
    }
    // Extract the two GU static-albedo shader layouts. Paths, texture references
    // and material rows are rebuilt for each Frontier mesh.
    let template = |archive: &str, path: &str| -> Result<Vec<u8>> {
        let data = fs::read(args.romfs.join("nativeNX/arc").join(archive))?;
        arc::entries(&data)?.into_iter().find(|e| e.kind == arc::MATERIAL && e.name == path)
            .with_context(|| format!("missing GU material template {path}"))?.unpack()
    };
    let diffuse = template("weapon/w00/005.arc", r"weapon\w00\two005\two005")?;
    let name = format!(r"{dir}\mod\{em_var}");
    let mut layout = body_phases::Layout::default();
    let material = if let Some(spec) = &profile.body_phases {
        let elf = fs::read(args.vita.as_ref().context("body_phases requires --vita")?)?;
        layout = spec.build(&behavior::Vita::new(&elf)?, &f, &profile.detached_objects, &mut groups, &mut materials, &alpha)?;
        let unlit = template("stage/m02d/a00.arc", r"stage\m02d\m02a00d\m02a00d")?;
        mrl::encode_skin(&diffuse, &paths, &materials, specular, &layout.blends, Some(&unlit))?
    } else {
        mrl::encode(&diffuse, &paths, &materials, specular)?
    };
    let names = materials.iter().map(|m| m.name.clone()).collect::<Vec<_>>();
    assets.push(Asset {
        name: name.clone(),
        kind: arc::MATERIAL,
        data: material.clone(),
    });
    if let Some(spec) = &profile.appearance {
        let elf = fs::read(args.vita.as_ref().context("appearance requires --vita")?)?;
        let appearance = appearance::read(
            spec, &behavior::Vita::new(&elf)?, &f, &profile.detached_objects,
        )?;
        layout.draws = appearance.draws;
        layout.bindings = appearance.bindings;
    }
    let ids = (0..bones.len()).map(u8::try_from).collect::<Result<Vec<_>, _>>()?;
    let body = model::encode_layered_skin(&bones, &groups, &names, &ids, &layout.draws, &layout.layers)?;
    assets.push(Asset {
        name: name.clone(),
        kind: arc::MODEL,
        data: body,
    });
    let tail_offset = if let Some(gathering) = &profile.gathering {
        let (species, rank) = profile.combat.as_ref()
            .and_then(combat::Profile::defense_species_rank)
            .context("gathering requires the source species and rank in combat.defense")?;
        let dat = pac::decode(fs::read(args.dat.join("mhfdat.bin"))?)?;
        gathering::assets(
            &em_var, gathering, profile.tail.is_some(), &dat, species, rank, &rig, &mut assets,
        )?
    } else {
        None
    };
    let mut tail_bindings = String::new();
    if let Some(tail) = &profile.tail {
        ensure!(
            profile.detached_objects.contains(&tail.object),
            "tail mesh is still on body"
        );
        let offset = tail_offset.context("tail requires a gathering profile and a matching source row")?;
        let joint = *rig.by_id.get(&tail.joint).context("missing tail joint")?;
        ensure!(joint < 255, "unrepresentable tail joint");
        if let Some(group) = tail_group {
            ensure!(group < 512, "unrepresentable tail group");
            tail_bindings.push_str(&format!("pub const TAIL_GROUP: u16 = {group};\n"));
        }
        tail_bindings.push_str(&format!(
            "pub const TAIL_JOINT: u8 = {joint};\npub const TAIL_CARVE_OFFSET: [i16; 3] = {offset:?};\n"
        ));
        let detached = f
            .objects()
            .nth(tail.object)
            .context("missing detached tail")?;
        tail::model_assets(
            &name,
            mesh(detached, &rig)?,
            &names,
            material,
            offset,
            &mut assets,
        )?;
    }
    let (lmt, count) = motion::convert(
        &pac::member(&pac, profile.motion_member)?,
        &rig,
        &profile,
    )?;
    assets.push(Asset {
        name: format!(r"{dir}\mot\fz_pose"),
        kind: arc::MOTION,
        data: lmt,
    });
    if profile.tail.is_some() {
        assets.push(tail::motion(&em_var)?);
    }
    let mut motions = Vec::new();
    let mut source_macros = Vec::new();

    if let Some(ai) = &profile.behavior {
        let vita = args
            .vita
            .as_ref()
            .context("--vita required for behavior conversion")?;
        let emd = pac::decode(fs::read(args.dat.join("mhfemd.bin"))?)?;
        let (commands, actions) =
            behavior::convert(&emd, vita, &args.python, ai, &mut source_macros).with_context(|| {
                format!(
                    "EMD root[9][{}], Vita AI descriptor {:#010x}",
                    ai.selector, ai.ai_descriptor
                )
            })?;
        let bank = &assets.iter().find(|a| a.kind == arc::MOTION).unwrap().data;
        for action in &actions {
            let (clip, start, _, _) = action.motion;
            let slot = u32::from_le_bytes(
                bank.get(8 + 4 * clip as usize..12 + 4 * clip as usize)
                    .context("missing LMT slot")?
                    .try_into()?,
            );
            ensure!(slot != 0, "FZ handler requested empty LMT slot {clip}");
            let frames =
                u32::from_le_bytes(bank[slot as usize + 8..slot as usize + 12].try_into()?);
            ensure!(start < frames, "start frame outside clip {clip}");
            ensure!(action.handoff < frames, "continuation outside clip {clip}");
        }
        assets.push(Asset {
            name: format!(r"enemy\cmd_tbl\{em_var}_cmdtbl"),
            kind: arc::COMMAND,
            data: commands,
        });
        motions = actions;
    }
    let attack_bindings = match &profile.combat {
        Some(p) => combat::convert(
            p,
            profile.tail.as_ref(),
            &em_var,
            &rig,
            args.vita.as_deref(),
            &args.dat,
            &mut assets,
        )?,
        None => String::new(),
    };
    let particle_bindings = match &profile.effects {
        Some(fx) => effects::convert(fx, &pac, &args.romfs, &args.dat, args.vita.as_deref(), &em_var, &rig, &mut assets)?,
        None => String::new(),
    };
    let legacy_bindings = if let Some(ai) = &profile.legacy_ai {
        ensure!(profile.behavior.is_none(), "multiple AI profiles");
        let elf = fs::read(args.vita.as_ref().context("legacy_ai requires --vita")?)?;
        assets.push(Asset {
            name: format!(r"enemy\cmd_tbl\{em_var}_cmdtbl"),
            kind: arc::COMMAND,
            data: legacy_ai::idle_commands()?,
        });
        legacy_ai::extract(ai, &behavior::Vita::new(&elf)?)?
    } else {
        String::new()
    };
    let mut bindings = bindings::encode(profile.target, profile.target_variant, &assets, &motions)?;
    if !source_macros.is_empty() {
        bindings.push_str(&format!("pub const SOURCE_MACROS: &[u8] = &{source_macros:?};\n"));
    }
    if let Some(ai) = &profile.behavior {
        bindings.push_str(&format!(
            "pub const SOURCE_VARIANT: u8 = {};\npub const INITIAL_ACTOR_BYTES: &[(u16, u8)] = &{:?};\n",
            ai.variant, ai.initial_actor_bytes
        ));
    }
    bindings.push_str(&layout.bindings);
    bindings.push_str(&tail_bindings);
    bindings.push_str(&attack_bindings);
    bindings.push_str(&particle_bindings);
    bindings.push_str(&legacy_bindings);
    if let Some(sound) = &profile.sound {
        sound::convert(sound, &args.dat, &em_var, &rig, &mut assets, &mut bindings)?;
    }
    let output = arc::encode(&assets)?;
    for (entry, source) in arc::entries(&output)?.into_iter().zip(&assets) {
        ensure!(
            entry.name == source.name
                && entry.kind == source.kind
                && entry.unpack()? == source.data,
            "ARC round trip failed"
        );
    }
    publish(&args.output, &output, &bindings)
        .with_context(|| format!("publish {}", args.output.display()))?;
    println!(
        "{} objects, {} bones, {} materials, {image_count} images, {count} motion slots",
        groups.len(),
        bones.len(),
        names.len()
    );
    Ok(())
}
