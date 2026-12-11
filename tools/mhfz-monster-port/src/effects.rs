use super::behavior::Vita;
use anyhow::{Context, Result, ensure};
use mhf_resource::pac;
use mhfz2mhgu::effects::{
    half, mesh_bank_assets,
    native::{BankOptions, Blend, Compiler, ShellMesh, looping_child},
    particle_proof,
};
use mhgu_resource::arc::{self, Asset};
use serde::Deserialize;
use std::{fmt::Write, fs, num::NonZeroU16, path::Path};

#[derive(Deserialize)]
#[serde(deny_unknown_fields)]
pub(super) struct Profile {
    model_member: usize,
    textures_member: usize,
    banks_member: usize,
    object_bank: u16,
    shared_object_bank: Option<u16>,
    routes: Vec<Route>,
    #[serde(default)]
    joints: Vec<u16>,
    joint_groups: Option<JointGroups>,
    #[serde(default)]
    common_shell_meshes: Vec<CommonShellMesh>,
}

#[derive(Deserialize)]
#[serde(deny_unknown_fields)]
struct JointGroups {
    directory: u32,
    count: u16,
}

impl JointGroups {
    fn bindings(
        &self,
        vita: &Vita<'_>,
        rig: &mhf_resource::rig::Rig,
        out: &mut String,
    ) -> Result<()> {
        writeln!(out, "pub const FX_JOINT_GROUPS: &[&[(i16, [f32; 3])]] = &[")?;
        for index in 0..self.count {
            let table = vita.ptr(self.directory + 4 * u32::from(index))?;
            let rows = vita.at(table)?.as_chunks::<24>().0;
            let count = rows
                .iter()
                .position(|r| i32::from_le_bytes(r[16..20].try_into().unwrap()) < 0)
                .context("unterminated effect joint group")?;
            out.push_str("&[");
            for row in &rows[..count] {
                let (fields, _) = row.as_chunks::<4>();
                let source = u16::try_from(i32::from_le_bytes(fields[3]))?;
                let joint = rig
                    .by_id
                    .get(&source)
                    .with_context(|| format!("unknown effect group joint {source}"))?;
                let offset = [fields[0], fields[1], fields[2]].map(f32::from_le_bytes);
                writeln!(out, "({}, {offset:?}),", i16::try_from(*joint)?)?;
            }
            out.push_str("],\n");
        }
        out.push_str("];\n");
        Ok(())
    }
}

