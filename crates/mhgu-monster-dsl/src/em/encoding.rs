//! Original encodings omitted from the readable body of a script slot.
use super::NOPS;
use crate::{Error, emc::instruction_width};
use alloc::vec::Vec;
use mhgu_sdk::monster::emc::is_block_op;

pub(super) fn only_nops(mut bytes: &[u8]) -> bool {
    while let Some(op) = bytes.first() {
        if !NOPS.contains(op) {
            return false;
        }
        let Some(width) = instruction_width(bytes) else {
            return false;
        };
        bytes = &bytes[width..];
    }
    true
}

// FNV-1a over the assembled slot, excluding omitted instructions. An edit to
// the script invalidates the insertion offsets, while text-only edits do not.
pub(super) fn fingerprint(bytes: &[u8]) -> u32 {
    bytes.iter().fold(0x811c9dc5, |hash, &byte| {
        (hash ^ u32::from(byte)).wrapping_mul(0x01000193)
    })
}

pub(super) struct ElseEncoding {
    pub fingerprint: u32,
    pub runs: Vec<(usize, Vec<u8>)>,
}

impl ElseEncoding {
    pub fn restore(self, script: &mut Vec<u8>) -> Result<(), Error> {
        if fingerprint(script) != self.fingerprint {
            return Ok(());
        }
        let mut runs = self.runs.into_iter().peekable();
        let mut restored = Vec::with_capacity(script.len());
        let mut pc = 0;
        while pc < script.len() {
            let width = instruction_width(&script[pc..])
                .ok_or_else(|| Error::new("invalid instruction in script slot"))?;
            let insn = &script[pc..pc + width];
            restored.extend_from_slice(insn);
            pc += width;
            if let Some((_, bytes)) = runs.next_if(|(at, _)| *at == pc) {
                let [op, 2] = insn else {
                    return Err(Error::new("expected else marker"));
                };
                if !is_block_op(*op)
                    || !matches!(script.get(pc..pc + 2), Some([next, 1 | 2 | 255]) if next == op)
                {
                    return Err(Error::new("expected empty else arm"));
                }
                restored.extend(bytes);
            }
        }
        if runs.next().is_some() {
            return Err(Error::new("invalid else encoding offset"));
        }
        *script = restored;
        Ok(())
    }
}
