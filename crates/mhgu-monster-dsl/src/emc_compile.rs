//! Compile `.mbh` `state N` / `macro M` blocks into native MHGU `EMC\0` bytecode
//! with SDK extension opcodes (`0xA8` custom predicate, `0xA9` custom effect).

use crate::{
    lexer::Error,
    parser::{ActionRef, CmpOp, CondExpr, Document, OutcomeExpr, RuleStmt, Trigger, WeightedChoice},
};
use mhgu_sdk::monster::{
    ActionId,
    emc::{EXT_EFFECT_OP, EXT_PRED_OP},
    policy::{EffectId, PredicateId},
};
use alloc::{collections::BTreeMap, ffi::CString, format, string::String, vec, vec::Vec};

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct CompiledEmcScript {
    pub table: u8,
    pub index: u8,
    pub bytes: Vec<u8>,
}

/// Compile all `state N` (`table = 0`) and `macro M` (`table = 1`) rules in `doc`
/// into native `EMC\0` scripts with `0xA8`/`0xA9` extension opcodes.
pub fn compile_emc_scripts(
    doc: &Document,
    actions: &BTreeMap<&str, ActionId>,
    uses: &BTreeMap<&str, String>,
) -> Result<Vec<CompiledEmcScript>, Error> {
    let mut grouped: BTreeMap<(u8, u8), Vec<&RuleStmt>> = BTreeMap::new();
    for rule in &doc.rules {
        match rule.trigger {
            Trigger::Think(Some((table_id, state_id))) => {
                grouped.entry((table_id, state_id)).or_default().push(rule);
            }
            Trigger::Macro(macro_id) => {
                grouped.entry((1, macro_id)).or_default().push(rule);
            }
            _ => {}
        }
    }

    let mut scripts = Vec::with_capacity(grouped.len());
    for ((table, index), rules) in grouped {
        let mut bytes = Vec::new();
        for rule in rules {
            emit_emc_rule(rule, actions, uses, &mut bytes)?;
        }
        bytes.push(0xFF);
        scripts.push(CompiledEmcScript {
            table,
            index,
            bytes,
        });
    }
    Ok(scripts)
}

fn emit_emc_rule(
    rule: &RuleStmt,
    actions: &BTreeMap<&str, ActionId>,
    uses: &BTreeMap<&str, String>,
    out: &mut Vec<u8>,
) -> Result<(), Error> {
    let mut closers: Vec<Vec<u8>> = Vec::new();
    for cond in &rule.conditions {
        emit_emc_cond_open(cond, uses, rule.span, out, &mut closers)?;
    }

    if rule.choices.len() == 1 && rule.choices[0].percent == 100 {
        for outcome in &rule.choices[0].outcomes {
            emit_emc_outcome(outcome, actions, uses, rule.span, out)?;
        }
    } else {
        emit_emc_choose(&rule.choices, actions, uses, rule.span, out)?;
    }

    for closer in closers.into_iter().rev() {
        out.extend_from_slice(&closer);
    }
    Ok(())
}

