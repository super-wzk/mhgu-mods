//! Native MHGU `rEnemyCmd` (`"EMC\0"`) bytecode codec and SDK extension opcodes (`0xA8`, `0xA9`).
//!
//! Native `EMC` opcodes occupy `0x00..=0xA6` plus `0xFF` (end). Opcodes `0xA7..=0xFE` are unused
//! by GU and reserved here for third-party extension predicates (`0xA8`) and effects (`0xA9`),
//! executed seamlessly alongside `sub_82F80`.

use super::MonsterKind;

/// Custom predicate `if/else` block opcode (`A8 00 <pred_id:u32> <arg:u32>` / `A8 02` / `A8 FF`).
pub const EXT_PRED_OP: u8 = 0xA8;

/// Custom effect statement opcode (`A9 <effect_id:u32> <arg:u32>`).
pub const EXT_EFFECT_OP: u8 = 0xA9;

/// Exact `byte_1732C8C[0x00..=0xA6]` opcode descriptor table from MHGU 1.4 `main.elf`.
pub const EMC_LEN_TABLE: [u8; 0xA7] = [
    0x02, 0x04, 0x80, 0x02, 0x01, 0x80, 0x02, 0x80, // 0x00..0x07
    0x80, 0x80, 0x80, 0x81, 0x80, 0x00, 0x80, 0x03, // 0x08..0x0F
    0x00, 0x81, 0x80, 0x81, 0x01, 0x80, 0x81, 0x80, // 0x10..0x17
    0x81, 0x00, 0x01, 0x06, 0x80, 0x82, 0x01, 0x80, // 0x18..0x1F
    0x01, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80, // 0x20..0x27
    0x80, 0x80, 0x80, 0x01, 0x03, 0x01, 0x81, 0x01, // 0x28..0x2F
    0x00, 0x82, 0x80, 0x81, 0x82, 0x80, 0x02, 0x00, // 0x30..0x37
    0x80, 0x00, 0x80, 0x80, 0x01, 0x80, 0x80, 0x80, // 0x38..0x3F
    0x80, 0x81, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80, // 0x40..0x47
    0x00, 0x80, 0x80, 0x83, 0x82, 0x01, 0x80, 0x00, // 0x48..0x4F
    0x80, 0x80, 0x80, 0x80, 0x80, 0x01, 0x80, 0x81, // 0x50..0x57
    0x81, 0x80, 0x02, 0x81, 0x80, 0x00, 0x80, 0x80, // 0x58..0x5F
    0x01, 0x80, 0x81, 0x80, 0x01, 0x80, 0x80, 0x80, // 0x60..0x67
    0x80, 0x80, 0x80, 0x00, 0x83, 0x81, 0x80, 0x81, // 0x68..0x6F
    0x81, 0x82, 0x81, 0x81, 0x81, 0x81, 0x81, 0x82, // 0x70..0x77
    0x82, 0x90, 0x81, 0x80, 0x80, 0x81, 0x81, 0x03, // 0x78..0x7F
    0x80, 0x03, 0x81, 0x80, 0x82, 0x80, 0x80, 0x80, // 0x80..0x87
    0x00, 0x81, 0x80, 0x80, 0x80, 0x00, 0x80, 0x81, // 0x88..0x8F
    0x80, 0x80, 0x80, 0x81, 0x02, 0x02, 0x02, 0x01, // 0x90..0x97
    0x80, 0x02, 0x02, 0x80, 0x80, 0x80, 0x02, 0x02, // 0x98..0x9F
    0x02, 0x01, 0x80, 0x02, 0x00, 0x01, 0x00,       // 0xA0..0xA6
];

/// Returns `true` if `op` is a structured block opcode (`0x00`/`0x01`/`0x02`/`0xFF` sub-ops).
#[inline]
pub const fn is_block_op(op: u8) -> bool {
    op == EXT_PRED_OP || ((op as usize) < EMC_LEN_TABLE.len() && (EMC_LEN_TABLE[op as usize] & 0x80) != 0)
}

/// Compute total byte length of the `EMC` (or extension) instruction at `buf[i]`.
pub fn insn_len(buf: &[u8], i: usize) -> Option<usize> {
    let op = *buf.get(i)?;
    if op == 0xFF {
        return Some(1);
    }
    if op == EXT_PRED_OP {
        let sub = *buf.get(i + 1)?;
        return Some(if sub == 0x00 { 10 } else { 2 });
    }
    if op == EXT_EFFECT_OP {
        return Some(9);
    }
    let desc = *EMC_LEN_TABLE.get(usize::from(op))?;
    if (desc & 0x80) == 0 {
        return Some(1 + usize::from(desc));
    }
    let sub = *buf.get(i + 1).unwrap_or(&0xFF);
    let op_bytes = match sub {
        0 => usize::from((desc.wrapping_add(1)) & 0x0F),
        1 => match desc & 0xF0 {
            0x90 => 3,
            0xA0 => 4,
            0xB0 => 5,
            _ => 2,
        },
        _ => 1,
    };
    Some(1 + op_bytes)
}