#[derive(Deserialize)]
#[serde(deny_unknown_fields)]
struct CommonShellMesh {
    name: Option<String>,
    bank: Option<u16>,
    object: u16,
    life: u16,
    scale: Vec<(u32, [f32; 3])>,
    #[serde(default)]
    motion: Vec<(u32, [f32; 3])>,
    colors: Vec<(u32, u32)>,
    #[serde(default)]
    alpha_blend: bool,
    #[serde(default)]
    reverse_subtract: bool,
    #[serde(default)]
    camera_facing: bool,
    #[serde(default)]
    uv_travel: [f32; 2],
    uv_phases: Option<NonZeroU16>,
}
#[derive(Deserialize)]
#[serde(deny_unknown_fields)]
struct Route {
    bank: u16,
    selector: u16,
    #[serde(default)]
    native_delay: bool,
    #[serde(default)]
    looping_child: bool,
    #[serde(default)]
    attached_child: bool,
    #[serde(default)]
    absolute_ground: bool,
    #[serde(default)]
    animated_mesh: bool,
    #[serde(default)]
    stepped_uv_keys: bool,
    #[serde(default)]
    isolated_uv_tiles: bool,
    #[serde(default)]
    native_depth_test: bool,
}
pub(super) fn convert(
    profile: &Profile,
    pac_data: &[u8],
    romfs: &Path,
    dat: &Path,
    vita: Option<&Path>,
    em: &str,
    rig: &mhf_resource::rig::Rig,
    assets: &mut Vec<Asset>,
) -> Result<String> {
    // GU common model-particle format templates. The emitted mesh, texture,
    // lifetime, curves and layer list come from the Frontier monster PAC.
    let template = fs::read(romfs.join("nativeNX/arc/player/quest/w00.arc"))?;
    let gu = arc::entries(&template)?;
    let ns = format!("frontier_{em}");
    let mut compiler = Compiler::new(&gu, particle_proof(&gu)?, &ns)?;
    compiler.use_object_bank(profile.object_bank);
    if let Some(id) = profile.shared_object_bank {
        ensure!(id != profile.object_bank, "duplicate object bank");
        compiler.use_extra_bank(id);
    }
    let banks = pac::member(pac_data, profile.banks_member)?;
    let index = pac::member(&banks, 0)?;
    let count = usize::from(half(&index, 2)?);
    let directory = index
        .get(4..4 + 4 * count)
        .context("truncated FZ effect directory")?;
    let mut names = String::new();
    if let Some(groups) = &profile.joint_groups {
        let elf = fs::read(vita.context("effect joint_groups requires --vita")?)?;
        groups.bindings(&Vita::new(&elf)?, rig, &mut names)?;
    }
    for id in &profile.joints {
        let joint = rig
            .by_id
            .get(id)
            .with_context(|| format!("unknown FZ particle joint {id}"))?;
        writeln!(
            names,
            "pub const JOINT_{id}:i16={};",
            i16::try_from(*joint)?
        )?;
    }
    if profile.routes.iter().any(|r| r.looping_child) {
        names.push_str("#[derive(Clone,Copy)] pub struct ChildEmitter { pub route: usize, pub delay: u32, pub interval: u32, pub life: u32 }\n");
    }
    let resolve_bank = |bank: u16| -> Result<Vec<u8>> {
        let slot = directory
            .as_chunks::<4>()
            .0
            .iter()
            .position(|p| p[..2] == [1, 0] && p[2..] == bank.to_le_bytes())
            .with_context(|| format!("missing FZ particle bank {bank}"))?;
        pac::member(&banks, slot + 1)
    };
    let mut attached_intervals = std::collections::BTreeMap::<(u16, u16), u32>::new();
    for r in &profile.routes {
        if !r.attached_child {
            continue;
        }
        ensure!(
            r.looping_child,
            "attached_child requires looping_child on {}:{}",
            r.bank,
            r.selector
        );
        let data = resolve_bank(r.bank)?;
        let (child, delay, interval, _life) = looping_child(&data, r.selector)
            .with_context(|| format!("extracting child of {}:{}", r.bank, r.selector))?;
        ensure!(
            delay == 0,
            "attached_child {}:{} requires delay == 0, got {delay}",
            r.bank,
            r.selector
        );
        ensure!(
            interval >= 1,
            "attached_child {}:{} requires interval >= 1",
            r.bank,
            r.selector
        );
        if let Some(prev) = attached_intervals.insert((r.bank, child), interval) {
            ensure!(
                prev == interval,
                "conflicting repeat_interval for {}:{child}: {prev} vs {interval}",
                r.bank
            );
        }
    }
    let mut seen = std::collections::BTreeSet::new();
    for (route, r) in profile.routes.iter().enumerate() {
        ensure!(
            seen.insert((r.bank, r.selector)),
            "duplicate FZ particle route"
        );
        let data = resolve_bank(r.bank)?;
        if r.looping_child {
            let (child, delay, interval, life) = looping_child(&data, r.selector)
                .with_context(|| format!("extracting child of {}:{}", r.bank, r.selector))?;
            profile
                .routes
                .iter()
                .position(|c| c.bank == r.bank && c.selector == child)
                .context("child selector must be declared in effects.routes")?;
            writeln!(
                names,
                "pub const CHILD_{}_{}: ChildEmitter = ChildEmitter {{ route: FX_{}_{child}, delay: {delay}, interval: {interval}, life: {life} }};",
                r.bank, r.selector, r.bank
            )?;
        }
        compiler
            .configured_bank(
                &data,
                r.bank,
                r.selector,
                BankOptions {
                    native_delay: r.native_delay,
                    absolute_ground: r.absolute_ground,
                    ceiling_mesh_keys: r.animated_mesh,
                    stepped_uv_keys: r.stepped_uv_keys,
                    isolated_uv_tiles: r.isolated_uv_tiles,
                    native_depth_test: r.native_depth_test,
                    repeat_interval: attached_intervals.get(&(r.bank, r.selector)).copied(),
                },
            )
            .with_context(|| format!("FZ effect {}:{}", r.bank, r.selector))?;
        writeln!(
            names,
            "pub const FX_{}_{}:usize={route};",
            r.bank, r.selector
        )?;
    }
    if !profile.common_shell_meshes.is_empty() {
        let mut route_names = std::collections::BTreeSet::new();
        let mut route = profile.routes.len();
        for layer in &profile.common_shell_meshes {
            let bank = layer
                .bank
                .or(profile.shared_object_bank)
                .context("shell mesh requires an object bank")?;
            let name = layer
                .name
                .as_deref()
                .map_or_else(|| layer.object.to_string(), str::to_owned);
            ensure!(
                layer.object < 0x8000
                    && layer.life != 0
                    && !name.is_empty()
                    && name
                        .bytes()
                        .all(|c| c.is_ascii_uppercase() || c.is_ascii_digit() || c == b'_')
                    && route_names.insert(name.clone())
                    && !layer.scale.is_empty()
                    && !layer.colors.is_empty(),
                "invalid or duplicate common shell mesh {}",
                layer.object
            );
            let blend = match (layer.alpha_blend, layer.reverse_subtract) {
                (false, false) => Blend::Additive,
                (true, false) => Blend::Alpha,
                (false, true) => Blend::ReverseSubtract,
                (true, true) => {
                    anyhow::bail!("common shell mesh {name} has conflicting blend modes")
                }
            };
            let phases = layer.uv_phases.map_or(1, NonZeroU16::get);
            for phase in 0..phases {
                let uv_start = layer
                    .uv_travel
                    .map(|v| v * f32::from(phase) / f32::from(phases));
                compiler.common_shell_mesh(ShellMesh {
                    bank,
                    object: layer.object,
                    life: layer.life,
                    scale: &layer.scale,
                    motion: &layer.motion,
                    colors: &layer.colors,
                    blend,
                    camera_facing: layer.camera_facing,
                    uv_start,
                    uv_end: if layer.uv_phases.is_some() {
                        uv_start
                    } else {
                        layer.uv_travel
                    },
                })?;
            }
            let end = route + usize::from(phases);
            if layer.uv_phases.is_some() {
                let routes: Vec<_> = (route..end).collect();
                writeln!(
                    names,
                    "pub const FX_COMMON_{name}:[usize;{phases}]={routes:?};"
                )?;
            } else {
                writeln!(names, "pub const FX_COMMON_{name}:usize={route};")?;
            }
            route = end;
        }
    }
    let pair = pac::member(pac_data, profile.model_member)?;
    let geometry = pac::member(&pair, 0)?;
    let images = pac::member(pac_data, profile.textures_member)?;
    let mrl = gu
        .iter()
        .find(|e| e.kind == arc::MATERIAL && e.name == r"effect\base\cm153_000")
        .context("missing GU effect shader template")?
        .unpack()?;
    assets.extend(mesh_bank_assets(
        &geometry,
        &images,
        &mrl,
        &compiler,
        &ns,
        false,
        &mut String::new(),
        0..if profile.shared_object_bank.is_some() {
            0x8000
        } else {
            usize::MAX
        },
    )?);
    if let Some(id) = profile.shared_object_bank {
        let bundle = pac::decode(fs::read(dat.join("effect.bin"))?)?;
        let pair = pac::member(&bundle, usize::from(id) * 2)?;
        let geometry = pac::member(&pair, 0)?;
        let images = pac::member(&bundle, usize::from(id) * 2 + 1)?;
        assets.extend(mesh_bank_assets(
            &geometry,
            &images,
            &mrl,
            &compiler,
            &ns,
            false,
            &mut String::new(),
            0x8000..0x10000,
        )?);
    }
    let (bank, routes) = compiler.finish();
    assets.extend(bank);
    let path = format!(r"effect\{ns}\particles");
    writeln!(
        names,
        "pub static EFFECTS: mhgu_sdk::weapon::style::particle::Bank=mhgu_sdk::weapon::style::particle::Bank::new(c{path:?},&{routes:?});"
    )?;
    Ok(names)
}
