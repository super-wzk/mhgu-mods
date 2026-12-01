//! Bounded ARM32 symbolic path lifter for MHGU `uEnemy` behavior vtable slots:
//! - Slot 127 (`+0x1fc`): `sub_76154` action remap -> `on(...)` rules
//! - Slot 130 (`+0x208`) & Slot 132 (`+0x210`): AI update/think -> `think()` rules

use crate::elf::Image;
use std::collections::{BTreeSet, VecDeque};

const MAX_STATES: usize = 2048;
const MAX_STEPS_PER_PATH: usize = 200;

const FN_CURR_ACTION: u32 = 0x0006_ff44;
const FN_ACTION_DISPATCH: u32 = 0x0007_6154;
const FN_ENRAGED: u32 = 0x0008_16d0;
const FN_FATIGUED: u32 = 0x0008_172c;
const FN_FEROCIOUS: u32 = 0x0008_1790;
const FN_LOW_HP: u32 = 0x0008_17a4;
const FN_PART_BROKEN: u32 = 0x0009_d428;
const FN_QUEST_RANK: u32 = 0x003a_8d68;

#[derive(Clone, Debug, PartialEq, Eq)]
enum SymVal {
    Unknown,
    Const(u32),
    Actor,
    GroupPtr,
    SlotPtr,
    GroupVal { bias: i32, mask: u8 },
    SlotVal { bias: i32 },
    ActorByte { offset: u32 },
    Call(u32),
    CurrActionCall { group: u8, slot: u8 },
    PartBrokenCall { part: u8 },
}

#[derive(Clone, Copy, Debug, PartialEq, Eq, PartialOrd, Ord)]
pub enum LiftedCond {
    Enraged(bool),
    Fatigued(bool),
    Ferocious(bool),
    LowHp(bool),
    Area(u8),
    SubKind(u8),
    PrevGroup(u8),
    PrevSlot(u8),
    CurrAction(u8, u8, bool),
    PartBroken(u8, bool),
    QuestRankGe(u8),
    QuestRankLt(u8),
}

#[derive(Clone, Debug, PartialEq, Eq, PartialOrd, Ord)]
pub struct LiftedRule {
    /// `None` means wildcard `*`
    pub in_group: Option<u8>,
    /// `None` means wildcard `*`
    pub in_slot: Option<u8>,
    pub out_group: u8,
    pub out_slot: u8,
    pub conds: Vec<LiftedCond>,
}

#[derive(Clone, Debug, PartialEq, Eq, PartialOrd, Ord)]
pub struct LiftedThink {
    pub out_group: u8,
    pub out_slot: u8,
    pub force: bool,
    pub conds: Vec<LiftedCond>,
}

#[derive(Clone, Debug)]
enum CmpInfo {
    GroupVal { bias: i32, mask: u8, imm: u32 },
    SlotVal { bias: i32, imm: u32 },
    Call { fn_va: u32, imm: u32 },
    CurrAction { group: u8, slot: u8, imm: u32 },
    PartBroken { part: u8, imm: u32 },
    ActorByte { offset: u32, imm: u32 },
}

#[derive(Clone, Debug)]
struct PathState {
    pc: u32,
    steps: usize,
    regs: [SymVal; 16],
    last_cmp: Option<CmpInfo>,
    in_group: Option<u8>,
    in_slot: Option<u8>,
    out_group: Option<u8>,
    out_slot: Option<u8>,
    conds: Vec<LiftedCond>,
}

impl PathState {
    fn entry(entry_pc: u32, has_ptr_args: bool) -> Self {
        let mut regs: [SymVal; 16] = std::array::from_fn(|_| SymVal::Unknown);
        regs[0] = SymVal::Actor;
        if has_ptr_args {
            regs[1] = SymVal::GroupPtr;
            regs[2] = SymVal::SlotPtr;
        }
        Self {
            pc: entry_pc,
            steps: 0,
            regs,
            last_cmp: None,
            in_group: None,
            in_slot: None,
            out_group: None,
            out_slot: None,
            conds: Vec::new(),
        }
    }

    fn record_cond(&mut self, cond: LiftedCond) {
        if !self.conds.contains(&cond) {
            self.conds.push(cond);
        }
    }

