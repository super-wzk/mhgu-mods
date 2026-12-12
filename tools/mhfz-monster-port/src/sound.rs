//! Private SRQR banks loaded by the species plugin from its enemy ARC.
use crate::motion::Clips;
use anyhow::{Context, Result, ensure};
use mhgu_resource::arc::Asset;
use serde::Deserialize;
use std::{collections::BTreeSet, fmt::Write, fs, path::Path};

#[derive(Deserialize)]
#[serde(deny_unknown_fields)]
pub(super) struct Profile {
    last_request: u8,
    banks: Vec<Bank>,
}

#[derive(Deserialize)]
#[serde(deny_unknown_fields)]
struct Bank {
    name: String,
    snp: String,
    program: u8,
}

pub(super) fn convert(
    monster: &super::Monster<'_>,
    dat: &Path,
    data: &[u8],
    clips: &Clips,
    alternate_table: Option<u16>,
    assets: &mut Vec<Asset>,
    bindings: &mut String,
) -> Result<()> {
    let Some(profile) = &monster.profile.sound else {
        return Ok(());
    };
    let em = monster.tag;
    let requests =
        fs::read(dat.join("sound/em999.snd")).context("read common monster sound requests")?;
    let mut names = BTreeSet::new();
    for bank in &profile.banks {
        ensure!(
            !bank.name.is_empty()
                && bank
                    .name
                    .bytes()
                    .all(|c| c.is_ascii_lowercase() || c.is_ascii_digit() || c == b'_'),
            "invalid sound bank name {:?}",
            bank.name
        );
        ensure!(
            names.insert(bank.name.as_str()),
            "duplicate sound bank {}",
            bank.name
        );
        let path = format!(r"sound\se\em\{em}\{}", bank.name);
        let snp = fs::read(dat.join(&bank.snp)).with_context(|| bank.snp.clone())?;
        assets.extend(
            mhfz2mhgu::sound::monster(&snp, &requests, bank.program, profile.last_request, &path)
                .with_context(|| format!("{} program {}", bank.snp, bank.program))?,
        );
        writeln!(
            bindings,
            "pub const SOUND_{}: &core::ffi::CStr = c{:?};",
            bank.name.to_ascii_uppercase(),
            path
        )?;
    }
    bind_timeline(
        monster,
        data,
        clips,
        alternate_table,
        profile.last_request,
        bindings,
    )
}

/// 81D93642 selects the clip directory, then 81D93B1C dispatches 16-byte rows
/// on the motion channel that crossed the event frame.
fn bind_timeline(
    monster: &super::Monster<'_>,
    data: &[u8],
    clips: &Clips,
    alternate_table: Option<u16>,
    last_request: u8,
    bindings: &mut String,
) -> Result<()> {
    let id = monster.profile.source_species()?;
    let rig = monster.rig;
    fn word(b: &[u8], pos: usize) -> Result<usize> {
        Ok(u32::from_le_bytes(
            *b.get(pos..)
                .and_then(|s| s.first_chunk())
                .context("short motion sound field")?,
        ) as usize)
    }
    let table = match alternate_table {
        Some(index) => {
            let directory = word(data, 0x5c0)?;
            ensure!(directory != 0, "missing alternate motion sound directory");
            let row = directory + 8 * usize::from(index);
            ensure!(
                word(data, row)? as u16 == u16::from(id),
                "alternate sound table {index} does not belong to species {id}"
            );
            let table = word(data, row + 4)?;
            ensure!(table != 0, "empty alternate sound table {index}");
            table
        }
        None => {
            let directory = word(data, 0x8fc)?;
            if directory == 0 {
                0
            } else {
                word(data, directory + 4 * usize::from(id))?
            }
        }
    };
    bindings.push_str(
        "pub fn motion_sounds(clip: u16) -> &'static [(u16, bool, u8, u16)] {\n    match clip {\n",
    );
    let mut parameters = String::new();
    for (&clip, motion) in clips {
        if table == 0 {
            break;
        }
        let start = word(data, table + 8 * clip)?;
        let count = word(data, table + 8 * clip + 4)?;
        if count == 0 {
            continue;
        }
        ensure!(start != 0, "missing sound events for clip {clip}");
        let rows = data
            .get(start..)
            .and_then(|b| b.get(..count.checked_mul(16)?))
            .with_context(|| format!("truncated sound events for clip {clip}"))?;
        let mut events = Vec::with_capacity(count);
        for row in rows.as_chunks::<16>().0 {
            let frame = u16::from_le_bytes([row[0], row[1]]);
            let cue = u16::from_le_bytes([row[2], row[3]]);
            if !motion.active.contains(&usize::from(row[5])) {
                continue;
            }
            let parameter = i16::from_le_bytes([row[12], row[13]]);
            ensure!(
                row[6..12] == [0; 6] && row[14] <= 1 && row[15] == 0,
                "unsupported motion sound fields in clip {clip} at frame {frame}: {row:02x?}"
            );
            ensure!(
                u32::from(frame) < motion.frames && cue <= u16::from(last_request),
                "out-of-range sound request {cue} at clip {clip} frame {frame}"
            );
            let bone = u16::from(row[4]);
            let joint = rig
                .by_id
                .get(&bone)
                .with_context(|| format!("unknown sound joint {bone} in clip {clip}"))?;
            let extra = row[14] == 1;
            let cue = u8::try_from(cue)?;
            events.push((frame, extra, cue, u16::try_from(*joint)?, parameter));
        }
        if events.is_empty() {
            continue;
        }
        events.sort_by_key(|event| event.0);
        let normal: Vec<_> = events.iter().map(|&(f, b, c, j, _)| (f, b, c, j)).collect();
        writeln!(bindings, "        {clip} => &{normal:?},")?;
        for (index, &(_, _, _, _, parameter)) in events.iter().enumerate() {
            if parameter != 0 {
                writeln!(parameters, "        ({clip}, {index}) => {parameter},")?;
            }
        }
    }
    bindings.push_str("        _ => &[],\n    }\n}\n");
    // +12 is an opaque signed field for the species' native audio dispatcher.
    if parameters.is_empty() {
        return Ok(());
    }
    bindings.push_str(
        "pub fn motion_sound_parameter(clip: u16, row: usize) -> i16 {\n    match (clip, row) {\n",
    );
    bindings.push_str(&parameters);
    bindings.push_str("        _ => 0,\n    }\n}\n");
    Ok(())
}
