//! Compact register-based bytecode IR and Tier 0 VM for monster behavior rules.
//!
//! Designed for `no_std` execution on Switch ARM32 and host-side testing/compilation.
//! Each instruction is a fixed 32-bit word `[opcode, dst, a, b]` (little-endian).

use super::{
    ActionDecision, ActionId, TransitionMode,
    policy::{EffectId, PredicateId, RuleEvalState},
};
use core::fmt;

pub const MAX_INSTRUCTIONS: usize = 262_144;
pub const MAX_CONSTS: usize = 4096;
pub const REG_COUNT: usize = 16;

/// Trigger kind for a compiled bytecode entry point.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum TriggerKind {
    /// Intercepts `0x76154` when `requested == trigger`.
    ActionRequest = 0,
    /// Intercepts `0x76154` when `previous_action == trigger`.
    AfterAction = 1,
    /// Evaluates during `on_think` (`AD59C`).
    Think = 2,
}

/// One entry point inside a [`BehaviorProgram`].
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(C)]
pub struct ProgramEntry {
    pub kind: TriggerKind,
    pub trigger: ActionId,
    pub priority: u8,
    pub start_pc: u32,
    pub len: u16,
}

impl ProgramEntry {
    /// Returns whether a `Think` entry matches the monster's active `EMC` table & state.
    #[inline]
    pub const fn matches_think(self, emc_table: u8, emc_state: u8) -> bool {
        (self.trigger.group == ActionId::ANY.group && self.trigger.slot == ActionId::ANY.slot)
            || (self.trigger.group == emc_table && self.trigger.slot == emc_state)
    }

    /// Returns whether a `Think` entry matches the monster's active `EMC` Table 0 state.
    #[inline]
    pub const fn matches_think_state(self, emc_state: u8) -> bool {
        self.matches_think(0, emc_state)
    }
}

/// Opcode tags for the 32-bit fixed-width instruction word.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Opcode {
    /// `r[dst] = consts[a | (b << 8)]` (raw 32-bit bits)
    LoadConst = 0x01,
    /// `r[dst] = field(a)` (see [`FieldId`])
    LoadField = 0x02,
    /// `r[dst] = !(r[a] != 0)`
    Not = 0x03,
    /// `r[dst] = (r[a] != 0) && (r[b] != 0)`
    And = 0x04,
    /// `r[dst] = (r[a] != 0) || (r[b] != 0)`
    Or = 0x05,
    /// `r[dst] = (r[a] == r[b])`
    CmpEqU32 = 0x06,
    /// `r[dst] = (f32(r[a]) < f32(r[b]))`
    CmpLtF32 = 0x07,
    /// `r[dst] = (f32(r[a]) <= f32(r[b]))`
    CmpLeF32 = 0x08,
    /// `r[dst] = (f32(r[a]) > f32(r[b]))`
    CmpGtF32 = 0x09,
    /// `r[dst] = (f32(r[a]) >= f32(r[b]))`
    CmpGeF32 = 0x0a,
    /// `r[dst] = (r[a] < r[b])` (unsigned 32-bit)
    CmpLtU32 = 0x0e,
    /// `r[dst] = ((r[a] >> (r[b] & 31)) & 1)`
    BitTest = 0x0f,
    /// `r[dst] = custom_predicate(consts[a | (b << 8)], r[dst])`
    CallPred = 0x0b,
    /// `pc += i16::from_le_bytes([a, b])`
    Jump = 0x0c,
    /// `if r[dst] == 0 { pc += i16::from_le_bytes([a, b]) }`
    JumpIfFalse = 0x0d,
    /// Return `Native`
    RetNative = 0x10,
    /// Return `Replace { group: dst, slot: a, mode: b }`
    RetReplace = 0x11,
    /// Return `Block`
    RetBlock = 0x12,
    /// Return `Custom { id: EffectId(consts[a | (b << 8)]), arg: r[dst] }`
    RetEffect = 0x13,
}

impl Opcode {
    pub const fn from_u8(raw: u8) -> Option<Self> {
        match raw {
            0x01 => Some(Self::LoadConst),
            0x02 => Some(Self::LoadField),
            0x03 => Some(Self::Not),
            0x04 => Some(Self::And),
            0x05 => Some(Self::Or),
            0x06 => Some(Self::CmpEqU32),
            0x07 => Some(Self::CmpLtF32),
            0x08 => Some(Self::CmpLeF32),
            0x09 => Some(Self::CmpGtF32),
            0x0a => Some(Self::CmpGeF32),
            0x0e => Some(Self::CmpLtU32),
            0x0f => Some(Self::BitTest),
            0x0b => Some(Self::CallPred),
            0x0c => Some(Self::Jump),
            0x0d => Some(Self::JumpIfFalse),
            0x10 => Some(Self::RetNative),
            0x11 => Some(Self::RetReplace),
            0x12 => Some(Self::RetBlock),
            0x13 => Some(Self::RetEffect),
            _ => None,
        }
    }
}

