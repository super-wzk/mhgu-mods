//! Private SRQR banks loaded by the species plugin from its enemy ARC.
use anyhow::{Context, Result, ensure};
use mhf_resource::{pac, rig::Rig};
use mhgu_resource::arc::{self, Asset};
use serde::Deserialize;
use std::{collections::BTreeSet, fmt::Write, fs, path::Path};

#[derive(Deserialize)]
#[serde(deny_unknown_fields)]
pub(super) struct Profile {
    requests: String,
    last_request: u8,
    banks: Vec<Bank>,
    motion_timeline: Option<Timeline>,
}

#[derive(Deserialize)]
#[serde(deny_unknown_fields)]
struct Timeline {
    directory: usize,
    species: u8,
}

#[derive(Deserialize)]
#[serde(deny_unknown_fields)]
struct Bank {
    name: String,
    snp: String,
    program: u8,
    cues: Option<Vec<u8>>,
}

pub(super) fn convert(
    profile: &Profile,
    dat: &Path,
    em: &str,
    rig: &Rig,
    assets: &mut Vec<Asset>,
    bindings: &mut String,
) -> Result<()> {
    let requests =
        fs::read(dat.join(&profile.requests)).with_context(|| profile.requests.clone())?;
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
        let all = (0..=profile.last_request).collect::<Vec<_>>();
        let cues = bank.cues.as_deref().unwrap_or(&all);
        ensure!(
            cues.iter().copied().collect::<BTreeSet<_>>().len() == cues.len()
                && cues.iter().all(|cue| *cue <= profile.last_request),
            "invalid cue list in sound bank {}",
            bank.name
        );
        assets.extend(
            mhfz2mhgu::sound::monster(&snp, &requests, bank.program, cues, &path)
                .with_context(|| format!("{} program {}", bank.snp, bank.program))?,
        );
        writeln!(
            bindings,
            "pub const SOUND_{}: &core::ffi::CStr = c{:?};",
            bank.name.to_ascii_uppercase(),
            path
        )?;
    }
    if let Some(timeline) = &profile.motion_timeline {
        ensure!(
            names.contains("base") && names.contains("plus"),
            "motion timeline requires base and plus sound banks"
        );
        let data = pac::decode(
            fs::read(dat.join("mhfdat.bin")).context("read motion sound table in mhfdat.bin")?,
        )?;
        let lmt = &assets
            .iter()
            .find(|a| a.kind == arc::MOTION)
            .context("missing motion bank for sound timeline")?
            .data;
        timeline.bind(&data, rig, lmt, profile.last_request, bindings)?;
    }
    Ok(())
}

/// 81D93642 selects the clip directory; 81D93B1C walks 16-byte source rows.
/// These species use unconditional events with an optional alternate program.
impl Timeline {
    fn bind(
        &self,
        data: &[u8],
        rig: &Rig,
        lmt: &[u8],
        last_request: u8,
        bindings: &mut String,
    ) -> Result<()> {
        fn word(b: &[u8], pos: usize) -> Result<usize> {
            Ok(u32::from_le_bytes(
                *b.get(pos..)
                    .and_then(|s| s.first_chunk())
                    .context("short motion sound field")?,
            ) as usize)
        }
        // Other species dispatch the same final halfword to different programs or callbacks.
        ensure!(
            matches!(self.species, 95 | 146),
            "unsupported motion sound routing for species {}",
            self.species
        );
        let species = word(data, self.directory)?;
        ensure!(species != 0, "empty motion sound directory");
        let table = word(data, species + 4 * usize::from(self.species))?;
        ensure!(table != 0, "no motion sounds for species {}", self.species);
        let slots = u16::from_le_bytes(lmt[6..8].try_into()?);
        bindings.push_str("pub fn motion_sounds(clip: u16) -> &'static [(u16, bool, u8, u16)] {\n    match clip {\n");
        for clip in 0..usize::from(slots) {
            let slot = word(lmt, 8 + 4 * clip)?;
            if slot == 0 {
                continue;
            }
            let frames = word(lmt, slot + 8)?;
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
                // Layer, probability, alternate requests and species-specific conditions.
                // 81D94382 selects the extra program when the final halfword is one.
                let layer = row[5] == 0
                    || self.species == 95 && matches!(clip, 20 | 26) && row[5] == 1;
                ensure!(
                    layer && row[6..14] == [0; 8] && row[14] <= 1 && row[15] == 0,
                    "unsupported motion sound fields in clip {clip} at frame {frame}: {row:02x?}"
                );
                ensure!(
                    usize::from(frame) < frames && cue <= u16::from(last_request),
                    "out-of-range sound request {cue} at clip {clip} frame {frame}"
                );
                let bone = u16::from(row[4]);
                let joint = rig
                    .by_id
                    .get(&bone)
                    .with_context(|| format!("unknown sound joint {bone} in clip {clip}"))?;
                events.push((
                    frame,
                    row[14] == 1,
                    u8::try_from(cue)?,
                    u16::try_from(*joint)?,
                ));
            }
            events.sort_by_key(|event| event.0);
            writeln!(bindings, "        {clip} => &{events:?},")?;
        }
        bindings.push_str("        _ => &[],\n    }\n}\n");
        Ok(())
    }
}
