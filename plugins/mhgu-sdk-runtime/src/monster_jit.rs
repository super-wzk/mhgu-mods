//! Tier 1 ARM32 JIT emitter and W^X code buffer for pure `BehaviorProgram` entries.
//!
//! Emits ARMv7-A + VFPv3 code operating on [`JitFrame`]. Entries that cannot be
//! JIT-compiled (or environments where executable memory is unavailable) fall back
//! transparently to the Tier 0 VM in `mhgu_sdk::monster::program`.

use alloc::vec::Vec;
use mhgu_sdk::monster::{
    ActionId, TransitionMode,
    program::{FieldId, Opcode, ProgramEntry, VmOutcome},
};

/// Fixed ABI frame passed in `r0` to JIT-compiled entry functions.
#[allow(dead_code)]
#[repr(C)]
pub struct JitFrame {
    pub health_ratio: f32,    // +0x00
    pub target_distance: f32, // +0x04
    pub area: u32,            // +0x08
    pub prev_action: u32,     // +0x0c
    pub curr_action: u32,     // +0x10
    pub rng_roll: u32,        // +0x14
    pub enraged: u32,         // +0x18
    pub fatigued: u32,        // +0x1c
    pub ferocious: u32,       // +0x20
    pub sub_kind: u32,        // +0x24
    pub part_broken_mask: u32,// +0x28
    pub quest_rank: u32,      // +0x2c
    pub regs: [u32; 16],      // +0x30..+0x70
    pub out_decision: u8,     // +0x70: 0=Native, 1=Replace, 2=Block
    pub out_group: u8,        // +0x71
    pub out_slot: u8,         // +0x72
    pub out_mode: u8,         // +0x73
}

impl JitFrame {
    pub fn outcome(&self) -> VmOutcome {
        match self.out_decision {
            1 => VmOutcome::Replace {
                action: ActionId::new(self.out_group, self.out_slot),
                mode: TransitionMode::from_raw(self.out_mode).unwrap_or(TransitionMode::Normal),
            },
            2 => VmOutcome::Block,
            _ => VmOutcome::Native,
        }
    }
}

#[allow(dead_code)]
pub type JitFn = unsafe extern "C" fn(*mut JitFrame);

#[derive(Clone, Copy)]
enum ArmCond {
    Eq = 0x0,
    Lt = 0xb,
    Le = 0xd,
    Gt = 0xc,
    Ge = 0xa,
    Al = 0xe,
}

/// Minimal ARMv7-A / VFPv3 emitter targeting [`JitFrame`].
pub struct Arm32Emitter {
    words: Vec<u32>,
    fixups: Vec<(usize, usize, ArmCond)>,
}