/// Readable runtime fields exposed to the VM and JIT.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum FieldId {
    HealthRatio = 0,
    TargetDistance = 1,
    Area = 2,
    PreviousAction = 3,
    CurrentAction = 4,
    RngRoll = 5,
    Enraged = 6,
    Fatigued = 7,
    Ferocious = 8,
    SubKind = 9,
    PartBrokenMask = 10,
    QuestRank = 11,
    TargetValidMask = 12,
    TargetKind = 13,
    CombatMode = 14,
    TargetAngle = 15,
    TargetDy = 16,
    SelfGroundHeight = 17,
    ActorFlags = 18,
    StatusFlags = 19,
    EmcMode = 20,
    EmcState = 21,
    QuestMap = 22,
}

impl FieldId {
    pub const fn from_u8(raw: u8) -> Option<Self> {
        match raw {
            0 => Some(Self::HealthRatio),
            1 => Some(Self::TargetDistance),
            2 => Some(Self::Area),
            3 => Some(Self::PreviousAction),
            4 => Some(Self::CurrentAction),
            5 => Some(Self::RngRoll),
            6 => Some(Self::Enraged),
            7 => Some(Self::Fatigued),
            8 => Some(Self::Ferocious),
            9 => Some(Self::SubKind),
            10 => Some(Self::PartBrokenMask),
            11 => Some(Self::QuestRank),
            12 => Some(Self::TargetValidMask),
            13 => Some(Self::TargetKind),
            14 => Some(Self::CombatMode),
            15 => Some(Self::TargetAngle),
            16 => Some(Self::TargetDy),
            17 => Some(Self::SelfGroundHeight),
            18 => Some(Self::ActorFlags),
            19 => Some(Self::StatusFlags),
            20 => Some(Self::EmcMode),
            21 => Some(Self::EmcState),
            22 => Some(Self::QuestMap),
            _ => None,
        }
    }
}

/// Encode one 32-bit instruction word `[opcode, dst, a, b]`.
#[inline]
pub const fn encode(op: Opcode, dst: u8, a: u8, b: u8) -> u32 {
    u32::from_le_bytes([op as u8, dst, a, b])
}

/// Encode one instruction with a 16-bit signed/unsigned immediate split into `[a, b]`.
#[inline]
pub const fn encode_imm16(op: Opcode, dst: u8, imm: u16) -> u32 {
    let [a, b] = imm.to_le_bytes();
    encode(op, dst, a, b)
}

/// Static slice view of a compiled behavior program (FFI-safe, `no_std`).
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct BehaviorProgram {
    pub kind: super::MonsterKind,
    pub entries: *const ProgramEntry,
    pub entry_count: usize,
    pub code: *const u32,
    pub code_len: usize,
    pub consts: *const u32,
    pub const_count: usize,
}

unsafe impl Sync for BehaviorProgram {}

impl BehaviorProgram {
    pub const fn new(
        kind: super::MonsterKind,
        entries: &'static [ProgramEntry],
        code: &'static [u32],
        consts: &'static [u32],
    ) -> Self {
        Self {
            kind,
            entries: entries.as_ptr(),
            entry_count: entries.len(),
            code: code.as_ptr(),
            code_len: code.len(),
            consts: consts.as_ptr(),
            const_count: consts.len(),
        }
    }

    /// # Safety
    /// Valid for programs backed by `'static` slices or verified runtime storage.
    pub unsafe fn slices(&self) -> (&[ProgramEntry], &[u32], &[u32]) {
        let entries = if self.entries.is_null() || self.entry_count == 0 {
            &[]
        } else {
            unsafe { core::slice::from_raw_parts(self.entries, self.entry_count) }
        };
        let code = if self.code.is_null() || self.code_len == 0 {
            &[]
        } else {
            unsafe { core::slice::from_raw_parts(self.code, self.code_len) }
        };
        let consts = if self.consts.is_null() || self.const_count == 0 {
            &[]
        } else {
            unsafe { core::slice::from_raw_parts(self.consts, self.const_count) }
        };
        (entries, code, consts)
    }
}

