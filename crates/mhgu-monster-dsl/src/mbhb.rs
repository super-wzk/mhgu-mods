//! Binary `.mbhb` container encoder/decoder for compiled `BehaviorProgram`s.

use crate::{compile::CompiledProgram, lexer::Error};
use alloc::{format, vec::Vec};
use mhgu_sdk::monster::{
    ActionId, MonsterKind,
    program::{ProgramEntry, TriggerKind, validate_program},
};

const MAGIC: &[u8; 4] = b"MBHB";
const VERSION: u32 = 1;
const HEADER_LEN: usize = 24;
const ENTRY_LEN: usize = 10;

/// Encode a compiled behavior program into a compact `.mbhb` binary blob.
pub fn encode_mbhb(program: &CompiledProgram) -> Vec<u8> {
    let total_len = HEADER_LEN
        + program.entries.len() * ENTRY_LEN
        + program.code.len() * 4
        + program.consts.len() * 4;
    let mut out = Vec::with_capacity(total_len);
    out.extend_from_slice(MAGIC);
    out.extend_from_slice(&VERSION.to_le_bytes());
    out.extend_from_slice(&program.kind.get().to_le_bytes());
    out.extend_from_slice(&0u16.to_le_bytes());
    out.extend_from_slice(&(program.entries.len() as u32).to_le_bytes());
    out.extend_from_slice(&(program.code.len() as u32).to_le_bytes());
    out.extend_from_slice(&(program.consts.len() as u32).to_le_bytes());

    for entry in &program.entries {
        out.push(entry.kind as u8);
        out.push(entry.trigger.group);
        out.push(entry.trigger.slot);
        out.push(entry.priority);
        out.extend_from_slice(&entry.start_pc.to_le_bytes());
        out.extend_from_slice(&entry.len.to_le_bytes());
    }
    for &word in &program.code {
        out.extend_from_slice(&word.to_le_bytes());
    }
    for &word in &program.consts {
        out.extend_from_slice(&word.to_le_bytes());
    }
    out
}

/// Decode and validate a `.mbhb` binary blob into a [`CompiledProgram`].
pub fn decode_mbhb(bytes: &[u8]) -> Result<CompiledProgram, Error> {
    if bytes.len() < HEADER_LEN {
        return Err(Error::new("mbhb file too short for header"));
    }
    if &bytes[0..4] != MAGIC {
        return Err(Error::new("invalid mbhb magic"));
    }
    let version = u32::from_le_bytes(bytes[4..8].try_into().unwrap());
    if version != VERSION {
        return Err(Error::new(format!("unsupported mbhb version {version}")));
    }
    let kind = MonsterKind::new(u16::from_le_bytes(bytes[8..10].try_into().unwrap()));
    let entry_count = u32::from_le_bytes(bytes[12..16].try_into().unwrap()) as usize;
    let code_len = u32::from_le_bytes(bytes[16..20].try_into().unwrap()) as usize;
    let const_len = u32::from_le_bytes(bytes[20..24].try_into().unwrap()) as usize;

    let expected_len = HEADER_LEN
        .checked_add(entry_count.checked_mul(ENTRY_LEN).ok_or_else(|| Error::new("mbhb entry overflow"))?)
        .and_then(|n| n.checked_add(code_len.checked_mul(4)?))
        .and_then(|n| n.checked_add(const_len.checked_mul(4)?))
        .ok_or_else(|| Error::new("mbhb size overflow"))?;
    if bytes.len() != expected_len {
        return Err(Error::new(format!(
            "mbhb length mismatch: expected {expected_len}, got {}",
            bytes.len()
        )));
    }

    let mut off = HEADER_LEN;
    let mut entries = Vec::with_capacity(entry_count);
    for _ in 0..entry_count {
        let kind_raw = match bytes[off] {
            0 => TriggerKind::ActionRequest,
            1 => TriggerKind::AfterAction,
            2 => TriggerKind::Think,
            other => return Err(Error::new(format!("invalid mbhb trigger kind {other}"))),
        };
        let trigger = ActionId::new(bytes[off + 1], bytes[off + 2]);
        let priority = bytes[off + 3];
        let start_pc = u32::from_le_bytes(bytes[off + 4..off + 8].try_into().unwrap());
        let len = u16::from_le_bytes(bytes[off + 8..off + 10].try_into().unwrap());
        entries.push(ProgramEntry {
            kind: kind_raw,
            trigger,
            priority,
            start_pc,
            len,
        });
        off += ENTRY_LEN;
    }

    let mut code = Vec::with_capacity(code_len);
    for _ in 0..code_len {
        code.push(u32::from_le_bytes(bytes[off..off + 4].try_into().unwrap()));
        off += 4;
    }

    let mut consts = Vec::with_capacity(const_len);
    for _ in 0..const_len {
        consts.push(u32::from_le_bytes(bytes[off..off + 4].try_into().unwrap()));
        off += 4;
    }

    validate_program(&entries, &code, &consts)
        .map_err(|err| Error::new(format!("invalid mbhb program: {err}")))?;

    Ok(CompiledProgram {
        kind,
        entries,
        code,
        consts,
    })
}