    fn apply_cmp(&mut self, taken_cond: u32, is_taken: bool) {
        let Some(cmp) = self.last_cmp.clone() else {
            return;
        };
        let is_eq = match (taken_cond, is_taken) {
            (0, true) | (1, false) => Some(true),
            (0, false) | (1, true) => Some(false),
            _ => None,
        };
        // LT (11) / GE (10)
        let is_lt = match (taken_cond, is_taken) {
            (11, true) | (10, false) => Some(true),
            (11, false) | (10, true) => Some(false),
            _ => None,
        };

        match cmp {
            CmpInfo::GroupVal { bias, mask, imm } if is_eq == Some(true) && mask == 0xff => {
                if let Ok(v) = u8::try_from((imm as i32) - bias) {
                    self.in_group = Some(v);
                }
            }
            CmpInfo::SlotVal { bias, imm } if is_eq == Some(true) => {
                if let Ok(v) = u8::try_from((imm as i32) - bias) {
                    self.in_slot = Some(v);
                }
            }
            CmpInfo::CurrAction { group, slot, imm } if is_eq.is_some() => {
                let eq = is_eq.unwrap();
                let truth = if imm == 0 { !eq } else { eq };
                self.record_cond(LiftedCond::CurrAction(group, slot, truth));
            }
            CmpInfo::PartBroken { part, imm } if is_eq.is_some() => {
                let eq = is_eq.unwrap();
                let truth = if imm == 0 { !eq } else { eq };
                self.record_cond(LiftedCond::PartBroken(part, truth));
            }
            CmpInfo::Call { fn_va, imm } => {
                if fn_va == FN_QUEST_RANK
                    && let Some(lt) = is_lt
                    && let Ok(rank) = u8::try_from(imm)
                {
                    if lt {
                        self.record_cond(LiftedCond::QuestRankLt(rank));
                    } else {
                        self.record_cond(LiftedCond::QuestRankGe(rank));
                    }
                    return;
                }
                if let Some(eq) = is_eq {
                    let truth = if imm == 0 { !eq } else { eq };
                    match fn_va {
                        FN_ENRAGED => self.record_cond(LiftedCond::Enraged(truth)),
                        FN_FATIGUED => self.record_cond(LiftedCond::Fatigued(truth)),
                        FN_FEROCIOUS => self.record_cond(LiftedCond::Ferocious(truth)),
                        FN_LOW_HP => self.record_cond(LiftedCond::LowHp(truth)),
                        _ => {}
                    }
                }
            }
            CmpInfo::ActorByte { offset, imm } if is_eq == Some(true) => {
                if let Ok(v) = u8::try_from(imm) {
                    match offset {
                        4180 => self.record_cond(LiftedCond::Area(v)),
                        29666 => self.record_cond(LiftedCond::PrevGroup(v)),
                        29667 => self.record_cond(LiftedCond::PrevSlot(v)),
                        46580 => self.record_cond(LiftedCond::SubKind(v)),
                        _ => {}
                    }
                }
            }
            _ => {}
        }
    }
}