fn emit_emc_cond_open(
    cond: &CondExpr,
    uses: &BTreeMap<&str, String>,
    span: crate::lexer::Span,
    out: &mut Vec<u8>,
    closers: &mut Vec<Vec<u8>>,
) -> Result<(), Error> {
    match cond {
        CondExpr::And(lhs, rhs) => {
            emit_emc_cond_open(lhs, uses, span, out, closers)?;
            emit_emc_cond_open(rhs, uses, span, out, closers)?;
        }
        CondExpr::FieldCmp { field, op, value } => match (field.as_str(), op) {
            ("enraged", CmpOp::Eq) => {
                out.extend_from_slice(&[0x24, 0x00]);
                closers.push(vec![0x24, 0xFF]);
            }
            ("fatigued", CmpOp::Eq) => {
                out.extend_from_slice(&[0x1C, 0x00]);
                closers.push(vec![0x1C, 0xFF]);
            }
            ("quest_rank", CmpOp::Ge) => {
                out.extend_from_slice(&[0x6A, 0x00, 0x6A, 0x01, *value as u8]);
                closers.push(vec![0x6A, 0xFF]);
            }
            ("emc_mode", CmpOp::Eq) => {
                out.extend_from_slice(&[0x6F, 0x00, 0x00, 0x6F, 0x01, *value as u8]);
                closers.push(vec![0x6F, 0xFF]);
            }
            ("combat_mode", CmpOp::Eq) => {
                out.extend_from_slice(&[0x0C, 0x00, 0x0C, 0x01, *value as u8]);
                closers.push(vec![0x0C, 0xFF]);
            }
            ("target_kind", CmpOp::Eq) => {
                out.extend_from_slice(&[0x6D, 0x00, 0x00, 0x6D, 0x01, *value as u8]);
                closers.push(vec![0x6D, 0xFF]);
            }
            _ => {
                return Err(Error::at(
                    span,
                    format!("condition '{field}' cannot be lowered directly to native EMC"),
                ));
            }
        },
        CondExpr::FieldBetween { field, min, max } if field == "target_distance" => {
            let band = match (*min as u32, *max as u32) {
                (0, 300) => 0u8,
                (300, 650) => 1u8,
                (650, 1200) => 2u8,
                _ => 3u8,
            };
            out.extend_from_slice(&[0x0B, 0x00, 0x00, 0x0B, 0x01, band]);
            closers.push(vec![0x0B, 0xFF]);
        }
        CondExpr::HasTarget(slot) => {
            out.extend_from_slice(&[0x11, 0x00, *slot]);
            closers.push(vec![0x11, 0xFF]);
        }
        CondExpr::Not(inner) => match inner.as_ref() {
            CondExpr::FieldCmp { field, op: CmpOp::Eq, .. } if field == "enraged" => {
                out.extend_from_slice(&[0x77, 0x00, 0x00, 0x00, 0x77, 0x01, 0x00]);
                closers.push(vec![0x77, 0xFF]);
            }
            CondExpr::FieldCmp { field, op: CmpOp::Eq, .. } if field == "fatigued" => {
                out.extend_from_slice(&[0x1C, 0x00, 0x1C, 0x02]);
                closers.push(vec![0x1C, 0xFF]);
            }
            CondExpr::FieldCmp { field, op: CmpOp::Eq, value } if field == "combat_mode" => {
                out.extend_from_slice(&[0x0C, 0x00, 0x0C, 0x01, *value as u8, 0x0C, 0x02]);
                closers.push(vec![0x0C, 0xFF]);
            }
            CondExpr::FieldCmp { field, op: CmpOp::Eq, value } if field == "emc_mode" => {
                out.extend_from_slice(&[0x6F, 0x00, 0x00, 0x6F, 0x01, *value as u8, 0x6F, 0x02]);
                closers.push(vec![0x6F, 0xFF]);
            }
            CondExpr::FieldCmp { field, op: CmpOp::Eq, value } if field == "target_kind" => {
                out.extend_from_slice(&[0x6D, 0x00, 0x00, 0x6D, 0x01, *value as u8, 0x6D, 0x02]);
                closers.push(vec![0x6D, 0xFF]);
            }
            CondExpr::FieldCmp { field, op: CmpOp::Eq, value } if field == "quest_map" => {
                out.extend_from_slice(&[0x29, 0x00, 0x29, 0x01, *value as u8, 0x29, 0x02]);
                closers.push(vec![0x29, 0xFF]);
            }
            _ => {
                return Err(Error::at(span, "unsupported negated condition in native EMC"));
            }
        },
        CondExpr::Custom { path, arg } => {
            let full = resolve_ext_name(path, uses, span)?;
            let cstr = CString::new(full)
                .map_err(|_| Error::at(span, "extension name contains NUL byte"))?;
            let id = PredicateId::from_name(&cstr);
            out.push(EXT_PRED_OP);
            out.push(0x00);
            out.extend_from_slice(&id.0.to_le_bytes());
            out.extend_from_slice(&arg.to_le_bytes());
            closers.push(vec![EXT_PRED_OP, 0xFF]);
        }
        _ => {
            return Err(Error::at(span, "unsupported condition expression in native EMC"));
        }
    }
    Ok(())
}

fn emit_emc_choose(
    choices: &[WeightedChoice],
    actions: &BTreeMap<&str, ActionId>,
    uses: &BTreeMap<&str, String>,
    span: crate::lexer::Span,
    out: &mut Vec<u8>,
) -> Result<(), Error> {
    out.extend_from_slice(&[0x02, 0x00]);
    for c in choices {
        out.extend_from_slice(&[0x02, 0x01, c.percent]);
        for outcome in &c.outcomes {
            emit_emc_outcome(outcome, actions, uses, span, out)?;
        }
    }
    out.extend_from_slice(&[0x02, 0xFF]);
    Ok(())
}

fn emit_emc_outcome(
    outcome: &OutcomeExpr,
    actions: &BTreeMap<&str, ActionId>,
    uses: &BTreeMap<&str, String>,
    span: crate::lexer::Span,
    out: &mut Vec<u8>,
) -> Result<(), Error> {
    match outcome {
        OutcomeExpr::Replace { action, .. } => {
            let id = match action {
                ActionRef::Literal(id) => *id,
                ActionRef::Alias(name) => actions
                    .get(name.as_str())
                    .copied()
                    .ok_or_else(|| Error::at(span, format!("unknown action alias '{name}'")))?,
            };
            out.extend_from_slice(&[0x00, id.group, id.slot]);
        }
        OutcomeExpr::Goto(state_id) => {
            out.extend_from_slice(&[0x20, *state_id]);
        }
        OutcomeExpr::CallMacro(macro_id) => {
            out.extend_from_slice(&[0x14, *macro_id]);
        }
        OutcomeExpr::Wait => {
            out.push(0x48);
        }
        OutcomeExpr::Nop => {}
        OutcomeExpr::Native(bytes) => {
            out.extend_from_slice(bytes);
        }
        OutcomeExpr::Effect { path, arg } => {
            let full = resolve_ext_name(path, uses, span)?;
            let cstr = CString::new(full)
                .map_err(|_| Error::at(span, "extension name contains NUL byte"))?;
            let id = EffectId::from_name(&cstr);
            out.push(EXT_EFFECT_OP);
            out.extend_from_slice(&id.0.to_le_bytes());
            out.extend_from_slice(&arg.to_le_bytes());
        }
        OutcomeExpr::Block => {
            return Err(Error::at(span, "'block' is only valid in 'remap' / 'after' rules"));
        }
    }
    Ok(())
}

fn resolve_ext_name(
    path: &[String],
    uses: &BTreeMap<&str, String>,
    span: crate::lexer::Span,
) -> Result<String, Error> {
    match path {
        [ns, name] => Ok(format!("{ns}::{name}")),
        [alias] => Ok(uses
            .get(alias.as_str())
            .cloned()
            .unwrap_or_else(|| format!("mhgu::{alias}"))),
        _ => Err(Error::at(span, "invalid extension path")),
    }
}
