//! Decompile validated `BehaviorProgram` bytecode back into block-structured `.mbh` DSL source.

use crate::lexer::Error;
use mhgu_sdk::monster::{
    ActionId, MonsterKind, TransitionMode,
    program::{FieldId, Opcode, ProgramEntry, REG_COUNT, TriggerKind, validate_program},
};
use alloc::{borrow::ToOwned, format, string::{String, ToString}, vec::Vec};
use core::fmt::Write;

pub fn decompile(
    kind: MonsterKind,
    entries: &[ProgramEntry],
    code: &[u32],
    consts: &[u32],
) -> Result<String, Error> {
    validate_program(entries, code, consts)
        .map_err(|err| Error::new(format!("cannot decompile invalid program: {err}")))?;

    let mut out = format!("mbh 1;\nmonster {};\n\n", kind.get());
    let mut remaps = Vec::new();
    let mut others = Vec::new();

    for entry in entries {
        match entry.kind {
            TriggerKind::ActionRequest => remaps.push(entry),
            TriggerKind::AfterAction | TriggerKind::Think => others.push(entry),
        }
    }

    if !remaps.is_empty() {
        out.push_str("remap {\n");
        for entry in remaps {
            out.push_str("    ");
            decompile_entry(entry, code, consts, &mut out, true)?;
            out.push('\n');
        }
        out.push_str("}\n\n");
    }

    for entry in others {
        decompile_entry(entry, code, consts, &mut out, false)?;
        out.push_str("\n\n");
    }

    Ok(out)
}