/// Lift slot 127 (`action_remap`) at `entry_va` into concrete `.mbh` `on(...)` rules.
pub fn lift_action_remap(image: &Image, entry_va: u32) -> Vec<LiftedRule> {
    let mut rules = BTreeSet::new();
    let mut queue = VecDeque::new();
    queue.push_back(PathState::entry(entry_va, true));

    let mut explored = 0usize;
    while let Some(mut st) = queue.pop_front() {
        if explored >= MAX_STATES {
            break;
        }
        explored += 1;

        while st.steps < MAX_STEPS_PER_PATH {
            st.steps += 1;
            let Ok(insn) = image.read_u32(st.pc) else {
                break;
            };
            let cond = insn >> 28;
            if cond == 0xf {
                break;
            }

            if cond == 0xe && (insn & 0x0ff0_0ff0) == 0x0790_0000 {
                if let Some(next_insn) = image.read_u32(st.pc + 4).ok()
                    && (next_insn & 0x0ff0_f000) == 0x0080_f000
                {
                    if try_expand_jump_table(image, &st, insn, &mut queue) {
                        break;
                    }
                }
            }

            if (insn & 0x0e00_0000) == 0x0a00_0000 {
                let link = (insn & 0x0100_0000) != 0;
                let mut imm = (insn & 0x00ff_ffff) as i32;
                if (imm & 0x0080_0000) != 0 {
                    imm -= 0x0100_0000;
                }
                let target = (st.pc as i64 + 8 + (imm as i64) * 4) as u32;
                if link {
                    if cond == 0xe {
                        st.regs[0] = match target {
                            FN_CURR_ACTION => match (&st.regs[1], &st.regs[2]) {
                                (SymVal::Const(g), SymVal::Const(s))
                                    if *g <= 255 && *s <= 255 =>
                                {
                                    SymVal::CurrActionCall {
                                        group: *g as u8,
                                        slot: *s as u8,
                                    }
                                }
                                _ => SymVal::Unknown,
                            },
                            FN_PART_BROKEN => match st.regs[1] {
                                SymVal::Const(p) if p < 8 => {
                                    SymVal::PartBrokenCall { part: p as u8 }
                                }
                                _ => SymVal::Unknown,
                            },
                            _ => SymVal::Call(target),
                        };
                    }
                    st.pc += 4;
                    continue;
                }
                if cond == 0xe {
                    st.pc = target;
                    continue;
                }
                let mut taken = st.clone();
                taken.pc = target;
                taken.apply_cmp(cond, true);
                if queue.len() < MAX_STATES {
                    queue.push_back(taken);
                }
                st.apply_cmp(cond, false);
                st.pc += 4;
                continue;
            }

            if (insn & 0x0fff_8000) == 0x08bd_8000 || insn == 0xe12f_ff1e {
                if st.out_group.is_some() || st.out_slot.is_some() {
                    let has_input = st.in_group.is_some() || st.in_slot.is_some();
                    if has_input || !st.conds.is_empty() {
                        let out_g = st.out_group.or(st.in_group);
                        let out_s = st.out_slot.or(st.in_slot);
                        if let (Some(og), Some(os)) = (out_g, out_s)
                            && (st.in_group != Some(og) || st.in_slot != Some(os))
                        {
                            let mut conds = st.conds.clone();
                            conds.sort();
                            conds.dedup();
                            rules.insert(LiftedRule {
                                in_group: st.in_group,
                                in_slot: st.in_slot,
                                out_group: og,
                                out_slot: os,
                                conds,
                            });
                        }
                    }
                }
                break;
            }

            if cond != 0xe {
                if (insn & 0x0fef_0000) == 0x03a0_0000 {
                    let rd = ((insn >> 12) & 0xf) as usize;
                    let imm = decode_imm12(insn);
                    let mut taken = st.clone();
                    taken.regs[rd] = SymVal::Const(imm);
                    taken.apply_cmp(cond, true);
                    taken.pc += 4;
                    if queue.len() < MAX_STATES {
                        queue.push_back(taken);
                    }
                    st.apply_cmp(cond, false);
                }
                st.pc += 4;
                continue;
            }

            step_unconditional(&mut st, insn, image);
            st.pc += 4;
        }
    }

    rules.into_iter().collect()
}