/// Execution outcome of a bytecode entry point.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum VmOutcome {
    Native,
    Replace {
        action: ActionId,
        mode: TransitionMode,
    },
    Block,
    Effect {
        id: EffectId,
        arg: u32,
    },
}

impl VmOutcome {
    pub fn into_decision(self, mut apply_effect: impl FnMut(EffectId, u32) -> ActionDecision) -> ActionDecision {
        match self {
            Self::Native => ActionDecision::Native,
            Self::Replace { action, mode } => ActionDecision::Replace { action, mode },
            Self::Block => ActionDecision::Block,
            Self::Effect { id, arg } => apply_effect(id, arg),
        }
    }
}

/// Validation failure for a [`BehaviorProgram`].
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum ProgramError {
    TooManyInstructions,
    TooManyConsts,
    EntryOutOfBounds { index: usize },
    InvalidOpcode { pc: usize, raw: u8 },
    InvalidRegister { pc: usize, reg: u8 },
    InvalidField { pc: usize, field: u8 },
    ConstOutOfBounds { pc: usize, idx: u16 },
    JumpOutOfBounds { pc: usize, target: isize },
    InvalidTransitionMode { pc: usize, mode: u8 },
}

impl fmt::Display for ProgramError {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        write!(f, "{self:?}")
    }
}

/// Validate all entries, opcodes, registers, constant indices, and jump targets.
pub fn validate_program(
    entries: &[ProgramEntry],
    code: &[u32],
    consts: &[u32],
) -> Result<(), ProgramError> {
    if code.len() > MAX_INSTRUCTIONS {
        return Err(ProgramError::TooManyInstructions);
    }
    if consts.len() > MAX_CONSTS {
        return Err(ProgramError::TooManyConsts);
    }
    for (index, entry) in entries.iter().enumerate() {
        let start = entry.start_pc as usize;
        let len = usize::from(entry.len);
        if start.checked_add(len).is_none_or(|end| end > code.len()) {
            return Err(ProgramError::EntryOutOfBounds { index });
        }
    }
    for (pc, &word) in code.iter().enumerate() {
        let [op_raw, dst, a, b] = word.to_le_bytes();
        let op = Opcode::from_u8(op_raw).ok_or(ProgramError::InvalidOpcode { pc, raw: op_raw })?;
        let imm = u16::from_le_bytes([a, b]);
        match op {
            Opcode::LoadConst => {
                check_reg(pc, dst)?;
                if usize::from(imm) >= consts.len() {
                    return Err(ProgramError::ConstOutOfBounds { pc, idx: imm });
                }
            }
            Opcode::LoadField => {
                check_reg(pc, dst)?;
                if FieldId::from_u8(a).is_none() {
                    return Err(ProgramError::InvalidField { pc, field: a });
                }
            }
            Opcode::Not => {
                check_reg(pc, dst)?;
                check_reg(pc, a)?;
            }
            Opcode::And
            | Opcode::Or
            | Opcode::CmpEqU32
            | Opcode::CmpLtF32
            | Opcode::CmpLeF32
            | Opcode::CmpGtF32
            | Opcode::CmpGeF32
            | Opcode::CmpLtU32
            | Opcode::BitTest => {
                check_reg(pc, dst)?;
                check_reg(pc, a)?;
                check_reg(pc, b)?;
            }
            Opcode::CallPred | Opcode::RetEffect => {
                check_reg(pc, dst)?;
                if usize::from(imm) >= consts.len() {
                    return Err(ProgramError::ConstOutOfBounds { pc, idx: imm });
                }
            }
            Opcode::Jump | Opcode::JumpIfFalse => {
                if op == Opcode::JumpIfFalse {
                    check_reg(pc, dst)?;
                }
                let offset = i16::from_le_bytes([a, b]) as isize;
                let target = pc as isize + 1 + offset;
                if target < 0 || target > code.len() as isize {
                    return Err(ProgramError::JumpOutOfBounds { pc, target });
                }
            }
            Opcode::RetReplace => {
                if TransitionMode::from_raw(b).is_none() {
                    return Err(ProgramError::InvalidTransitionMode { pc, mode: b });
                }
            }
            Opcode::RetNative | Opcode::RetBlock => {}
        }
    }
    Ok(())
}

fn check_reg(pc: usize, reg: u8) -> Result<(), ProgramError> {
    if usize::from(reg) >= REG_COUNT {
        Err(ProgramError::InvalidRegister { pc, reg })
    } else {
        Ok(())
    }
}