fn decompile_entry(
    entry: &ProgramEntry,
    code: &[u32],
    consts: &[u32],
    out: &mut String,
    in_remap: bool,
) -> Result<(), Error> {
    let start = entry.start_pc as usize;
    let end = start + usize::from(entry.len);
    let mut exprs: [Option<String>; REG_COUNT] = Default::default();
    let mut reg_consts: [Option<u32>; REG_COUNT] = Default::default();
    let mut cond_parts: Vec<String> = Vec::new();
    let mut outcome_str = String::new();

    for pc in start..end {
        let [op_raw, dst, a, b] = code[pc].to_le_bytes();
        let op = Opcode::from_u8(op_raw).ok_or_else(|| Error::new("invalid opcode"))?;
        let imm = u16::from_le_bytes([a, b]);
        match op {
            Opcode::LoadConst => {
                let val = consts[usize::from(imm)];
                reg_consts[usize::from(dst)] = Some(val);
                exprs[usize::from(dst)] = Some(val.to_string());
            }
            Opcode::LoadField => {
                reg_consts[usize::from(dst)] = None;
                let name = match FieldId::from_u8(a) {
                    Some(FieldId::HealthRatio) => "self.hp",
                    Some(FieldId::TargetDistance) => "self.target_distance()",
                    Some(FieldId::Area) => "self.area",
                    Some(FieldId::PreviousAction) => "self.prev",
                    Some(FieldId::CurrentAction) => "self.curr",
                    Some(FieldId::RngRoll) => "self.rng",
                    Some(FieldId::Enraged) => "self.enraged",
                    Some(FieldId::Fatigued) => "self.fatigued",
                    Some(FieldId::Ferocious) => "self.ferocious",
                    Some(FieldId::SubKind) => "self.sub_kind",
                    Some(FieldId::PartBrokenMask) => "self.part_broken",
                    Some(FieldId::QuestRank) => "quest.rank",
                    Some(FieldId::TargetValidMask) => "self.has_target_slot",
                    Some(FieldId::TargetKind) => "self.target_kind",
                    Some(FieldId::MoveMode) => "self.move_mode",
                    Some(FieldId::TargetAngle) => "self.target_angle()",
                    Some(FieldId::TargetDy) => "self.target_dy()",
                    Some(FieldId::SelfGroundHeight) => "self.ground_height()",
                    Some(FieldId::ActorFlags) => "self.actor_flag",
                    Some(FieldId::StatusFlags) => "self.status_flag",
                    Some(FieldId::EmcMode) => "self.emc_mode",
                    Some(FieldId::EmcState) => "self.state",
                    Some(FieldId::QuestMap) => "quest.map",
                    None => "self.unknown",
                };
                exprs[usize::from(dst)] = Some(name.to_owned());
            }
            Opcode::CmpEqU32 => {
                let lhs = exprs[usize::from(a)].as_deref().unwrap_or("?");
                let raw = reg_consts[usize::from(b)].unwrap_or(0);
                let text = if lhs == "self.prev" || lhs == "self.curr" {
                    format!("{lhs}(action[{}:{}])", (raw >> 8) as u8, (raw & 0xff) as u8)
                } else {
                    let rhs = match (lhs, raw) {
                        ("quest.rank", 0) => "QuestRank::Low",
                        ("quest.rank", 1) => "QuestRank::High",
                        ("quest.rank", 2) => "QuestRank::Arena",
                        ("quest.rank", 3) => "QuestRank::G",
                        ("self.target_kind", 0) => "TargetKind::None",
                        ("self.target_kind", 1) => "TargetKind::Player",
                        ("self.target_kind", 2) => "TargetKind::Monster",
                        ("self.move_mode", 0) => "MoveMode::Ground",
                        ("self.move_mode", 1) => "MoveMode::Air",
                        ("self.move_mode", 2) => "MoveMode::Float",
                        ("self.move_mode", 3) => "MoveMode::Hover",
                        ("self.move_mode", 4) => "MoveMode::Submerged",
                        ("self.move_mode", 5) => "MoveMode::Wall",
                        ("self.move_mode", 6) => "MoveMode::Ceiling",
                        _ => "",
                    };
                    if rhs.is_empty() {
                        format!("{lhs} == {raw}")
                    } else {
                        format!("{lhs} == {rhs}")
                    }
                };
                exprs[usize::from(dst)] = Some(text);
            }
            Opcode::CmpLtF32 | Opcode::CmpLeF32 | Opcode::CmpGtF32 | Opcode::CmpGeF32 => {
                let lhs = exprs[usize::from(a)].as_deref().unwrap_or("?");
                let val = f32::from_bits(reg_consts[usize::from(b)].unwrap_or(0));
                let sym = match op {
                    Opcode::CmpLtF32 => "<",
                    Opcode::CmpLeF32 => "<=",
                    Opcode::CmpGtF32 => ">",
                    Opcode::CmpGeF32 => ">=",
                    _ => unreachable!(),
                };
                exprs[usize::from(dst)] = Some(format!("{lhs} {sym} {val}"));
            }
            Opcode::And => {
                let l = exprs[usize::from(a)].as_deref().unwrap_or("?");
                let r = exprs[usize::from(b)].as_deref().unwrap_or("?");
                exprs[usize::from(dst)] = Some(format!("{l} && {r}"));
            }
            Opcode::Or => {
                let l = exprs[usize::from(a)].as_deref().unwrap_or("?");
                let r = exprs[usize::from(b)].as_deref().unwrap_or("?");
                exprs[usize::from(dst)] = Some(format!("({l} || {r})"));
            }
            Opcode::Not => {
                let v = exprs[usize::from(a)].as_deref().unwrap_or("?");
                exprs[usize::from(dst)] = Some(format!("!({v})"));
            }
            Opcode::JumpIfFalse => {
                if let Some(cond) = &exprs[usize::from(dst)] {
                    cond_parts.push(cond.clone());
                }
            }
            Opcode::RetReplace => {
                match TransitionMode::from_raw(b) {
                    Some(TransitionMode::Force) => {
                        let _ = write!(outcome_str, "force(action[{dst}:{a}]);");
                    }
                    Some(TransitionMode::Interrupt) => {
                        let _ = write!(outcome_str, "interrupt(action[{dst}:{a}]);");
                    }
                    _ => {
                        let _ = write!(outcome_str, "action[{dst}:{a}]();");
                    }
                }
            }
            Opcode::RetBlock => outcome_str.push_str("block;"),
            Opcode::BitTest => {
                let lhs = exprs[usize::from(a)].as_deref().unwrap_or("?");
                let bit = reg_consts[usize::from(b)].unwrap_or(0);
                exprs[usize::from(dst)] = Some(format!("{lhs}({bit})"));
            }
            Opcode::RetNative
            | Opcode::Jump
            | Opcode::CallPred
            | Opcode::RetEffect
            | Opcode::CmpLtU32 => {}
        }
    }

    let cond_expr = if cond_parts.is_empty() {
        None
    } else {
        Some(cond_parts.join(" && "))
    };

    match entry.kind {
        TriggerKind::ActionRequest => {
            out.push_str("on action[");
            if entry.trigger == ActionId::ANY {
                out.push('*');
            } else if entry.trigger.slot == ActionId::ANY_SLOT {
                let _ = write!(out, "{}:*", entry.trigger.group);
            } else {
                let _ = write!(out, "{}:{}", entry.trigger.group, entry.trigger.slot);
            }
            out.push(']');
            if entry.priority > 0 {
                let _ = write!(out, " priority {}", entry.priority);
            }
            out.push_str(" => ");
            if let Some(cond) = cond_expr {
                let _ = write!(out, "if {cond} {{ {outcome_str} }}");
            } else {
                out.push_str(&outcome_str);
            }
            if !in_remap {
                out.push('\n');
            }
        }
        TriggerKind::AfterAction => {
            let _ = write!(out, "after {{\n    action[{}:{}]", entry.trigger.group, entry.trigger.slot);
            if entry.priority > 0 {
                let _ = write!(out, " priority {}", entry.priority);
            }
            if let Some(cond) = cond_expr {
                let _ = write!(out, " => if {cond} {{\n        {outcome_str}\n    }}\n}}");
            } else {
                let _ = write!(out, " => {outcome_str}\n}}");
            }
        }
        TriggerKind::Think => {
            if entry.trigger != ActionId::ANY && entry.trigger.group == 0 {
                let _ = write!(out, "think {{\n    state[{}]", entry.trigger.slot);
                if entry.priority > 0 {
                    let _ = write!(out, " priority {}", entry.priority);
                }
                if let Some(cond) = cond_expr {
                    let _ = write!(out, " => if {cond} {{\n        {outcome_str}\n    }}\n}}");
                } else {
                    let _ = write!(out, " => {outcome_str}\n}}");
                }
            } else if entry.trigger != ActionId::ANY {
                if let Some(exact) = crate::event_entry_name(entry.trigger.group, entry.trigger.slot) {
                    let _ = write!(out, "events {{\n    {exact}");
                } else {
                    let ev = crate::event_table_name(entry.trigger.group)
                        .map(ToOwned::to_owned)
                        .unwrap_or_else(|| format!("event[{}]", entry.trigger.group));
                    let _ = write!(out, "events {{\n    {ev}[{}]", entry.trigger.slot);
                }
                if entry.priority > 0 {
                    let _ = write!(out, " priority {}", entry.priority);
                }
                if let Some(cond) = cond_expr {
                    let _ = write!(out, " => if {cond} {{\n        {outcome_str}\n    }}\n}}");
                } else {
                    let _ = write!(out, " => {outcome_str}\n}}");
                }
            } else {
                out.push_str("think");
                if entry.priority > 0 {
                    let _ = write!(out, " priority {}", entry.priority);
                }
                if let Some(cond) = cond_expr {
                    let _ = write!(out, " {{\n    if {cond} {{\n        {outcome_str}\n    }}\n}}");
                } else {
                    let _ = write!(out, " {{\n    {outcome_str}\n}}");
                }
            }
        }
    }

    Ok(())
}
