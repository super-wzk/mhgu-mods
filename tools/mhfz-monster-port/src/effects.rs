use crate::{Extensions, MonsterTables, Vita};
use anyhow::{Context, Result, ensure};
use mhf_resource::{fmod::Fmod, pac};
use mhfz2mhgu::effects::{
    half, mesh_bank_assets,
    native::{Compiler, MonsterEmitter, monster_emitters},
    particle_proof,
};
use mhgu_resource::arc::{self, Asset};
use std::{
    collections::{BTreeMap, BTreeSet},
    fmt::Write,
    fs,
};

/// PAC order is significant for the generated PEL. Plugins can bind an
/// original shell table to a controller before its layers are compiled.
pub struct ParticleBank {
    pub id: u16,
    pub emitters: BTreeMap<u16, MonsterEmitter>,
    data: Vec<u8>,
}

fn particle_banks(pac_data: &[u8]) -> Result<Vec<ParticleBank>> {
    let Some(banks) = pac::optional_member(pac_data, 5)? else {
        return Ok(Vec::new());
    };
    let index = pac::member(&banks, 0)?;
    ensure!(half(&index, 0)? == 1, "unsupported FZ effect directory");
    let count = usize::from(half(&index, 2)?);
    let directory = index
        .get(4..4 + 4 * count)
        .context("truncated FZ effect directory")?;
    let mut seen = BTreeSet::new();
    let mut particles = Vec::new();
    for (slot, entry) in directory.as_chunks::<4>().0.iter().enumerate() {
        if half(entry, 0)? == 1 {
            let bank = half(entry, 2)?;
            ensure!(seen.insert(bank), "duplicate FZ particle bank {bank}");
            let data = pac::member(&banks, slot + 1)?;
            let emitters =
                monster_emitters(&data).with_context(|| format!("FZ particle bank {bank}"))?;
            particles.push(ParticleBank {
                id: bank,
                data,
                emitters,
            });
        }
    }
    Ok(particles)
}

pub(super) fn convert(
    extensions: &Extensions,
    tables: &MonsterTables,
    pac_data: &[u8],
    args: &super::Args,
    vita: Option<&Vita<'_>>,
    monster: &super::Monster<'_>,
    assets: &mut Vec<Asset>,
) -> Result<String> {
    let rig = monster.rig;
    let mut banks = particle_banks(pac_data)?;
    let mut names = String::new();
    if let Some(prepare) = extensions.prepare_particles {
        names.push_str(&prepare(
            &mut banks,
            vita.context("particle callback requires --vita")?,
            tables,
        )?);
    }
    if banks.is_empty() && extensions.particles.is_none() {
        return Ok(names);
    }
    // GU common model-particle format templates. The emitted mesh, texture,
    // lifetime, curves and layer list come from the Frontier monster PAC.
    let template = fs::read(args.romfs.join("nativeNX/arc/player/quest/w00.arc"))?;
    let gu = arc::entries(&template)?;
    let ns = format!("frontier_{}", monster.tag);
    let mut compiler = Compiler::new(&gu, particle_proof(&gu)?, &ns)?;
    let geometry = pac::optional_member(pac_data, 3)?
        .map(|pair| pac::optional_member(&pair, 0))
        .transpose()?
        .flatten();
    let local = geometry.as_deref().map(Fmod::parse).transpose()?;
    compiler.use_monster_meshes(local.as_ref().map_or(0, |model| model.objects().count()));
    if let Some(vita) = vita {
        // The ARC can be used in multiple quests. Bake the base area palette.
        let [_, r, g, b] = vita.area_color(0)?.to_be_bytes();
        compiler.dust_color = [r, g, b];
    }
    // Preserve every PAC route for other variants and offline audits. Only the
    // raw catalogue is optional. Plugin callbacks and their aliases stay linted.
    names.push_str("#[allow(dead_code, reason = \"each variant consumes part of the PAC catalogue\")]\nmod catalog {\n");
    for (id, joint) in &rig.by_id {
        writeln!(
            names,
            "pub const JOINT_{id}:i16={};",
            i16::try_from(*joint)?
        )?;
    }
    if banks
        .iter()
        .any(|bank| bank.emitters.values().any(|e| e.child.is_some()))
    {
        names.push_str("#[derive(Clone,Copy)] pub struct ChildEmitter { pub route: usize, pub delay: u32, pub interval: u32, pub life: u32 }\n");
    }
    let mut route = 0;
    for ParticleBank {
        id: bank,
        data,
        emitters,
    } in banks
    {
        for (selector, emitter) in emitters {
            if let Some(child) = emitter.child {
                writeln!(
                    names,
                    "pub const CHILD_{bank}_{selector}: ChildEmitter = ChildEmitter {{ route: FX_{bank}_{}, delay: {}, interval: {}, life: {} }};",
                    child.selector, child.delay, child.interval, child.life,
                )?;
            }
            compiler
                .monster_emitter(&data, bank, selector, emitter)
                .with_context(|| format!("FZ effect {bank}:{selector}"))?;
            writeln!(names, "pub const FX_{bank}_{selector}:usize={route};")?;
            route += 1;
        }
    }
    names.push_str("}\npub use self::catalog::*;\n");
    if let Some(append) = extensions.particles {
        names.push_str(&append(&mut compiler, rig, vita)?);
    }
    if compiler.meshes.is_empty() {
        return Ok(names);
    }
    let mrl = gu
        .iter()
        .find(|e| e.kind == arc::MATERIAL && e.name == r"effect\base\cm153_000")
        .context("missing GU effect shader template")?
        .unpack()?;
    if compiler.meshes.range(..0x8000).next().is_some() {
        let images = pac::member(pac_data, 4)?;
        assets.extend(mesh_bank_assets(
            local.as_ref().context("missing local effect model")?,
            &images,
            &mrl,
            &compiler,
            &ns,
            false,
            &mut String::new(),
            0..0x8000,
        )?);
    }
    if compiler.meshes.range(0x8000..).next().is_some() {
        let bundle = pac::decode(fs::read(args.dat.join("effect.bin"))?)?;
        let pair = pac::member(&bundle, 0)?;
        let geometry = pac::member(&pair, 0)?;
        let images = pac::member(&bundle, 1)?;
        assets.extend(mesh_bank_assets(
            &Fmod::parse(&geometry)?,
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
