use super::Tables;
use crate::{Error, emc::ImageLayout};
use alloc::{vec, vec::Vec};

fn set_word(bytes: &mut [u8], at: usize, value: usize) -> Result<(), Error> {
    let value = u32::try_from(value).map_err(|_| Error::new("EMC offset exceeds 32 bits"))?;
    bytes[at..at + 4].copy_from_slice(&value.to_le_bytes());
    Ok(())
}

fn align(out: &mut Vec<u8>) {
    out.resize(out.len().next_multiple_of(16), 0);
}

pub(crate) fn pack(tables: &Tables) -> Result<Vec<u8>, Error> {
    let mut bytes = vec![0; 16 + 21 * 16];
    bytes[..12].copy_from_slice(b"EMC\0\x04\x08\x12\x20\x15\0\0\0");
    for (id, slots) in tables.iter().enumerate() {
        let dir = bytes.len();
        set_word(&mut bytes, 16 + id * 16, slots.len())?;
        set_word(&mut bytes, 20 + id * 16, dir)?;
        bytes.resize(dir + slots.len() * 16, 0);
        for (index, script) in slots.iter().enumerate() {
            super::validate_script(script, id, tables[0].len(), tables[1].len())
                .map_err(|e| Error::new(alloc::format!("slot {id}:{index}: {e}")))?;
            let start = bytes.len();
            set_word(&mut bytes, dir + index * 16, script.len())?;
            set_word(&mut bytes, dir + index * 16 + 4, start)?;
            bytes.extend(script);
            align(&mut bytes);
        }
    }
    Ok(bytes)
}

/// A nonstandard layout stores directories and gaps only. Script bodies still
/// come from the editable state definitions, including overlapping slices.
pub(crate) fn restore(mut image: Vec<u8>, tables: &Tables) -> Result<Vec<u8>, Error> {
    let layout = ImageLayout::directory(&image)?;
    let mut used = vec![false; image.len()];
    used[..352].fill(true);
    for (id, slots) in layout.slots.iter().enumerate() {
        let dir = layout.directories[id];
        used[dir..dir + slots.len() * 16].fill(true);
    }
    let mut relocated =
        alloc::collections::BTreeMap::<(usize, usize), Vec<core::ops::Range<usize>>>::new();
    for (id, slots) in tables.iter().enumerate() {
        let old = &layout.slots[id];
        let mut dir = layout.directories[id];
        if old.len() != slots.len() {
            align(&mut image);
            let new = image.len();
            image.extend_from_within(dir..dir + old.len().min(slots.len()) * 16);
            image.resize(new + slots.len() * 16, 0);
            set_word(&mut image, 16 + id * 16, slots.len())?;
            set_word(&mut image, 20 + id * 16, new)?;
            dir = new;
        }
        for (index, script) in slots.iter().enumerate() {
            let original = old.get(index).filter(|r| {
                r.len() == script.len()
                    && (*r)
                        .clone()
                        .zip(script)
                        .all(|(at, &b)| !used[at] || image[at] == b)
            });
            let start = if let Some(range) = original {
                used[range.clone()].fill(true);
                image[range.clone()].copy_from_slice(script);
                range.start
            } else if let Some(prior) = old
                .get(index)
                .and_then(|r| relocated.get(&(r.start, r.end)))
                .and_then(|ranges| ranges.iter().find(|r| &image[(*r).clone()] == script))
            {
                prior.start
            } else {
                align(&mut image);
                let at = image.len();
                image.extend(script);
                if let Some(r) = old.get(index) {
                    relocated
                        .entry((r.start, r.end))
                        .or_default()
                        .push(at..image.len());
                }
                at
            };
            set_word(&mut image, dir + 16 * index, script.len())?;
            set_word(&mut image, dir + 16 * index + 4, start)?;
        }
    }
    ImageLayout::read(&image)?;
    Ok(image)
}