impl Arm32Emitter {
    pub fn compile_entry(
        entry: ProgramEntry,
        code: &[u32],
        consts: &[u32],
    ) -> Option<Vec<u32>> {
        let start = entry.start_pc as usize;
        let end = start + usize::from(entry.len);
        let mut emitter = Self {
            words: Vec::with_capacity(entry.len as usize * 4),
            fixups: Vec::new(),
        };

        // Prologue: push {r4, lr}; mov r4, r0
        emitter.emit(0xe92d_4010);
        emitter.emit(0xe1a0_4000);

        let mut pc_to_word = Vec::with_capacity(entry.len as usize + 1);
        for pc in start..end {
            pc_to_word.push(emitter.words.len());
            let [op_raw, dst, a, b] = code[pc].to_le_bytes();
            let op = Opcode::from_u8(op_raw)?;
            let imm = u16::from_le_bytes([a, b]);
            match op {
                Opcode::LoadConst => {
                    emitter.emit_mov32(1, consts[usize::from(imm)]);
                    emitter.emit_str_reg(1, dst);
                }
                Opcode::LoadField => {
                    let field_off = match FieldId::from_u8(a)? {
                        FieldId::HealthRatio => 0x00,
                        FieldId::TargetDistance => 0x04,
                        FieldId::Area => 0x08,
                        FieldId::PreviousAction => 0x0c,
                        FieldId::CurrentAction => 0x10,
                        FieldId::RngRoll => 0x14,
                        FieldId::Enraged => 0x18,
                        FieldId::Fatigued => 0x1c,
                        FieldId::Ferocious => 0x20,
                        FieldId::SubKind => 0x24,
                        FieldId::PartBrokenMask => 0x28,
                        FieldId::QuestRank => 0x2c,
                        _ => return None,
                    };
                    emitter.emit_ldr_r4(1, field_off);
                    emitter.emit_str_reg(1, dst);
                }
                Opcode::Not => {
                    emitter.emit_ldr_reg(1, a);
                    emitter.emit(0xe351_0000); // cmp r1, #0
                    emitter.emit(0x03a0_1001); // moveq r1, #1
                    emitter.emit(0x13a0_1000); // movne r1, #0
                    emitter.emit_str_reg(1, dst);
                }
                Opcode::And => {
                    emitter.emit_ldr_reg(1, a);
                    emitter.emit_ldr_reg(2, b);
                    emitter.emit(0xe351_0000); // cmp r1, #0
                    emitter.emit(0x1352_0000); // cmpne r2, #0
                    emitter.emit(0x13a0_1001); // movne r1, #1
                    emitter.emit(0x03a0_1000); // moveq r1, #0
                    emitter.emit_str_reg(1, dst);
                }
                Opcode::Or => {
                    emitter.emit_ldr_reg(1, a);
                    emitter.emit_ldr_reg(2, b);
                    emitter.emit(0xe191_0002); // orrs r0, r1, r2
                    emitter.emit(0x13a0_1001); // movne r1, #1
                    emitter.emit(0x03a0_1000); // moveq r1, #0
                    emitter.emit_str_reg(1, dst);
                }
                Opcode::CmpEqU32 => {
                    emitter.emit_ldr_reg(1, a);
                    emitter.emit_ldr_reg(2, b);
                    emitter.emit(0xe151_0002); // cmp r1, r2
                    emitter.emit(0x03a0_1001); // moveq r1, #1
                    emitter.emit(0x13a0_1000); // movne r1, #0
                    emitter.emit_str_reg(1, dst);
                }
                Opcode::CmpLtU32 => {
                    emitter.emit_ldr_reg(1, a);
                    emitter.emit_ldr_reg(2, b);
                    emitter.emit(0xe151_0002); // cmp r1, r2
                    emitter.emit(0x33a0_1001); // movlo r1, #1
                    emitter.emit(0x23a0_1000); // movhs r1, #0
                    emitter.emit_str_reg(1, dst);
                }
                Opcode::BitTest => {
                    emitter.emit_ldr_reg(1, a);
                    emitter.emit_ldr_reg(2, b);
                    emitter.emit(0xe202_201f); // and r2, r2, #31
                    emitter.emit(0xe1a0_1231); // lsr r1, r1, r2
                    emitter.emit(0xe201_1001); // and r1, r1, #1
                    emitter.emit_str_reg(1, dst);
                }
                Opcode::CmpLtF32 | Opcode::CmpLeF32 | Opcode::CmpGtF32 | Opcode::CmpGeF32 => {
                    emitter.emit_ldr_reg(1, a);
                    emitter.emit_ldr_reg(2, b);
                    emitter.emit(0xee00_1a10); // vmov s0, r1
                    emitter.emit(0xee00_2a90); // vmov s1, r2
                    emitter.emit(0xeeb4_0a60); // vcmp.f32 s0, s1
                    emitter.emit(0xeef1_fa10); // vmrs APSR_nzcv, fpscr
                    let cond = match op {
                        Opcode::CmpLtF32 => ArmCond::Lt,
                        Opcode::CmpLeF32 => ArmCond::Le,
                        Opcode::CmpGtF32 => ArmCond::Gt,
                        Opcode::CmpGeF32 => ArmCond::Ge,
                        _ => unreachable!(),
                    };
                    let c = (cond as u32) << 28;
                    emitter.emit(0x03a0_1000); // mov r1, #0 (patched below)
                    *emitter.words.last_mut().unwrap() = c | 0x03a0_1001; // mov<cond> r1, #1
                    emitter.emit((c ^ 0x1000_0000) | 0x03a0_1000); // inverse mov r1, #0
                    emitter.emit_str_reg(1, dst);
                }
                Opcode::Jump => {
                    let offset = i16::from_le_bytes([a, b]) as isize;
                    let target_pc = (pc as isize + 1 + offset) as usize;
                    if target_pc < start || target_pc > end {
                        return None;
                    }
                    let idx = emitter.words.len();
                    emitter.emit(0xea00_0000);
                    emitter.fixups.push((idx, target_pc - start, ArmCond::Al));
                }
                Opcode::JumpIfFalse => {
                    let offset = i16::from_le_bytes([a, b]) as isize;
                    let target_pc = (pc as isize + 1 + offset) as usize;
                    if target_pc < start || target_pc > end {
                        return None;
                    }
                    emitter.emit_ldr_reg(1, dst);
                    emitter.emit(0xe351_0000); // cmp r1, #0
                    let idx = emitter.words.len();
                    emitter.emit(0x0a00_0000);
                    emitter.fixups.push((idx, target_pc - start, ArmCond::Eq));
                }
                Opcode::RetNative => {
                    emitter.emit_mov32(1, 0);
                    emitter.emit_str_r4(1, 0x70);
                    emitter.emit(0xe8bd_8010); // pop {r4, pc}
                }
                Opcode::RetReplace => {
                    let packed = u32::from_le_bytes([1, dst, a, b]);
                    emitter.emit_mov32(1, packed);
                    emitter.emit_str_r4(1, 0x70);
                    emitter.emit(0xe8bd_8010); // pop {r4, pc}
                }
                Opcode::RetBlock => {
                    emitter.emit_mov32(1, 2);
                    emitter.emit_str_r4(1, 0x70);
                    emitter.emit(0xe8bd_8010); // pop {r4, pc}
                }
                // Custom predicates/effects call host Rust pointers -> handled by Tier 0 VM.
                Opcode::CallPred | Opcode::RetEffect => return None,
            }
        }
        pc_to_word.push(emitter.words.len());
        emitter.emit_mov32(1, 0);
        emitter.emit_str_r4(1, 0x70);
        emitter.emit(0xe8bd_8010); // pop {r4, pc}

        for (word_idx, rel_pc, cond) in emitter.fixups {
            let target_word = *pc_to_word.get(rel_pc)?;
            let delta = (target_word as isize - (word_idx as isize + 2)) as i32;
            let imm24 = (delta as u32) & 0x00ff_ffff;
            emitter.words[word_idx] = ((cond as u32) << 28) | 0x0a00_0000 | imm24;
        }
        Some(emitter.words)
    }

    fn emit(&mut self, word: u32) {
        self.words.push(word);
    }

    fn emit_ldr_r4(&mut self, rd: u32, offset: u32) {
        self.emit(0xe594_0000 | (rd << 12) | (offset & 0xfff));
    }

    fn emit_str_r4(&mut self, rd: u32, offset: u32) {
        self.emit(0xe584_0000 | (rd << 12) | (offset & 0xfff));
    }

    fn emit_ldr_reg(&mut self, rd: u32, vreg: u8) {
        self.emit_ldr_r4(rd, 0x30 + u32::from(vreg) * 4);
    }

    fn emit_str_reg(&mut self, rd: u32, vreg: u8) {
        self.emit_str_r4(rd, 0x30 + u32::from(vreg) * 4);
    }

    fn emit_mov32(&mut self, rd: u32, val: u32) {
        let lo = val & 0xffff;
        let hi = val >> 16;
        let movw = 0xe300_0000 | ((lo & 0xf000) << 4) | (rd << 12) | (lo & 0xfff);
        self.emit(movw);
        if hi != 0 {
            let movt = 0xe340_0000 | ((hi & 0xf000) << 4) | (rd << 12) | (hi & 0xfff);
            self.emit(movt);
        }
    }
}