/// Lift `sub_76154` calls inside AI think/update methods (slots 130 & 132) into `think()` rules.
pub fn lift_think_slot(image: &Image, entry_va: u32) -> Vec<LiftedThink> {
    let mut rules = BTreeSet::new();
    let mut queue = VecDeque::new();
    queue.push_back(PathState::entry(entry_va, false));

    let mut explored = 0usize;
    while let Some(mut st) = queue.pop_front() {
        if explored >= MAX_STATES / 2 {
            break;
        }
        explored += 1;

        while st.steps < MAX_STEPS_PER_PATH {
            st.steps += 1;
            let Ok(insn) = image.read_u32(st.pc) else {
                break;
            };
            let cond = insn >> 28;
            if cond == 0xf {
                break;
            }

            if (insn & 0x0e00_0000) == 0x0a00_0000 {
                let link = (insn & 0x0100_0000) != 0;
                let mut imm = (insn & 0x00ff_ffff) as i32;
                if (imm & 0x0080_0000) != 0 {
                    imm -= 0x0100_0000;
                }
                let target = (st.pc as i64 + 8 + (imm as i64) * 4) as u32;
                if link {
                    if cond == 0xe && target == FN_ACTION_DISPATCH {
                        if let (SymVal::Const(g), SymVal::Const(s)) = (&st.regs[1], &st.regs[2])
                            && *g <= 255
                            && *s <= 255
                        {
                            let force = matches!(st.regs[3], SymVal::Const(1));
                            let mut conds = st.conds.clone();
                            conds.sort();
                            conds.dedup();
                            rules.insert(LiftedThink {
                                out_group: *g as u8,
                                out_slot: *s as u8,
                                force,
                                conds,
                            });
                        }
                    } else if cond == 0xe {
                        st.regs[0] = match target {
                            FN_CURR_ACTION => match (&st.regs[1], &st.regs[2]) {
                                (SymVal::Const(g), SymVal::Const(s))
                                    if *g <= 255 && *s <= 255 =>
                                {
                                    SymVal::CurrActionCall {
                                        group: *g as u8,
                                        slot: *s as u8,
                                    }
                                }
                                _ => SymVal::Unknown,
                            },
                            FN_PART_BROKEN => match st.regs[1] {
                                SymVal::Const(p) if p < 8 => {
                                    SymVal::PartBrokenCall { part: p as u8 }
                                }
                                _ => SymVal::Unknown,
                            },
                            _ => SymVal::Call(target),
                        };
                    }
                    st.pc += 4;
                    continue;
                }
                if cond == 0xe {
                    st.pc = target;
                    continue;
                }
                let mut taken = st.clone();
                taken.pc = target;
                taken.apply_cmp(cond, true);
                if queue.len() < MAX_STATES / 2 {
                    queue.push_back(taken);
                }
                st.apply_cmp(cond, false);
                st.pc += 4;
                continue;
            }

            if (insn & 0x0fff_8000) == 0x08bd_8000 || insn == 0xe12f_ff1e {
                break;
            }

            if cond != 0xe {
                st.pc += 4;
                continue;
            }
            step_unconditional(&mut st, insn, image);
            st.pc += 4;
        }
    }

    rules.into_iter().collect()
}

fn try_expand_jump_table(
    image: &Image,
    st: &PathState,
    ldr_insn: u32,
    queue: &mut VecDeque<PathState>,
) -> bool {
    let rn = ((ldr_insn >> 16) & 0xf) as usize;
    let rm = (ldr_insn & 0xf) as usize;
    let (base_va, idx_sym) = match (&st.regs[rn], &st.regs[rm]) {
        (SymVal::Const(b), other) => (*b, other.clone()),
        (other, SymVal::Const(b)) => (*b, other.clone()),
        _ => return false,
    };

    for case_idx in 0..64u32 {
        let Ok(rel) = image.read_u32(base_va + case_idx * 4) else {
            break;
        };
        if rel == 0 || rel > 0x4000 || (rel & 3) != 0 {
            break;
        }
        let target = base_va.wrapping_add(rel);
        let mut branch = st.clone();
        branch.pc = target;
        match idx_sym {
            SymVal::GroupVal { bias, mask: 0xff } => {
                if let Ok(g) = u8::try_from((case_idx as i32) - bias) {
                    branch.in_group = Some(g);
                }
            }
            SymVal::SlotVal { bias } => {
                if let Ok(s) = u8::try_from((case_idx as i32) - bias) {
                    branch.in_slot = Some(s);
                }
            }
            _ => return false,
        }
        if queue.len() < MAX_STATES {
            queue.push_back(branch);
        }
    }
    true
}

