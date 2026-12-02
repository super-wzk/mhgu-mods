//! Relocatable, lossless EMCASM assembly for GU 1.4 rEnemyCmd resources.
use crate::Error;
use crate::emc::{MNEMONICS, ImageLayout, decode_hex, hex, instruction_width, operands};
use alloc::{
    collections::{BTreeMap, BTreeSet},
    format,
    string::String,
    vec::Vec,
};
use core::fmt::Write;
use mhgu_sdk::monster::emc::insn_len;

pub const HEADER: &str = "emcasm 1";
fn content(line: &str) -> &str {
    line.split("//").next().unwrap_or("").trim()
}

pub fn disassemble(kind: u16, bytes: &[u8]) -> Result<String, Error> {
    let layout = ImageLayout::read(bytes)?;
    let mut records = BTreeMap::new();
    let mut labels = BTreeSet::new();
    let mut directories = BTreeSet::new();
    let mut ends = BTreeSet::new();
    let mut scripts = BTreeMap::new();
    for (t, slots) in layout.slots.iter().enumerate() {
        let dir = layout.directories[t];
        labels.insert(dir);
        if !slots.is_empty() {
            directories.insert(dir);
        }
        let h = 16 + 16 * t;
        records.insert(
            h,
            format!(
                "table {} L{dir:x} {} // {t}",
                slots.len(),
                hex(&bytes[h + 8..h + 16])
            ),
        );
        for (i, range) in slots.iter().enumerate() {
            let (s, e) = (range.start, range.end);
            let row = dir + 16 * i;
            records.insert(
                row,
                format!(
                    "slot L{s:x} E{e:x} {} // {t}:{i}",
                    hex(&bytes[row + 8..row + 16])
                ),
            );
            labels.extend([s, e]);
            ends.insert(e);
            scripts
                .entry(s)
                .and_modify(|end: &mut usize| *end = (*end).max(e))
                .or_insert(e);
        }
    }
    let mut source = format!("{HEADER}\nspecies {kind}\n");
    let mut cursor = 0;
    let mut script_end = 0;
    while cursor <= bytes.len() {
        if ends.contains(&cursor) {
            writeln!(source, "E{cursor:x}:").unwrap();
        }
        if directories.contains(&cursor) {
            source.push_str("align4\n");
        }
        if labels.contains(&cursor) {
            writeln!(source, "L{cursor:x}:").unwrap();
        }
        if cursor == bytes.len() {
            break;
        }
        if let Some(line) = records.get(&cursor) {
            writeln!(source, "{line}").unwrap();
            cursor += 16;
            continue;
        }
        if let Some(&end) = scripts.get(&cursor) {
            script_end = script_end.max(end);
        }
        let next = labels
            .range((cursor + 1)..)
            .next()
            .copied()
            .unwrap_or(bytes.len())
            .min(
                records
                    .range((cursor + 1)..)
                    .next()
                    .map_or(bytes.len(), |(&k, _)| k),
            );
        let len = if cursor < script_end {
            insn_len(bytes, cursor)
                .unwrap_or(1)
                .min(script_end - cursor)
        } else {
            32
        };
        let len = len.min(next - cursor);
        let op = &bytes[cursor..cursor + len];
        if let Some(&(_, name)) = MNEMONICS
            .iter()
            .find(|&&(code, _)| cursor < script_end && code == op[0] && operands(code) + 1 == len)
        {
            source.push_str(name);
            for byte in &op[1..] {
                write!(source, " {byte}").unwrap();
            }
            source.push('\n');
        } else if cursor < script_end && instruction_width(op) == Some(op.len()) {
            write!(source, "op_{:02x}", op[0]).unwrap();
            for byte in &op[1..] {
                write!(source, " {byte}").unwrap();
            }
            source.push('\n');
        } else {
            writeln!(source, "bytes {}", hex(op)).unwrap();
        }
        cursor += len;
    }
    Ok(source)
}

