//! Convert Frontier gathering points and weighted item lists to GU DTP and PSB.
use anyhow::{Context, Result, ensure};
use mhgu_resource::arc::Asset;
use serde::Deserialize;

#[derive(Deserialize)]
#[serde(deny_unknown_fields)]
pub(super) struct Profile {
    items: Vec<(u16, u16)>,
}

pub(super) fn assets(
    em: &str,
    profile: &Profile,
    include_tail: bool,
    dat: &[u8],
    species: u8,
    rank: usize,
    rig: &mhf_resource::rig::Rig,
    assets: &mut Vec<Asset>,
) -> Result<Option<[i16; 3]>> {
    // 816929F8 selects 40-byte gathering records. 81F9137C selects the
    // active detached row by flags and reads count and radius at +24/+26.
    let ptr = |at: usize| -> Result<usize> {
        Ok(u32::from_le_bytes(
            dat.get(at..)
                .and_then(|s| s.first_chunk())
                .copied()
                .context("truncated mhfdat gathering table")?,
        ) as usize)
    };
    ensure!(rank < 12, "invalid gathering rank");
    let root = ptr(312)?;
    let rows = ptr(root + 12 * usize::from(species))?;
    ensure!(root != 0 && rows != 0, "missing species gathering rows");
    let mut tail = None;
    let mut body = None;
    let mut terminated = false;
    for row in dat
        .get(rows..)
        .context("invalid gathering directory")?
        .chunks_exact(40)
    {
        let half = |at| u16::from_le_bytes([row[at], row[at + 1]]);
        let flags = half(30);
        if flags & 0x8000 != 0 {
            terminated = true;
            break;
        }
        if flags == 1 && half(rank * 2) != u16::MAX {
            ensure!(
                body.is_none() && row[34..40] == [0; 6],
                "unsupported multiple or offset corpse carve points"
            );
            let id = u16::from(row[32]);
            let joint = if id == 0 {
                255
            } else {
                u8::try_from(
                    *rig.by_id
                        .get(&id)
                        .context("unknown corpse gathering joint")?,
                )?
            };
            body = Some((u8::try_from(half(24))?, half(26), half(rank * 2), joint));
        }
        if include_tail && flags & 2 != 0 && half(rank * 2) != u16::MAX {
            ensure!(
                flags == 3 && tail.is_none(),
                "unsupported conditional or multiple tail carve rows"
            );
            let offset = [34, 36, 38].map(|at| i16::from_le_bytes([row[at], row[at + 1]]));
            tail = Some((u8::try_from(half(24))?, half(26), half(rank * 2), offset));
        }
    }
    ensure!(terminated, "unterminated species gathering table");
    ensure!(!include_tail || tail.is_some(), "missing tail carve row");
    ensure!(
        tail.is_some() || body.is_some(),
        "no gathering point for requested rank"
    );
    // 5575C consumes the 77-byte DTP header, 12 bytes per point,
    // then 24 bytes for each severed object.
    let mut parts = vec![0; 77];
    parts[..4].copy_from_slice(b"DTP\0");
    parts[4..8].copy_from_slice(&20160203u32.to_le_bytes());
    parts[10] = u8::from(tail.is_some()) + u8::from(body.is_some());
    parts[13] = u8::from(tail.is_some());
    if let Some((count, radius, _, _)) = tail {
        ensure!(count != 0 && radius != 0, "empty tail carve volume");
        parts.extend([1, count, 0, 0]); // AC730 selects type 1.
        parts.extend(f32::from(radius).to_le_bytes());
        parts.extend([0, 255, 0, 0]);
    }
    if let Some((count, radius, _, joint)) = body {
        ensure!(count != 0 && radius != 0, "empty corpse carve volume");
        parts.extend([0, count, 0, 0]); // AC6C4 selects the first type 0 row.
        parts.extend(f32::from(radius).to_le_bytes());
        parts.extend([0, joint, 0, 0]);
    }
    if tail.is_some() {
        // 74038 reads the child's orientation, playback speed and floor offset.
        parts.extend([0; 16]);
        parts.extend(1f32.to_le_bytes());
        parts.extend(0f32.to_le_bytes());
    }
    assets.push(Asset {
        kind: 0x1bbc291e,
        name: format!(r"enemy\dt_base\{em}_00_dtbparts"),
        data: parts,
    });

    // 8185C456 sums (weight, Frontier item ID) halfword pairs to the FFFF
    // terminator. Preserve their order and distribution across all GU ranks:
    // the three quests select the same Frontier species, variant and EMD rank.
    let directory = ptr(288)?;
    let mut data = vec![255; 26];
    data[..4].copy_from_slice(&0x14120103u32.to_le_bytes());
    let mut rows = 0u8;
    // ABA9C uses PSB byte 8 for the tail and byte 5 for the corpse.
    for (header, list) in [(8, tail.map(|t| t.2)), (5, body.map(|b| b.2))] {
        let Some(list) = list else { continue };
        let table = ptr(directory + 4 * usize::from(list))?;
        ensure!(
            directory != 0 && table != 0,
            "missing Frontier carve list {list}"
        );
        let first = rows;
        data[header] = first;
        let mut end = false;
        for row in dat
            .get(table..)
            .context("invalid carve list")?
            .chunks_exact(4)
        {
            let weight = u16::from_le_bytes(row[..2].try_into()?);
            if weight == u16::MAX {
                end = true;
                break;
            }
            let source = u16::from_le_bytes(row[2..].try_into()?);
            let mut mapped = profile.items.iter().filter(|(id, _)| *id == source);
            let &(_, item) = mapped.next().with_context(|| {
                format!("no confirmed GU item for Frontier {source:#06x} in carve list {list}")
            })?;
            ensure!(
                mapped.next().is_none() && item != 0 && item != u16::MAX,
                "invalid item map for {source:#06x}"
            );
            ensure!(
                (1..255).contains(&weight) && rows < 79,
                "unrepresentable carve list"
            );
            data.extend([weight as u8, 1]);
            data.extend(item.to_le_bytes());
            rows += 1;
        }
        ensure!(end && rows > first, "empty or unterminated carve list");
        data.extend([255, 255, 0, 0]);
        rows += 1;
    }
    data[4] = rows;
    for _ in rows..80 {
        data.extend([255, 255, 0, 0]);
    }
    for rank in 0..5 {
        assets.push(Asset {
            kind: 0x33a84e14,
            name: format!(r"enemy\hagi\hagi_s{rank}_{em}_00"),
            data: data.clone(),
        });
    }
    Ok(tail.map(|t| t.3))
}