fn step_unconditional(st: &mut PathState, insn: u32, image: &Image) {
    if (insn & 0x0fff_0ff0) == 0x01a0_0000 {
        let rd = ((insn >> 12) & 0xf) as usize;
        let rm = (insn & 0xf) as usize;
        st.regs[rd] = st.regs[rm].clone();
        return;
    }
    if (insn & 0x0fff_0ff0) == 0x01a0_0100 {
        let rd = ((insn >> 12) & 0xf) as usize;
        let rm = (insn & 0xf) as usize;
        st.regs[rd] = st.regs[rm].clone();
        return;
    }
    if (insn & 0x0fff_0000) == 0x03a0_0000 {
        let rd = ((insn >> 12) & 0xf) as usize;
        st.regs[rd] = SymVal::Const(decode_imm12(insn));
        return;
    }
    if (insn & 0x0fff_0000) == 0x028f_0000 {
        let rd = ((insn >> 12) & 0xf) as usize;
        st.regs[rd] = SymVal::Const(st.pc + 8 + decode_imm12(insn));
        return;
    }
    // AND Rd, Rn, #imm (0xe20...)
    if (insn & 0x0ff0_0000) == 0x0200_0000 {
        let rn = ((insn >> 16) & 0xf) as usize;
        let rd = ((insn >> 12) & 0xf) as usize;
        let imm = decode_imm12(insn);
        st.regs[rd] = match &st.regs[rn] {
            SymVal::GroupVal { bias: 0, mask } if imm <= 255 => SymVal::GroupVal {
                bias: 0,
                mask: mask & (imm as u8),
            },
            _ => SymVal::Unknown,
        };
        return;
    }
    if (insn & 0x0ff0_0000) == 0x0240_0000 {
        let rn = ((insn >> 16) & 0xf) as usize;
        let rd = ((insn >> 12) & 0xf) as usize;
        let imm = decode_imm12(insn) as i32;
        st.regs[rd] = match &st.regs[rn] {
            SymVal::GroupVal { bias, mask: 0xff } => SymVal::GroupVal {
                bias: bias - imm,
                mask: 0xff,
            },
            SymVal::SlotVal { bias } => SymVal::SlotVal { bias: bias - imm },
            _ => SymVal::Unknown,
        };
        return;
    }
    if (insn & 0x0ff0_0000) == 0x05d0_0000 {
        let rn = ((insn >> 16) & 0xf) as usize;
        let rd = ((insn >> 12) & 0xf) as usize;
        let imm = insn & 0xfff;
        st.regs[rd] = match st.regs[rn] {
            SymVal::GroupPtr if imm == 0 => SymVal::GroupVal {
                bias: 0,
                mask: 0xff,
            },
            SymVal::SlotPtr if imm == 0 => SymVal::SlotVal { bias: 0 },
            SymVal::Actor => SymVal::ActorByte { offset: imm },
            _ => SymVal::Unknown,
        };
        return;
    }
    if (insn & 0x0ff0_0fff) == 0x05c0_0000 {
        let rn = ((insn >> 16) & 0xf) as usize;
        let rd = ((insn >> 12) & 0xf) as usize;
        if let SymVal::Const(val) = st.regs[rd]
            && let Ok(byte) = u8::try_from(val)
        {
            match st.regs[rn] {
                SymVal::GroupPtr => st.out_group = Some(byte),
                SymVal::SlotPtr => st.out_slot = Some(byte),
                _ => {}
            }
        }
        return;
    }
    if (insn & 0x0fff_0000) == 0x059f_0000 {
        let rd = ((insn >> 12) & 0xf) as usize;
        let lit_va = st.pc + 8 + (insn & 0xfff);
        st.regs[rd] = image
            .read_u32(lit_va)
            .map(SymVal::Const)
            .unwrap_or(SymVal::Unknown);
        return;
    }
    if (insn & 0x0ff0_0000) == 0x0350_0000 {
        let rn = ((insn >> 16) & 0xf) as usize;
        let imm = decode_imm12(insn);
        st.last_cmp = match st.regs[rn] {
            SymVal::GroupVal { bias, mask } => Some(CmpInfo::GroupVal { bias, mask, imm }),
            SymVal::SlotVal { bias } => Some(CmpInfo::SlotVal { bias, imm }),
            SymVal::Call(fn_va) => Some(CmpInfo::Call { fn_va, imm }),
            SymVal::CurrActionCall { group, slot } => {
                Some(CmpInfo::CurrAction { group, slot, imm })
            }
            SymVal::PartBrokenCall { part } => Some(CmpInfo::PartBroken { part, imm }),
            SymVal::ActorByte { offset } => Some(CmpInfo::ActorByte { offset, imm }),
            _ => None,
        };
    }
}

