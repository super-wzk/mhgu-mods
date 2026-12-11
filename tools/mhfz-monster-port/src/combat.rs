//! Convert FZ actor-local collision volumes, SDT strikes and EMD hitzone banks.
use super::behavior::Vita;
use anyhow::{Context, Result, bail, ensure};
use mhf_resource::{pac, rig::Rig};
use mhgu_resource::{arc::Asset, hts::ShapeGroups};
use serde::Deserialize;
use std::{collections::BTreeSet, fmt::Write, fs, path::Path};

#[derive(Deserialize)]
#[serde(deny_unknown_fields)]
pub(super) struct Profile {
    sdt_family: Option<u16>,
    legacy_strikes: Option<LegacyStrikes>,
    #[serde(default)]
    attacks: Vec<Attack>,
    defense: Option<Defense>,
    action_parameters: Option<ActionParameters>,
    #[serde(default)]
    placement_tables: Vec<PlacementTable>,
}
#[derive(Deserialize)]
#[serde(deny_unknown_fields)]
struct LegacyStrikes {
    rows: u32,
    row_count: u16,
    geometry: u32,
}
#[derive(Deserialize)]
#[serde(deny_unknown_fields)]
struct PlacementTable {
    name: String,
    address: u32,
    count: usize,
}
#[derive(Deserialize)]
#[serde(deny_unknown_fields)]
struct Attack {
    name: String,
    source_row: u16,
    duration: Option<u16>,
    gu_reaction: Option<u8>,
    gu_damage_flags: Option<u32>,
    gu_stun: Option<u8>,
    legacy_family: Option<LegacyStrikes>,
    #[serde(default)]
    shell_origin: bool,
    shell_joint: Option<u16>,
    #[serde(default)]
    shell_windup: bool,
    #[serde(default)]
    shell_turn: bool,
    #[serde(default)]
    bake_shell_radius: bool,
    #[serde(default)]
    callback_sets_scale: bool,
    #[serde(default)]
    spawn_tick_consumed: bool,
}
#[derive(Deserialize)]
#[serde(deny_unknown_fields)]
struct Defense {
    base_hp: Option<i16>,
    sphere_table: u32,
    wall_sphere_table: Option<u32>,
    push_sphere_table: Option<u32>,
    perception_table: u32,
    #[serde(default)]
    part_staggers: bool,
    #[serde(default)]
    hunter_recognition_frames: u16,
    species: u8,
    rank: usize,
    zones: usize,
    initial_bank: usize,
    alternate_bank: usize,
}
#[derive(Deserialize)]
#[serde(deny_unknown_fields)]
struct ActionParameters {
    species: u8,
    fields: Vec<Parameter>,
    #[serde(default)]
    float_tables: Vec<FloatTable>,
}
#[derive(Deserialize)]
#[serde(deny_unknown_fields)]
struct FloatTable {
    name: String,
    first: usize,
    count: usize,
    offsets: Vec<usize>,
}
#[derive(Deserialize)]
#[serde(deny_unknown_fields)]
struct Parameter {
    #[serde(default)]
    kind: ParameterKind,
    name: String,
    row: usize,
    offset: usize,
}
#[derive(Default, Deserialize)]
enum ParameterKind {
    #[default]
    #[serde(rename = "f32")]
    Float,
    #[serde(rename = "i16")]
    Short,
}
fn word(data: &[u8], at: usize) -> Result<usize> {
    Ok(u32::from_le_bytes(
        data.get(at..)
            .and_then(|s| s.first_chunk())
            .copied()
            .context("short FZ pointer")?,
    ) as usize)
}
fn half(b: &[u8], at: usize) -> u16 {
    u16::from_le_bytes([b[at], b[at + 1]])
}

fn attack_direction(row: &[u8]) -> String {
    let flags = half(row, 10);
    // 816F3816 applies the hunter-relative override after reading the direction mode.
    if flags & 0x100 != 0 {
        "RelativeToHunter(-16384)".into()
    } else if flags & 2 != 0 {
        let offset = (f32::from(row[12] as i8) * 65536. / 360. + 0.5) as i32 as i16;
        format!("OwnerAtSpawn({offset})")
    } else {
        "Native".into()
    }
}

fn attack_reaction(row: &[u8], gu_reaction: Option<u8>) -> Result<u8> {
    match (gu_reaction, half(row, 6)) {
        (Some(gu), _) => Ok(gu),
        (None, source @ (1 | 2)) => Ok(source as u8),
        (None, source) => bail!("SDT reaction {source} requires a GU mapping"),
    }
}

