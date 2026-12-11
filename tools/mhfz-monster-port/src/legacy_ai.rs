//! Compile the three ground selection tables used by a legacy FZ actor.
use super::behavior::Vita;
use anyhow::{Context, Result, ensure};
use serde::Deserialize;
use std::{collections::BTreeSet, fmt::Write};

#[derive(Deserialize)]
#[serde(deny_unknown_fields)]
pub(super) struct Profile {
    selector: u32,
    ai_descriptor: u32,
    distances: u32,
}

pub(super) fn idle_commands() -> Result<Vec<u8>> {
    let mut groups = vec![Vec::new(); 21];
    groups[0] = vec![vec![255]; 4];
    groups[0][0] = vec![0, 3, 128, 0x20, 0, 255];
    groups[0][3] = groups[0][0].clone();
    super::behavior::encode(&groups)
}

fn take(script: &mut &[u8]) -> Result<u8> {
    let (byte, rest) = script.split_first().context("truncated legacy AI script")?;
    *script = rest;
    Ok(*byte)
}

fn expect(script: &mut &[u8], bytes: &[u8]) -> Result<()> {
    *script = script.strip_prefix(bytes).with_context(|| {
        format!(
            "expected legacy AI bytes {bytes:02x?}, found {:02x?}",
            &script[..script.len().min(bytes.len())]
        )
    })?;
    Ok(())
}

fn bands(script: &mut &[u8], used: &mut BTreeSet<u8>) -> Result<[[u8; 32]; 5]> {
    expect(script, &[0x83, 0, 4])?;
    let mut out = [[0; 32]; 5];
    for (i, buckets) in out.iter_mut().enumerate() {
        expect(script, &[0x83, (i + 1) as u8, 0x80, 0])?;
        let count = take(script)?;
        let mut start = 0;
        for case in 1..=count {
            expect(script, &[0x80, case])?;
            let weight = usize::from(take(script)?);
            expect(script, &[0x82, 3])?;
            let slot = take(script)?;
            let end = start + weight;
            buckets
                .get_mut(start..end)
                .context("invalid legacy AI weight")?
                .fill(slot);
            if weight != 0 {
                used.insert(slot);
            }
            start = end;
        }
        ensure!(start == buckets.len(), "incomplete legacy AI distance band");
        expect(script, &[0x80, 255])?;
    }
    expect(script, &[0x83, 255])?;
    Ok(out)
}

fn requests(script: &mut &[u8]) -> Result<Vec<(u8, u8)>> {
    let mut actions = Vec::new();
    while script.starts_with(&[5]) {
        take(script)?;
        actions.push((take(script)?, take(script)?));
        expect(script, &[0])?;
    }
    Ok(actions)
}

pub(super) fn extract(profile: &Profile, vita: &Vita<'_>) -> Result<String> {
    let mut script = vita.at(profile.selector)?;
    let mut used = BTreeSet::new();
    // 79 calls the species function (selector 1). 09 has a separate
    // in-flight request; each ground branch follows its else marker.
    expect(
        &mut script,
        &[0x79, 0, 1, 1, 0x79, 1, 1, 9, 0, 5, 2, 1, 0, 9, 1],
    )?;
    let awake = bands(&mut script, &mut used)?;
    expect(
        &mut script,
        &[9, 2, 0x79, 2, 9, 0, 5, 2, 1, 0, 9, 1, 0x35, 0],
    )?;
    let enraged = bands(&mut script, &mut used)?;
    expect(&mut script, &[0x35, 1])?;
    let calm = bands(&mut script, &mut used)?;
    expect(&mut script, &[0x35, 2, 9, 2, 0x79, 3, 255, 1])?;
    let mut limits = [0.; 4];
    for (i, limit) in limits.iter_mut().enumerate() {
        *limit = f32::from_bits(vita.ptr(profile.distances + 4 * i as u32)?);
        ensure!(limit.is_finite() && *limit > 0., "bad legacy AI distance");
    }
    ensure!(
        limits.windows(2).all(|pair| pair[0] < pair[1]),
        "unordered legacy AI distances"
    );
    let mut code = format!(
        "pub const DISTANCE_LIMITS: [f32; 4] = {limits:?};\npub const SELECTOR: [[[u8; 32]; 5]; 3] = {:?};\n",
        [calm, enraged, awake],
    );
    code.push_str("pub fn requests(slot: u8, behind: bool) -> &'static [(u8, u8)] {\n    match (slot, behind) {\n");
    let table = vita.ptr(profile.ai_descriptor + 18 * 4)?;
    for slot in used {
        let mut leaf = vita.at(vita.ptr(table + 4 * u32::from(slot))?)?;
        if leaf.starts_with(&[0x14, 0, 90]) {
            expect(&mut leaf, &[0x14, 0, 90])?;
            let behind = requests(&mut leaf)?;
            expect(&mut leaf, &[0x14, 1])?;
            let ahead = requests(&mut leaf)?;
            expect(&mut leaf, &[0x14, 2, 255, 2])?;
            writeln!(code, "        ({slot}, true) => &{behind:?},")?;
            writeln!(code, "        ({slot}, false) => &{ahead:?},")?;
        } else {
            let actions = requests(&mut leaf)?;
            expect(&mut leaf, &[255, 2])?;
            ensure!(!actions.is_empty(), "empty reachable legacy macro {slot}");
            writeln!(code, "        ({slot}, _) => &{actions:?},")?;
        }
    }
    code.push_str("        _ => &[],\n    }\n}\n");
    Ok(code)
}