fn decode_imm12(insn: u32) -> u32 {
    let imm8 = insn & 0xff;
    let rot = ((insn >> 8) & 0xf) * 2;
    imm8.rotate_right(rot)
}

fn format_conds(conds: &[LiftedCond]) -> String {
    let mut prev_g = None;
    let mut prev_s = None;
    let mut cond_parts = Vec::new();
    for cond in conds {
        match *cond {
            LiftedCond::Enraged(true) => cond_parts.push("self.enraged".to_owned()),
            LiftedCond::Enraged(false) => cond_parts.push("!self.enraged".to_owned()),
            LiftedCond::Fatigued(true) => cond_parts.push("self.fatigued".to_owned()),
            LiftedCond::Fatigued(false) => cond_parts.push("!self.fatigued".to_owned()),
            LiftedCond::Ferocious(true) => cond_parts.push("self.ferocious".to_owned()),
            LiftedCond::Ferocious(false) => cond_parts.push("!self.ferocious".to_owned()),
            LiftedCond::LowHp(true) => cond_parts.push("self.low_hp".to_owned()),
            LiftedCond::LowHp(false) => cond_parts.push("!self.low_hp".to_owned()),
            LiftedCond::Area(a) => cond_parts.push(format!("self.area == {a}")),
            LiftedCond::SubKind(s) => cond_parts.push(format!("self.sub_kind == {s}")),
            LiftedCond::PrevGroup(g) => prev_g = Some(g),
            LiftedCond::PrevSlot(s) => prev_s = Some(s),
            LiftedCond::CurrAction(g, s, true) => cond_parts.push(format!("self.curr(action[{g}:{s}])")),
            LiftedCond::CurrAction(g, s, false) => cond_parts.push(format!("!self.curr(action[{g}:{s}])")),
            LiftedCond::PartBroken(p, true) => cond_parts.push(format!("self.part_broken({p})")),
            LiftedCond::PartBroken(p, false) => cond_parts.push(format!("!self.part_broken({p})")),
            LiftedCond::QuestRankGe(r) => cond_parts.push(format!("quest.rank >= {r}")),
            LiftedCond::QuestRankLt(r) => cond_parts.push(format!("quest.rank < {r}")),
        }
    }
    if let (Some(pg), Some(ps)) = (prev_g, prev_s) {
        cond_parts.push(format!("self.prev(action[{pg}:{ps}])"));
    }
    cond_parts.join(" && ")
}

/// Format lifted rules and think entries into block-structured `.mbh` DSL statements.
pub fn format_lifted_program(rules: &[LiftedRule], thinks: &[LiftedThink]) -> String {
    let mut out = String::new();
    if !rules.is_empty() {
        out.push_str("remap {\n");
        for rule in rules {
            out.push_str("    on action[");
            match (rule.in_group, rule.in_slot) {
                (Some(g), Some(s)) => out.push_str(&format!("{g}:{s}")),
                (Some(g), None) => out.push_str(&format!("{g}:*")),
                _ => out.push('*'),
            }
            out.push_str("] => ");
            let cond_str = format_conds(&rule.conds);
            let outcome = format!("action[{}:{}]();", rule.out_group, rule.out_slot);
            if cond_str.is_empty() {
                out.push_str(&outcome);
            } else {
                out.push_str(&format!("if {cond_str} {{ {outcome} }}"));
            }
            out.push('\n');
        }
        out.push_str("}\n\n");
    }
    if !thinks.is_empty() {
        out.push_str("think {\n");
        for think in thinks {
            let cond_str = format_conds(&think.conds);
            let outcome = if think.force {
                format!("force(action[{}:{}]);", think.out_group, think.out_slot)
            } else {
                format!("action[{}:{}]();", think.out_group, think.out_slot)
            };
            if cond_str.is_empty() {
                out.push_str(&format!("    {outcome}\n"));
            } else {
                out.push_str(&format!("    if {cond_str} {{\n        {outcome}\n    }}\n"));
            }
        }
        out.push_str("}\n\n");
    }
    out
}