fn active_duration(raw: u16, spawn_tick_consumed: bool) -> Result<u16> {
    let duration = if spawn_tick_consumed {
        raw.saturating_sub(1)
    } else {
        raw
    };
    ensure!(duration > 0, "attack has no lifetime");
    Ok(duration)
}

fn attack_guard_fields(row: &[u8]) -> (u8, u8, u8) {
    let flags = half(row, 10);
    // Vita 816F3816 mode 4 -> GU 16DA88 HDE +8 bit 0x10 (mode 2 takes precedence).
    let mut hde8 = if flags & 6 == 4 { 0x10 } else { 0 };
    // Vita 8174277A: bit 0x80 requires Guard Up -> GU 2F2BA0 HDE +8 bit 0x20.
    if flags & 0x80 != 0 {
        hde8 |= 0x20;
    }
    // Vita 8174277A: bit 0x400 is completely unguardable; bit 0x200 is unblockable
    // by all normal guards, Guard Up, and weapon GPs -> GU 2F2BA0 HDE +9 bit 0x01.
    let hde9 = if flags & 0x600 != 0 { 0x01 } else { 0 };
    // SDT +14 guard knockback -> GU 168BE8 / 2F0670 HDE +11.
    (hde8, hde9, row[14])
}

struct Shape<'a> {
    source: &'a [u8],
    joint: u16,
    gate: u16,
}
// Vita 816F2A60: a broken-part mask skips the next N source records.
// Limit this parser to the non-nested conditional and local volumes GU can represent.
fn shapes<'a>(bytes: &'a [u8], rig: &Rig, body: bool) -> Result<Vec<Shape<'a>>> {
    let mut out = Vec::new();
    let mut gate = 0;
    let mut remaining = 0;
    for s in bytes.as_chunks::<40>().0 {
        let id = half(s, 0);
        if id == u16::MAX {
            ensure!(remaining == 0, "unterminated conditional");
            return Ok(out);
        }
        if id == 125 {
            ensure!(remaining == 0, "nested conditional geometry");
            gate = half(s, 2);
            remaining = half(s, 4);
            ensure!(
                gate.is_power_of_two() && remaining > 0,
                "unsupported part mask"
            );
            continue;
        }
        let mask = if remaining == 0 {
            0
        } else {
            remaining -= 1;
            gate
        };
        // Vita 81F3F788 excludes helper volumes with bits 2,9 or 12.
        let flags = half(s, 8);
        if body && flags & 0x1204 != 0 {
            continue;
        }
        ensure!(
            flags & !0x0800 == 0
                && half(s, 2) <= 1
                && (id < 118 || !body && matches!(id, 121 | 126 | 127) && flags == 0 && mask == 0),
            "unsupported FZ volume joint {id} type {} flags {flags:#06x}",
            half(s, 2)
        );
        ensure!(
            (12..40)
                .step_by(4)
                .all(|p| f32::from_le_bytes(s[p..p + 4].try_into().unwrap()).is_finite())
                && f32::from_le_bytes(s[12..16].try_into()?) > 0.,
            "invalid FZ volume"
        );
        let joint = match id {
            121 => u16::MAX - 1,
            126 | 127 => u16::MAX,
            _ => u16::try_from(*rig.by_id.get(&id).context("unknown FSKL joint")?)?,
        };
        out.push(Shape {
            source: s,
            joint,
            gate: mask,
        });
    }
    bail!("missing FZ volume terminator")
}
fn body_data(rows: &[Shape<'_>], zones: usize) -> Result<Vec<u8>> {
    ensure!(!rows.is_empty(), "body has no targetable volumes");
    let mut data = b"BDD\0\x19\x02\x11\x20".to_vec();
    data.extend(u32::try_from(rows.len())?.to_le_bytes());
    data.extend([0; 4]);
    for r in rows {
        let s = r.source;
        ensure!(
            usize::from(half(s, 4)) < zones && half(s, 6) < 8,
            "unrepresentable body zone or stagger part"
        );
        data.extend(r.joint.to_le_bytes());
        data.extend(u16::MAX.to_le_bytes());
        data.extend(&s[2..8]);
        data.extend([0; 2]);
        data.extend(r.gate.to_le_bytes());
        data.extend([0; 2]);
        data.extend(&s[12..40]);
    }
    data.extend(u16::MAX.to_le_bytes());
    data.extend(u16::MAX.to_le_bytes());
    data.extend([0; 40]);
    Ok(data)
}
fn collision_sphere_row(vita: &Vita<'_>, address: u32) -> Result<[u8; 52]> {
    let source = vita
        .at(address)?
        .get(..16)
        .context("short collision sphere row")?;
    let floats: [f32; 4] =
        core::array::from_fn(|i| f32::from_le_bytes(source[i * 4..i * 4 + 4].try_into().unwrap()));
    ensure!(
        floats.iter().all(|v| v.is_finite()) && floats[3] > 0.0,
        "invalid collision sphere row at {address:#x}"
    );
    let mut row = [0u8; 52];
    row[..12].copy_from_slice(&source[..12]);
    row[48..52].copy_from_slice(&source[12..16]);
    Ok(row)
}

fn base_parameters(
    defense: &Defense,
    wall_row: [u8; 52],
    push_row: Option<[u8; 52]>,
) -> Result<Vec<u8>> {
    // GU 538BC reads a packed stream, including the unaligned float at +21.
    // The exported MOD already uses Frontier model units. Keep its native size.
    let mut data = b"DTB\0".to_vec();
    data.extend(0x15022601u32.to_le_bytes());
    let mut sections = [0; 13];
    sections[0] = 16; // GU 9E454 indexes 16 direction/yaw pairs, including ground death at 11.
    sections[9] = 2; // 712A4 selects the second 52-byte row for set 103.
    sections[10] = u8::from(push_row.is_some()); // 712E8 returns the 52-byte actor push sphere.
    sections[11] = 1; // GU C3144 and C8DDC read the pair returned by 71304
    data.extend(sections);
    data.extend(1.0f32.to_le_bytes());
    // GU AA278/71254 reads +104 as push priority (>4 pushes hunters; large monsters use 8)
    // and C1750/71264 reads +105 (Zinogre em057 uses 3).
    data.extend([8, 3, 0, 0]);
    data.extend((u32::from(defense.part_staggers) << 1).to_le_bytes()); // 9CE0C -> status +936
    data.extend([0; 1 + 20]);
    data.extend(wall_row);
    data.extend(wall_row);
    if let Some(row) = push_row {
        data.extend(row);
    }
    let recognition = i16::try_from(defense.hunter_recognition_frames)
        .context("hunter recognition duration exceeds the GU signed frame field")?;
    data.extend(recognition.to_le_bytes()); // C4194: per-hunter recognition timer
    data.extend([0; 2]); // C8DDC: extra battle phase time after recognition expires
    data.extend([0; 32]); // native neutral direction, retain actor yaw
    Ok(data)
}

fn perception_row(vita: &Vita<'_>, address: u32) -> Result<[u8; 32]> {
    // 81695866 selects a 32-byte profile. 816951A6 tests the distance band,
    // signed height difference and horizontal half-angle for each hunter.
    let source = vita
        .at(address)?
        .get(..32)
        .context("short perception row")?;
    let field = |offset: usize| f32::from_le_bytes(source[offset..offset + 4].try_into().unwrap());
    let (far, near, above, below) = (field(0), field(4), field(8), field(12));
    ensure!(
        [far, above, below].iter().all(|x| x.is_finite() && *x > 0.) && near == 0.,
        "unsupported Frontier perception limits"
    );
    let mut row = [0; 32];
    row[..4].copy_from_slice(&u32::MAX.to_le_bytes()); // GU actor-relative eye
    row[12..16].copy_from_slice(&far.to_le_bytes());
    row[16..20].copy_from_slice(&above.to_le_bytes());
    row[20..24].copy_from_slice(&below.to_le_bytes());
    row[24..26].copy_from_slice(&source[16..18]);
    Ok(row)
}

fn tune_data(b: &[u8], p: &Defense, perception: [u8; 32], cut_part: Option<u8>) -> Result<Vec<u8>> {
    ensure!(
        p.rank < 12 && (1..=8).contains(&p.zones),
        "invalid EMD rank or zone count"
    );
    let species = usize::from(p.species);
    let meta = word(b, 12)? + 192 * species;
    let record = b
        .get(meta..meta + 192)
        .context("missing species parameters")?;
    let hp = i16::from_le_bytes(record[168..170].try_into()?);
    let hp = p.base_hp.unwrap_or(hp);
    ensure!(hp > 0, "invalid base HP");
    let parts = word(b, word(b, 4)? + 4 * p.rank)?;
    ensure!(parts != 0, "missing stagger bank for rank {}", p.rank);
    let parts = parts + 34 * species;
    let parts = b
        .get(parts..parts + 18)
        .context("missing EMD stagger thresholds")?;
    let base = word(record, 12 + 4 * p.rank)?;
    ensure!(base != 0, "missing hitzone bank for rank {}", p.rank);
    // GU 57740: 10 section counts and 35 inverted presence flags at header +8/+18.
    let mut dtt = vec![0; 56];
    dtt[..4].copy_from_slice(b"DTT\0");
    dtt[4..8].copy_from_slice(&20160620u32.to_le_bytes());
    dtt[18..53].fill(1);
    dtt[18] = 0;
    dtt[9] = 1; // GU 57740, perception rows at rEnemyDtTune+120
    dtt.extend(i32::from(hp).to_le_bytes());
    for (part, pair) in parts[..16].as_chunks::<2>().0.iter().enumerate() {
        ensure!(
            i16::from_le_bytes(*pair) >= 0,
            "unsupported negative stagger threshold"
        );
        dtt.extend(pair);
        if cut_part == Some(part as u8) {
            ensure!(
                i16::from_le_bytes(parts[16..18].try_into()?) > 0,
                "missing EMD sever threshold"
            );
            dtt.extend([1, 0, 1, 255]); // one break stage, cut channel
            dtt.extend(&parts[16..18]); // separate ninth EMD durability
            dtt.extend([0; 2]);
        } else {
            dtt.extend([0; 8]);
        }
    }
    if cut_part.is_some() {
        dtt[8] = 3;
        dtt.extend([1, 255, 255]); // 710F0 can inspect all three channel slots
    }
    for bank in [p.initial_bank, p.alternate_bank] {
        let width = 10 * p.zones;
        let start = bank
            .checked_mul(width)
            .and_then(|i| base.checked_add(i))
            .context("invalid hitzone bank")?;
        let rows = b
            .get(start..)
            .and_then(|s| s.get(..width))
            .context("short hitzone bank")?;
        for row in rows.as_chunks::<10>().0 {
            // FZ row starts with hit priority; GU starts with cut/impact/shot.
            ensure!(
                row[4..9].iter().all(|v| *v < 128),
                "signed FZ absorption requires a runtime rule"
            );
            dtt.extend(&row[1..10]);
            dtt.push(0);
        }
        dtt.resize(dtt.len() + (8 - p.zones) * 10, 0);
    }
    dtt.extend(perception);
    dtt.extend([0; 20]);
    Ok(dtt)
}
impl Profile {
    pub(super) fn defense_species_rank(&self) -> Option<(u8, usize)> {
        self.defense.as_ref().map(|p| (p.species, p.rank))
    }
}

pub(super) fn convert(
    p: &Profile,
    tail: Option<&super::tail::Profile>,
    em: &str,
    rig: &Rig,
    elf: Option<&Path>,
    dat: &Path,
    assets: &mut Vec<Asset>,
) -> Result<String> {
    ensure!(
        p.defense.is_some()
            || !p.attacks.is_empty()
            || p.action_parameters.is_some()
            || !p.placement_tables.is_empty(),
        "empty combat profile"
    );
    let mut bindings = String::new();
    let image = if p.defense.is_some() || !p.placement_tables.is_empty() || p.legacy_strikes.is_some() {
        Some(fs::read(
            elf.context("--vita is required for executable tables")?,
        )?)
    } else {
        None
    };
    let vita = image.as_deref().map(Vita::new).transpose()?;
    if !p.placement_tables.is_empty() {
        let vita = vita.as_ref().context("missing placement image")?;
        let mut names = BTreeSet::new();
        for table in &p.placement_tables {
            ensure!(
                !table.name.is_empty()
                    && table
                        .name
                        .bytes()
                        .all(|b| b.is_ascii_uppercase() || b == b'_')
                    && names.insert(&table.name),
                "invalid placement table name"
            );
            let size = table
                .count
                .checked_mul(8)
                .context("invalid placement count")?;
            let bytes = vita
                .at(table.address)?
                .get(..size)
                .context("short placement table")?;
            writeln!(
                bindings,
                "pub const PLACEMENT_{}:[(i32,i32);{}]=[",
                table.name, table.count
            )?;
            for pair in bytes.as_chunks::<8>().0 {
                writeln!(
                    bindings,
                    "({},{}),",
                    i32::from_le_bytes(pair[..4].try_into()?),
                    i32::from_le_bytes(pair[4..].try_into()?)
                )?;
            }
            writeln!(bindings, "];")?;
        }
    }
    let emd = if p.defense.is_some() || p.action_parameters.is_some() {
        pac::decode(fs::read(dat.join("mhfemd.bin"))?)?
    } else {
        Vec::new()
    };
    if let Some(params) = &p.action_parameters {
        let base = word(
            &emd,
            word(&emd, 12)? + 192 * usize::from(params.species) + 176,
        )?;
        ensure!(base != 0, "missing EMD parameter table");
        let mut names = BTreeSet::new();
        for table in &params.float_tables {
            ensure!(
                !table.name.is_empty()
                    && table
                        .name
                        .bytes()
                        .all(|b| b.is_ascii_uppercase() || b.is_ascii_digit() || b == b'_')
                    && names.insert(&table.name)
                    && table.count > 0
                    && table.first < 200
                    && table.count <= 200 - table.first
                    && !table.offsets.is_empty()
                    && table.offsets.iter().all(|&off| off <= 36 && off % 4 == 0),
                "invalid or duplicate EMD float table {}",
                table.name
            );
            writeln!(
                bindings,
                "pub const PARAM_{}: [[f32; {}]; {}] = [",
                table.name,
                table.offsets.len(),
                table.count
            )?;
            for row in table.first..table.first + table.count {
                let mut values = Vec::new();
                for &off in &table.offsets {
                    let value = f32::from_bits(word(&emd, base + 40 * row + off)? as u32);
                    ensure!(value.is_finite(), "nonfinite EMD value in row {row}");
                    values.push(value);
                }
                writeln!(bindings, "    {values:?},")?;
            }
            writeln!(bindings, "];")?;
        }
        for param in &params.fields {
            ensure!(
                param.row < 200
                    && match param.kind {
                        ParameterKind::Float =>
                            param.offset <= 36 && param.offset.is_multiple_of(4),
                        ParameterKind::Short =>
                            param.offset <= 38 && param.offset.is_multiple_of(2),
                    }
                    && !param.name.is_empty()
                    && param
                        .name
                        .bytes()
                        .all(|b| b.is_ascii_uppercase() || b == b'_' || b.is_ascii_digit())
                    && names.insert(&param.name),
                "invalid EMD action parameter"
            );

            let pos = base + 40 * param.row + param.offset;
            match param.kind {
                ParameterKind::Float => {
                    let value = f32::from_bits(word(&emd, pos)? as u32);
                    ensure!(value.is_finite(), "nonfinite EMD parameter");
                    writeln!(bindings, "pub const PARAM_{}:f32={value:?};", param.name)?;
                }
                ParameterKind::Short => {
                    let bytes = emd.get(pos..pos + 2).context("short EMD parameter")?;
                    let value = i16::from_le_bytes(bytes.try_into()?);
                    writeln!(bindings, "pub const PARAM_{}:i16={value};", param.name)?;
                }
            }
        }
    }
    if let Some(defense) = &p.defense {
        let vita = vita.as_ref().context("missing monster parameter image")?;
        let body = shapes(vita.at(defense.sphere_table)?, rig, true)?;
        let mut cut_part = None;
        if let Some(tail) = tail {
            let rule = vita.at(tail.rule)?.get(..2).context("missing sever rule")?;
            ensure!(rule[0] < 8 && rule[1] == 2, "unsupported sever rule");
            ensure!(
                body.iter()
                    .any(|s| s.gate == 1 && half(s.source, 6) == u16::from(rule[0])),
                "missing gated tail volume"
            );
            cut_part = Some(rule[0]);
            writeln!(bindings, "pub const TAIL_PART: u8 = {};", rule[0])?;
        }
        assets.push(Asset {
            kind: 0x1ac7b52d,
            name: format!(r"enemy\hit_data\{em}_bodydata"),
            data: body_data(&body, defense.zones)?,
        });
        let wall_row = defense
            .wall_sphere_table
            .map(|addr| collision_sphere_row(vita, addr))
            .transpose()?
            .unwrap_or([0; 52]);
        let push_row = defense
            .push_sphere_table
            .map(|addr| collision_sphere_row(vita, addr))
            .transpose()?;
        assets.push(Asset {
            kind: 0x59d9c3da,
            name: format!(r"enemy\dt_base\{em}_dtbase"),
            data: base_parameters(defense, wall_row, push_row)?,
        });
        assets.push(Asset {
            kind: 0x48e8ac29,
            name: format!(r"enemy\data\{em}_dttune"),
            data: tune_data(
                &emd,
                defense,
                perception_row(vita, defense.perception_table)?,
                cut_part,
            )?,
        });
    }
    if p.attacks.is_empty() {
        ensure!(p.sdt_family.is_none() && p.legacy_strikes.is_none(), "attack table has no selected rows");
        return Ok(bindings);
    }
    let sdt = p.sdt_family
        .map(|_| pac::decode(fs::read(dat.join("mhfsdt.bin"))?))
        .transpose()?
        .unwrap_or_default();
    let family = match (p.sdt_family, &p.legacy_strikes) {
        (Some(family_id), None) => Some(sdt
            .as_chunks::<28>()
            .0
            .iter()
            .take_while(|h| half(&h[..], 2) < 0x8000)
            .find(|h| half(&h[..], 2) == family_id)
            .context("missing SDT family")?),
        (None, Some(_)) => None,
        _ => bail!("select exactly one attack table"),
    };
    let mut groups = Vec::new();
    let mut geo_ids = Vec::new();
    ensure!(
        (1..=256).contains(&p.attacks.len()),
        "bad number of strikes"
    );
    let mut hde = b"HDE\0\x21\x01\x16\x20".to_vec();
    hde.extend((p.attacks.len() as u32).to_le_bytes());
    hde.extend([0; 4]);
    let mut names = BTreeSet::new();
    let mut directions = Vec::with_capacity(p.attacks.len());

    for (index, atk) in p.attacks.iter().enumerate() {
        ensure!(
            !atk.name.is_empty()
                && atk
                    .name
                    .bytes()
                    .all(|b| b.is_ascii_uppercase() || b.is_ascii_digit() || b == b'_')
                && names.insert(&atk.name),
            "invalid or duplicate attack name {}",
            atk.name
        );
        let (s, bytes, shell) = if let Some(family) = family {
            ensure!(atk.legacy_family.is_none(), "legacy family on an SDT strike");
            ensure!(atk.source_row < half(family, 4), "invalid SDT attack");
            let at = word(family, 8)? + 40 * usize::from(atk.source_row);
            let s = sdt.get(at..at + 40).context("short SDT attack")?;
            let id = half(s, 16);
            ensure!(id < half(family, 6), "SDT shape index out of range");
            // 81E1B136 uses the first shape list in the 32-byte descriptor.
            let ptr = word(&sdt, word(family, 16)? + 32 * usize::from(id))?;
            let bytes = sdt.get(ptr..).context("missing attack shapes")?;
            let shell = if matches!(half(bytes, 0), 121 | 127) {
                let stats = word(family, 20)?;
                ensure!(
                    stats != 0 && usize::from(atk.source_row) < word(family, 24)?,
                    "missing SDT shell parameters"
                );
                let params = stats + 32 * usize::from(atk.source_row);
                let scale = f32::from_bits(word(&sdt, params + 12)? as u32);
                ensure!(scale.is_finite() && scale > 0., "invalid SDT shell scale");
                Some((params, scale))
            } else {
                None
            };
            (s, bytes, shell)
        } else {
            let table = atk.legacy_family.as_ref().or(p.legacy_strikes.as_ref())
                .context("missing legacy attack table")?;
            let vita = vita.as_ref().context("missing legacy attack image")?;
            ensure!(atk.source_row < table.row_count, "invalid legacy attack");
            let s = vita.at(table.rows + 40 * u32::from(atk.source_row))?
                .get(..40).context("short legacy attack")?;
            let id = half(s, 16);
            let bytes = vita.at(vita.ptr(table.geometry + 4 * u32::from(id))?)?;
            (s, bytes, None)
        };
        directions.push(attack_direction(s));
        let raw_duration = atk.duration.unwrap_or(half(s, 2) / 2);
        let duration = active_duration(raw_duration, atk.spawn_tick_consumed)?;
        writeln!(
            bindings,
            "pub const ATTACK_{}: (u16, u32) = ({index}, {duration});",
            atk.name
        )?;
        let id = half(s, 16);
        // 8183AD9E and 8183AFA2 scale only the radius. Baking it keeps GU
        // from multiplying a nonzero capsule endpoint again at submission.
        let radius_scale = if atk.bake_shell_radius {
            shell.context("radius scaling requires a world shell")?.1
        } else {
            1.
        };
        ensure!(!atk.shell_origin || atk.shell_joint.is_none(), "conflicting shell anchors");
        let shell_joint = atk.shell_joint.or(atk.shell_origin.then_some(0));
        let geometry = (id, bytes.as_ptr(), radius_scale.to_bits(), shell_joint);
        let group = if let Some(i) = geo_ids.iter().position(|v| *v == geometry) {
            i
        } else {
            let mut group = Vec::new();
            let rows = shapes(bytes, rig, false)?;
            ensure!(
                rows.iter().all(|r| r.joint >= 0xfffe) || rows.iter().all(|r| r.joint < 0xfffe),
                "mixed actor and world anchors in SDT shape group"
            );
            for r in rows {
                let mut g = [0; 48];
                let joint = if let Some(local) = shell_joint {
                    ensure!(half(r.source, 0) == local && r.gate == 0, "expected shell-local volume");
                    u16::MAX
                } else {
                    r.joint
                };
                g[..2].copy_from_slice(&joint.to_le_bytes());
                g[2..4].copy_from_slice(&u16::MAX.to_le_bytes());
                let kind = if half(r.source, 0) == 126 && r.source[16..28] == r.source[28..40] {
                    0
                } else {
                    half(r.source, 2)
                };
                g[4..6].copy_from_slice(&kind.to_le_bytes());
                g[8..10].copy_from_slice(&r.gate.to_le_bytes());
                g[12..28].copy_from_slice(&r.source[12..28]);
                if atk.bake_shell_radius {
                    let radius = f32::from_bits(word(r.source, 12)? as u32) * radius_scale;
                    g[12..16].copy_from_slice(&radius.to_le_bytes());
                }
                g[32..44].copy_from_slice(&r.source[28..40]);
                group.push(g);
            }
            ensure!(!group.is_empty(), "empty attack shapes");
            groups.push(group);
            geo_ids.push(geometry);
            groups.len() - 1
        };
        let reaction = attack_reaction(s, atk.gu_reaction)?;
        let mut row = [0; 32];
        let delay = (half(s, 0) / 2) * 2;
        row[..2].copy_from_slice(&delay.to_le_bytes());
        if delay != 0 && atk.duration.is_some() {
            writeln!(bindings, "pub const DELAY_{}: f32 = {delay}.0;", atk.name)?;
        }
        if let Some((params, scale)) = shell {
            if atk.shell_turn {
                let degrees = f32::from_bits(word(&sdt, params)? as u32);
                ensure!(degrees.is_finite(), "invalid shell turn rate");
                writeln!(bindings, "pub const TURN_{}: f32 = {degrees:?};", atk.name)?;
            }
            if atk.shell_windup {
                let ticks = half(&sdt, params + 16);
                let windup = ticks
                    .checked_mul(2)
                    .and_then(|n| n.checked_add(delay))
                    .context("shell windup overflow")?;
                row[..2].copy_from_slice(&windup.to_le_bytes());
            }
            let scale = if atk.bake_shell_radius { 1. } else { scale };
            if !atk.callback_sets_scale {
                writeln!(bindings, "pub const SCALE_{}: f32 = {scale:?};", atk.name)?;
            }
        }
        row[2..4].copy_from_slice(&i16::try_from(u32::from(duration) * 2)?.to_le_bytes());
        row[4..6].copy_from_slice(&s[4..6]);
        row[6] = reaction;
        let (hde8, hde9, hde11) = attack_guard_fields(s);
        row[8] = hde8;
        row[9] = hde9;
        row[11] = hde11;
        // FZ 8183F4DE copies SDT +15 to the live strike at +119. GU
        // 178B00 reads the HDE damage flags and selects hunter resistance 24.
        let damage_flags = match (atk.gu_damage_flags, s[15]) {
            (Some(flags), _) => flags,
            (None, 0 | 1) => 0u32,
            (None, 0x40) => 0x40,
            (None, attribute) => bail!("unsupported SDT attack attribute {attribute:#04x}"),
        };
        row[12..16].copy_from_slice(&damage_flags.to_le_bytes());
        // 816F6514 takes stun from SDT +33; GU 168BE8 reads HDE +29
        // as a nonnegative signed byte. Both hunters test the gauge at 50.
        let stun = atk.gu_stun.unwrap_or(s[33]);
        ensure!(stun <= i8::MAX as u8, "stun amount exceeds signed HDE field");
        row[29] = stun;
        // 816F42C6 submits SDT mask 4 and its independent +24 amount
        // to the hunter paralysis accumulator. GU 178B00 uses mask 4 too.
        if word(s, 20)? & 4 != 0 {
            row[16..20].copy_from_slice(&4u32.to_le_bytes());
            row[24] = u8::try_from(word(s, 24)?).context("SDT paralysis exceeds HDE amount")?;
        }
        row[25] = u8::try_from(group)?;
        // GU `sub_16CF28` indexes `byte_173EC24 = [0, 5, 15, 25, 40, 50, 100, 200]`
        // by HDE +31 (`a2 + 158`) to deal destructible stage-object (`uKowareObj`) damage.
        let power = u16::from_le_bytes([s[4], s[5]]);
        row[31] = match power {
            0..=34 => 0,
            35..=54 => 3,
            55..=74 => 4,
            75..=94 => 5,
            _ => 6,
        };
        hde.extend(row);
    }
    writeln!(
        bindings,
        "pub static ATTACK_DIRECTIONS: [mhgu_sdk::monster::direction::AttackDirection; {}] = [",
        directions.len()
    )?;
    for direction in directions {
        writeln!(
            bindings,
            "    mhgu_sdk::monster::direction::AttackDirection::{direction},"
        )?;
    }
    writeln!(bindings, "];")?;
    assets.push(Asset {
        kind: 0x70bb64ba,
        name: format!(r"enemy\hit_data\{em}_attackdata"),
        data: hde,
    });
    assets.push(Asset {
        kind: 0x5653c1b0,
        name: format!(r"enemy\hit_data\{em}_hitsize"),
        data: ShapeGroups::new(groups).encode()?,
    });
    Ok(bindings)
}

#[cfg(test)]
mod tests {
    use super::{Defense, active_duration, attack_direction, attack_guard_fields, attack_reaction};

    #[test]
    fn attack_guard_fields_map_knockback_and_guard_bits() {
        let mut row = [0u8; 40];
        row[10] = 0x84; // mode 4 (0x04) + Guard Up (0x80)
        row[14] = 45;
        assert_eq!(attack_guard_fields(&row), (0x30, 0x00, 45));

        row[10..12].copy_from_slice(&0x0214u16.to_le_bytes()); // SDT 9 / 29 (0x200 + 0x10 + 0x04)
        row[14] = 30;
        assert_eq!(attack_guard_fields(&row), (0x10, 0x01, 30));

        row[10..12].copy_from_slice(&0x0414u16.to_le_bytes()); // SDT 22 (0x400 + 0x10 + 0x04)
        assert_eq!(attack_guard_fields(&row), (0x10, 0x01, 30));

        row[10..12].copy_from_slice(&0x0002u16.to_le_bytes()); // mode 2 overrides mode 4
        assert_eq!(attack_guard_fields(&row), (0x00, 0x00, 30));
    }

    #[test]
    fn active_duration_accounts_for_spawn_tick_consumption() {
        assert_eq!(active_duration(10, false).unwrap(), 10);
        assert_eq!(active_duration(10, true).unwrap(), 9);
        assert!(active_duration(1, true).is_err());
        assert!(active_duration(0, false).is_err());
    }

    #[test]
    fn direction_modes_follow_vita_precedence_and_signed_rounding() {
        let mut row = [0u8; 40];
        row[10] = 4;
        assert_eq!(attack_direction(&row), "Native");
        row[10] = 6;
        row[12] = 90;
        assert_eq!(attack_direction(&row), "OwnerAtSpawn(16384)");
        row[12] = (-90i8) as u8;
        assert_eq!(attack_direction(&row), "OwnerAtSpawn(-16383)");
        row[11] = 1;
        assert_eq!(attack_direction(&row), "RelativeToHunter(-16384)");
    }

    #[test]
    fn sdt_reaction_uses_the_entire_halfword() {
        let mut row = [0; 32];
        row[6] = 2;
        assert_eq!(attack_reaction(&row, None).unwrap(), 2);
        row[7] = 1;
        assert!(attack_reaction(&row, None).is_err());
        assert_eq!(attack_reaction(&row, Some(43)).unwrap(), 43);
    }

    #[test]
    fn base_parameters_packs_wall_and_push_spheres_before_recognition() {
        let defense = Defense {
            base_hp: None,
            sphere_table: 0,
            wall_sphere_table: None,
            push_sphere_table: None,
            perception_table: 0,
            part_staggers: true,
            hunter_recognition_frames: 60,
            species: 146,
            rank: 7,
            zones: 7,
            initial_bank: 2,
            alternate_bank: 3,
        };
        let mut wall_row = [0u8; 52];
        wall_row[4..8].copy_from_slice(&160.0f32.to_le_bytes());
        wall_row[48..52].copy_from_slice(&600.0f32.to_le_bytes());
        let mut push_row = [0u8; 52];
        push_row[4..8].copy_from_slice(&200.0f32.to_le_bytes());
        push_row[48..52].copy_from_slice(&300.0f32.to_le_bytes());

        let dtb = super::base_parameters(&defense, wall_row, Some(push_row)).unwrap();
        assert_eq!(dtb.len(), 246);
        assert_eq!(dtb[8 + 9], 2);
        assert_eq!(dtb[8 + 10], 1);
        assert_eq!(dtb[8 + 11], 1);
        assert_eq!(&dtb[54..106], &wall_row);
        assert_eq!(&dtb[106..158], &wall_row);
        assert_eq!(&dtb[158..210], &push_row);
        assert_eq!(&dtb[210..212], &60i16.to_le_bytes());
    }
}