pub fn assemble(source: &str) -> Result<(u16, Vec<u8>), Error> {
    let mut lines = source
        .lines()
        .map(content)
        .enumerate()
        .filter(|(_, s)| !s.is_empty());
    let header = lines.next().map(|(_, s)| s);
    if !matches!(header, Some(HEADER)) {
        return Err(Error::new("expected emcasm 1"));
    }
    let kind = lines
        .next()
        .and_then(|(_, s)| s.strip_prefix("species "))
        .and_then(|s| s.trim().parse::<u16>().ok())
        .ok_or_else(|| Error::new("expected species ID"))?;
    let mut out = Vec::new();
    let mut labels = BTreeMap::new();
    let mut fixups = Vec::new();
    for (i, line) in lines {
        let error = || Error::new(format!("invalid native EMC statement on line {}", i + 1));
        if let Some(name) = line.strip_suffix(':') {
            if name.is_empty() || labels.insert(name, out.len()).is_some() {
                return Err(error());
            }
            continue;
        }
        let mut fields = line.split_ascii_whitespace();
        let num = |s: Option<&str>| s.and_then(|s| s.parse::<u8>().ok()).ok_or_else(error);
        match fields.next() {
            Some("align4") => out.resize(out.len().next_multiple_of(4), 0),
            Some("bytes") => decode_hex(fields.next().ok_or_else(error)?, &mut out)?,
            Some(tag @ ("slot" | "table")) => {
                let a = fields.next().ok_or_else(error)?;
                let b = fields.next().ok_or_else(error)?;
                let reserved = fields.next().filter(|s| s.len() == 16).ok_or_else(error)?;
                let pos = out.len();
                if tag == "table" {
                    let count = a.parse::<u32>().map_err(|_| error())?;
                    out.extend(count.to_le_bytes());
                    fixups.push((pos + 4, b, None));
                    out.extend([0; 4]);
                } else {
                    fixups.push((pos, b, Some(a)));
                    fixups.push((pos + 4, a, None));
                    out.extend([0; 8]);
                }
                decode_hex(reserved, &mut out)?;
            }
            Some(name) if name.starts_with("op_") => {
                let op = u8::from_str_radix(&name[3..], 16).map_err(|_| error())?;
                let start = out.len();
                out.push(op);
                for operand in fields.by_ref() {
                    out.push(num(Some(operand))?);
                }
                if instruction_width(&out[start..]) != Some(out.len() - start) {
                    return Err(error());
                }
            }
            Some(name) => {
                let &(op, _) = MNEMONICS
                    .iter()
                    .find(|&&(_, n)| n == name)
                    .ok_or_else(error)?;
                out.push(op);
                for _ in 0..operands(op) {
                    out.push(num(fields.next())?);
                }
            }
            _ => return Err(error()),
        }
        if fields.next().is_some() {
            return Err(error());
        }
    }
    for (pos, name, base) in fixups {
        let resolve = |n: &str| {
            labels
                .get(n)
                .copied()
                .ok_or_else(|| Error::new(format!("undefined label {n}")))
        };
        let offset = resolve(name)?;
        let start = base.map(resolve).transpose()?.unwrap_or(0);
        let value = offset
            .checked_sub(start)
            .and_then(|v| u32::try_from(v).ok())
            .ok_or_else(|| Error::new("invalid EMC range"))?;
        out[pos..pos + 4].copy_from_slice(&value.to_le_bytes());
    }
    ImageLayout::read(&out)?;
    Ok((kind, out))
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn relocates_growth_and_preserves_shared_script_storage() {
        let mut source =
            String::from("emcasm 1\nspecies 7\nbytes 454d43000408122015000000deadbeef\n");
        source.push_str("table 2 rows 0102030405060708\n");
        for _ in 1..21 {
            source.push_str("table 0 rows 0000000000000000\n");
        }
        // Exact same byte range is referenced by both rows. Growing the script
        // moves its directory while its end label stays before the alignment.
        source.push_str("start:\naction 1 4\nend\nstop:\nalign4\nrows:\n");
        for _ in 0..2 {
            source.push_str("slot start stop aabbccddeeff1234\n");
        }
        let (_, original) = assemble(&source).unwrap();
        let listing = disassemble(7, &original).unwrap();
        assert_eq!(assemble(&listing).unwrap(), (7, original.clone()));
        let (_, edited) =
            assemble(&listing.replace("action 1 4", "check_current_target\naction 2 6")).unwrap();
        let layout = ImageLayout::read(&edited).unwrap();
        assert_eq!(layout.slots[0][0], layout.slots[0][1]);
        assert_eq!(&edited[layout.slots[0][0].clone()], &[0x48, 0, 2, 6, 255]);
        assert_eq!(layout.directories[0] % 4, 0);
        assert!(assemble(&listing.replace("end\n", "bytes 00ffff\n")).is_err());
        assert!(assemble(&listing.replace("action 1 4", "action 1 256")).is_err());
    }
}
