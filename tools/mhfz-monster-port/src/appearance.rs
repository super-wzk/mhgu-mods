//! Map Vita object/local-material visibility to independent GU PartsDisp groups.
use super::behavior::Vita;
use anyhow::{Context, Result, ensure};
use mhf_resource::fmod::{Component, Fmod};
use std::{
    collections::{BTreeMap, BTreeSet},
    fmt::Write,
};

#[derive(serde::Deserialize)]
#[serde(deny_unknown_fields)]
pub(super) struct Profile {
    directory: u32,
    base: Vec<u8>,
    by_stagger: Vec<(u8, u8)>,
    preserve: Vec<u8>,
    break_rows: u32,
    count: usize,
    species: u16,
}

pub(super) struct Layout {
    pub draws: BTreeMap<(usize, u32), u16>,
    pub bindings: String,
}

pub(super) fn table(vita: &Vita<'_>, directory: u32, index: u8) -> Result<BTreeMap<(usize, usize), bool>> {
    let address = vita.ptr(directory + 4 * u32::from(index))?;
    let mut values = BTreeMap::new();
    for row in vita.at(address)?.chunks_exact(4) {
        if (row[1] as i8) < 0 {
            return Ok(values);
        }
        ensure!(row[2] <= 1 && row[0] < 128, "invalid Vita visibility row");
        let key = (usize::from(row[0]), usize::from(row[1]));
        ensure!(
            values.insert(key, row[2] != 0).is_none(),
            "duplicate visibility row"
        );
    }
    anyhow::bail!("unterminated Vita visibility table {index}");
}

pub(super) fn read(
    spec: &Profile,
    vita: &Vita<'_>,
    f: &Fmod<'_>,
    detached: &[usize],
) -> Result<Layout> {
    // A missing row inherits the model's original opacity.
    let mut base = BTreeMap::new();
    for &index in &spec.base {
        base.extend(table(vita, spec.directory, index)?);
    }
    let mut inherited = BTreeSet::new();
    for &index in &spec.preserve {
        inherited.extend(table(vita, spec.directory, index)?.into_keys());
    }
    let mut switches = BTreeMap::new();
    for &(index, part) in &spec.by_stagger {
        ensure!(part < 8, "invalid stagger part");
        for (key, after) in table(vita, spec.directory, index)? {
            ensure!(
                switches.insert(key, (part, after)).is_none(),
                "overlapping conditional visibility"
            );
        }
    }
    let objects: Vec<_> = f.objects().collect();
    let body_count = objects.len() - detached.len();
    let mut draws = BTreeMap::new();
    let mut conditions = BTreeMap::new();
    let keys: BTreeSet<_> = base.keys().chain(switches.keys()).copied().collect();
    for (object, slot) in keys {
        if detached.contains(&object) || inherited.contains(&(object, slot)) {
            continue;
        }
        let before = *base.get(&(object, slot)).unwrap_or(&true);
        let (part, after) = switches
            .get(&(object, slot))
            .copied()
            .unwrap_or((255, before));
        if before && after {
            continue;
        }
        let mats = objects
            .get(object)
            .context("missing visibility object")?
            .components
            .iter()
            .find_map(|c| match c {
                Component::MaterialList(list) => Some(&list.values),
                _ => None,
            })
            .context("missing local material palette")?;
        let material = *mats.get(slot).context("visibility slot outside palette")?;
        ensure!(
            mats.iter().filter(|&&m| m == material).count() == 1,
            "ambiguous local material"
        );
        let next = u16::try_from(body_count + conditions.len())?;
        let group = *conditions.entry((part, before, after)).or_insert(next);
        let body = object - detached.iter().filter(|&&n| n < object).count();
        draws.insert((body, material), group);
    }
    let mut bindings = String::from("pub const BODY_VISIBILITY: &[(u16, u8, bool, bool)] = &[\n");
    for ((part, before, after), group) in conditions {
        writeln!(bindings, "    ({group}, {part}, {before}, {after}),")?;
    }
    bindings.push_str("];\npub const BREAK_CREDIT: &[(u8, u8, u16)] = &[\n");
    let rows = vita
        .at(spec.break_rows)?
        .get(..spec.count.checked_mul(28).context("break row count")?)
        .context("truncated Vita break rows")?;
    for row in rows.chunks_exact(28) {
        let species = u16::from_le_bytes([row[0], row[1]]);
        let (part, count) = (row[2], row[3]);
        let bit = u16::from_le_bytes([row[6], row[7]]);
        ensure!(
            species == spec.species && part < 8 && count > 0 && (1..16).contains(&bit),
            "invalid break credit row"
        );
        writeln!(bindings, "    ({part}, {count}, {}),", 1u16 << bit)?;
    }
    bindings.push_str("];\n");
    Ok(Layout { draws, bindings })
}