/// Snapshot passed to the Tier 0 VM for a single entry evaluation.
#[derive(Clone, Copy, Debug)]
pub struct VmContext {
    pub eval: RuleEvalState,
    pub current_action: ActionId,
    pub rng_roll: u8,
}

/// Execute a validated bytecode slice starting at `entry` (Tier 0 VM).
pub fn execute_entry(
    entry: ProgramEntry,
    code: &[u32],
    consts: &[u32],
    ctx: &VmContext,
    mut custom_pred: impl FnMut(PredicateId, u32) -> bool,
) -> VmOutcome {
    let start = entry.start_pc as usize;
    let end = start + usize::from(entry.len);
    let mut regs = [0u32; REG_COUNT];
    let mut pc = start;
    // Bounded by entry length to guarantee termination even if jumped backwards.
    let mut budget = entry.len.saturating_mul(2).max(16);

    while pc < end && budget > 0 {
        budget -= 1;
        let [op_raw, dst, a, b] = code[pc].to_le_bytes();
        let Some(op) = Opcode::from_u8(op_raw) else {
            return VmOutcome::Native;
        };
        let imm = u16::from_le_bytes([a, b]);
        match op {
            Opcode::LoadConst => regs[usize::from(dst)] = consts[usize::from(imm)],
            Opcode::LoadField => {
                regs[usize::from(dst)] = match FieldId::from_u8(a) {
                    Some(FieldId::HealthRatio) => ctx.eval.health_ratio.to_bits(),
                    Some(FieldId::TargetDistance) => {
                        ctx.eval.target_distance.unwrap_or(-1.0).to_bits()
                    }
                    Some(FieldId::Area) => u32::from(ctx.eval.area),
                    Some(FieldId::PreviousAction) => {
                        u32::from(ctx.eval.previous_action.group) << 8
                            | u32::from(ctx.eval.previous_action.slot)
                    }
                    Some(FieldId::CurrentAction) => {
                        u32::from(ctx.current_action.group) << 8
                            | u32::from(ctx.current_action.slot)
                    }
                    Some(FieldId::RngRoll) => u32::from(ctx.rng_roll),
                    Some(FieldId::Enraged) => u32::from(ctx.eval.enraged),
                    Some(FieldId::Fatigued) => u32::from(ctx.eval.fatigued),
                    Some(FieldId::Ferocious) => u32::from(ctx.eval.ferocious),
                    Some(FieldId::SubKind) => u32::from(ctx.eval.sub_kind),
                    Some(FieldId::PartBrokenMask) => u32::from(ctx.eval.part_broken_mask),
                    Some(FieldId::QuestRank) => u32::from(ctx.eval.quest_rank),
                    Some(FieldId::TargetValidMask) => u32::from(ctx.eval.target_valid_mask),
                    Some(FieldId::TargetKind) => u32::from(ctx.eval.target_kind),
                    Some(FieldId::CombatMode) => u32::from(ctx.eval.combat_mode),
                    Some(FieldId::TargetAngle) => ctx.eval.target_angle.to_bits(),
                    Some(FieldId::TargetDy) => ctx.eval.target_dy.to_bits(),
                    Some(FieldId::SelfGroundHeight) => ctx.eval.self_ground_h.to_bits(),
                    Some(FieldId::ActorFlags) => ctx.eval.actor_flags,
                    Some(FieldId::StatusFlags) => ctx.eval.status_flags,
                    Some(FieldId::EmcMode) => u32::from(ctx.eval.emc_mode),
                    Some(FieldId::EmcState) => u32::from(ctx.eval.emc_state),
                    Some(FieldId::QuestMap) => u32::from(ctx.eval.quest_map),
                    None => 0,
                };
            }
            Opcode::Not => regs[usize::from(dst)] = u32::from(regs[usize::from(a)] == 0),
            Opcode::And => {
                regs[usize::from(dst)] =
                    u32::from(regs[usize::from(a)] != 0 && regs[usize::from(b)] != 0);
            }
            Opcode::Or => {
                regs[usize::from(dst)] =
                    u32::from(regs[usize::from(a)] != 0 || regs[usize::from(b)] != 0);
            }
            Opcode::CmpEqU32 => {
                regs[usize::from(dst)] = u32::from(regs[usize::from(a)] == regs[usize::from(b)]);
            }
            Opcode::CmpLtF32 => {
                let lhs = f32::from_bits(regs[usize::from(a)]);
                let rhs = f32::from_bits(regs[usize::from(b)]);
                regs[usize::from(dst)] = u32::from(lhs < rhs);
            }
            Opcode::CmpLeF32 => {
                let lhs = f32::from_bits(regs[usize::from(a)]);
                let rhs = f32::from_bits(regs[usize::from(b)]);
                regs[usize::from(dst)] = u32::from(lhs <= rhs);
            }
            Opcode::CmpGtF32 => {
                let lhs = f32::from_bits(regs[usize::from(a)]);
                let rhs = f32::from_bits(regs[usize::from(b)]);
                regs[usize::from(dst)] = u32::from(lhs > rhs);
            }
            Opcode::CmpGeF32 => {
                let lhs = f32::from_bits(regs[usize::from(a)]);
                let rhs = f32::from_bits(regs[usize::from(b)]);
                regs[usize::from(dst)] = u32::from(lhs >= rhs);
            }
            Opcode::CmpLtU32 => {
                regs[usize::from(dst)] = u32::from(regs[usize::from(a)] < regs[usize::from(b)]);
            }
            Opcode::BitTest => {
                let shift = regs[usize::from(b)] & 31;
                regs[usize::from(dst)] = (regs[usize::from(a)] >> shift) & 1;
            }
            Opcode::CallPred => {
                let id = PredicateId(consts[usize::from(imm)]);
                let arg = regs[usize::from(dst)];
                regs[usize::from(dst)] = u32::from(custom_pred(id, arg));
            }
            Opcode::Jump => {
                let offset = i16::from_le_bytes([a, b]) as isize;
                pc = (pc as isize + 1 + offset) as usize;
                continue;
            }
            Opcode::JumpIfFalse => {
                if regs[usize::from(dst)] == 0 {
                    let offset = i16::from_le_bytes([a, b]) as isize;
                    pc = (pc as isize + 1 + offset) as usize;
                    continue;
                }
            }
            Opcode::RetNative => return VmOutcome::Native,
            Opcode::RetReplace => {
                let mode = TransitionMode::from_raw(b).unwrap_or(TransitionMode::Normal);
                return VmOutcome::Replace {
                    action: ActionId::new(dst, a),
                    mode,
                };
            }
            Opcode::RetBlock => return VmOutcome::Block,
            Opcode::RetEffect => {
                return VmOutcome::Effect {
                    id: EffectId(consts[usize::from(imm)]),
                    arg: regs[usize::from(dst)],
                };
            }
        }
        pc += 1;
    }

    VmOutcome::Native
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn validates_and_executes_tier0_bytecode() {
        // if hp < 0.35 && area == 5 -> replace (2, 4) force
        let consts = [0.35f32.to_bits(), 5];
        let code = [
            encode(Opcode::LoadField, 0, FieldId::HealthRatio as u8, 0),
            encode_imm16(Opcode::LoadConst, 1, 0),
            encode(Opcode::CmpLtF32, 2, 0, 1),
            encode(Opcode::LoadField, 3, FieldId::Area as u8, 0),
            encode_imm16(Opcode::LoadConst, 4, 1),
            encode(Opcode::CmpEqU32, 5, 3, 4),
            encode(Opcode::And, 6, 2, 5),
            encode_imm16(Opcode::JumpIfFalse, 6, 1),
            encode(Opcode::RetReplace, 2, 4, TransitionMode::Force as u8),
            encode(Opcode::RetNative, 0, 0, 0),
        ];
        let entries = [ProgramEntry {
            kind: TriggerKind::ActionRequest,
            trigger: ActionId::new(0, 3),
            priority: 10,
            start_pc: 0,
            len: code.len() as u16,
        }];
        validate_program(&entries, &code, &consts).unwrap();

        let match_ctx = VmContext {
            eval: RuleEvalState {
                area: 5,
                health_ratio: 0.25,
                target_distance: Some(300.0),
                ..RuleEvalState::default()
            },
            current_action: ActionId::new(0, 3),
            rng_roll: 0,
        };
        assert_eq!(
            execute_entry(entries[0], &code, &consts, &match_ctx, |_, _| false),
            VmOutcome::Replace {
                action: ActionId::new(2, 4),
                mode: TransitionMode::Force,
            }
        );

        let miss_ctx = VmContext {
            eval: RuleEvalState {
                health_ratio: 0.80,
                ..match_ctx.eval
            },
            ..match_ctx
        };
        assert_eq!(
            execute_entry(entries[0], &code, &consts, &miss_ctx, |_, _| false),
            VmOutcome::Native
        );
    }
}