/// Skip forward from inside an `EXT_PRED_OP` (`0xA8`) branch until its matching
/// `0xA8 0x02` (if `stop_at_else` is true) or `0xA8 0xFF`.
///
/// Returns the byte offset immediately *after* that matching `0xA8 0x02` / `0xA8 0xFF`.
///
/// # Safety
/// `pc` must point into a valid null/0xFF-terminated `EMC` script buffer.
pub unsafe fn skip_ext_pred_branch(mut pc: *const u8, stop_at_else: bool) -> Option<*const u8> {
    let mut depth = 0usize;
    for _ in 0..8192 {
        let op = unsafe { *pc };
        if op == 0xFF {
            return None;
        }
        if op == EXT_PRED_OP {
            let sub = unsafe { *pc.add(1) };
            match sub {
                0x00 => {
                    depth += 1;
                    pc = unsafe { pc.add(10) };
                }
                0x02 => {
                    pc = unsafe { pc.add(2) };
                    if depth == 0 && stop_at_else {
                        return Some(pc);
                    }
                }
                0xFF => {
                    pc = unsafe { pc.add(2) };
                    if depth == 0 {
                        return Some(pc);
                    }
                    depth -= 1;
                }
                _ => pc = unsafe { pc.add(2) },
            }
            continue;
        }
        if op == EXT_EFFECT_OP {
            pc = unsafe { pc.add(9) };
            continue;
        }
        let desc = *EMC_LEN_TABLE.get(usize::from(op))?;
        if (desc & 0x80) == 0 {
            pc = unsafe { pc.add(1 + usize::from(desc)) };
        } else {
            let sub = unsafe { *pc.add(1) };
            let op_bytes = match sub {
                0 => usize::from((desc.wrapping_add(1)) & 0x0F),
                1 => match desc & 0xF0 {
                    0x90 => 3,
                    0xA0 => 4,
                    0xB0 => 5,
                    _ => 2,
                },
                _ => 1,
            };
            pc = unsafe { pc.add(1 + op_bytes) };
        }
    }
    None
}

/// One script slot override inside an [`EmcOverlay`].
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct EmcScriptEntry {
    pub table: u8,
    pub index: u8,
    pub len: u16,
    pub bytes: *const u8,
}

/// Resident `rEnemyCmd` table overlay for one monster species.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct EmcOverlay {
    pub kind: MonsterKind,
    pub entries: *const EmcScriptEntry,
    pub entry_count: usize,
}

unsafe impl Sync for EmcScriptEntry {}
unsafe impl Sync for EmcOverlay {}

impl EmcOverlay {
    pub const fn new(kind: MonsterKind, entries: &'static [EmcScriptEntry]) -> Self {
        Self {
            kind,
            entries: entries.as_ptr(),
            entry_count: entries.len(),
        }
    }

    /// # Safety
    /// Valid for overlays backed by `'static` slices or verified runtime storage.
    pub unsafe fn entries(&self) -> &[EmcScriptEntry] {
        if self.entries.is_null() || self.entry_count == 0 {
            &[]
        } else {
            unsafe { core::slice::from_raw_parts(self.entries, self.entry_count) }
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn skips_nested_ext_pred_branches_accurately() {
        // A8 00 pred(4) arg(4) [A8 00 pred(4) arg(4) 00 02 06 A8 FF] A8 02 00 04 05 A8 FF FF
        let mut buf = alloc::vec![
            EXT_PRED_OP, 0x00, 1, 0, 0, 0, 2, 0, 0, 0, // outer if (0..10)
            EXT_PRED_OP, 0x00, 3, 0, 0, 0, 4, 0, 0, 0, // inner if (10..20)
            0x00, 0x02, 0x06,                         // action 2:6 (20..23)
            EXT_PRED_OP, 0xFF,                        // inner end (23..25)
            EXT_PRED_OP, 0x02,                        // outer else (25..27)
            0x00, 0x04, 0x05,                         // action 4:5 (27..30)
            EXT_PRED_OP, 0xFF,                        // outer end (30..32)
            0xFF,                                     // script end (32)
        ];
        let base = buf.as_ptr();
        let after_else = unsafe { skip_ext_pred_branch(base.add(10), true) }.unwrap();
        assert_eq!(unsafe { after_else.offset_from(base) }, 27);
        let after_end = unsafe { skip_ext_pred_branch(after_else, false) }.unwrap();
        assert_eq!(unsafe { after_end.offset_from(base) }, 32);
        buf.clear();
    }
}
