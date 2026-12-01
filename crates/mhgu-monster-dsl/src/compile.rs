use crate::{
    lexer::{Error, Span},
    parser::{ActionRef, CmpOp, CondExpr, Document, OutcomeExpr, RuleStmt, Trigger, parse},
};
use mhgu_sdk::monster::{
    ActionId, MonsterKind,
    policy::{EffectId, PredicateId},
    program::{
        FieldId, Opcode, ProgramEntry, REG_COUNT, TriggerKind, encode, encode_imm16,
        validate_program,
    },
};
use alloc::{collections::BTreeMap, ffi::CString, format, string::String, vec::Vec};

fn is_u8_float(v: f32) -> bool {
    v.is_finite() && (0.0..=255.0).contains(&v) && ((v as u8) as f32) == v
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct CompiledProgram {
    pub kind: MonsterKind,
    pub entries: Vec<ProgramEntry>,
    pub code: Vec<u32>,
    pub consts: Vec<u32>,
}

pub fn compile(source: &str) -> Result<CompiledProgram, Error> {
    let document = parse(source)?;
    compile_document(&document)
}

pub fn compile_document(doc: &Document) -> Result<CompiledProgram, Error> {
    let mut actions = BTreeMap::new();
    for decl in &doc.actions {
        if actions.insert(decl.name.as_str(), decl.action).is_some() {
            return Err(Error::at(
                decl.span,
                format!("duplicate action alias '{}'", decl.name),
            ));
        }
    }

    let mut uses = BTreeMap::new();
    for decl in &doc.uses {
        let full = format!("{}::{}", decl.namespace, decl.name);
        if uses.insert(decl.alias.as_str(), full).is_some() {
            return Err(Error::at(
                decl.span,
                format!("duplicate use alias '{}'", decl.alias),
            ));
        }
    }

    let mut emitter = Emitter::default();
    let mut entries = Vec::new();
    let mut explicit_after_pairs = alloc::collections::BTreeSet::new();

    for rule in &doc.rules {
        if matches!(rule.trigger, Trigger::Macro(_)) {
            continue;
        }
        if let Trigger::After(prev_ref) = &rule.trigger
            && let Ok(prev_id) = resolve_action(prev_ref, &actions, rule.span)
        {
            explicit_after_pairs.insert(prev_id);
        }
        let entry = compile_rule(rule, &actions, &uses, &mut emitter)?;
        entries.push(entry);
    }

    // Synthesize `AfterAction` follow-ups for multi-step `choose` sequences `{ a(); b(); c(); }`.
    for rule in &doc.rules {
        if matches!(rule.trigger, Trigger::Macro(_)) {
            continue;
        }
        for choice in &rule.choices {
            if choice.outcomes.len() <= 1 {
                continue;
            }
            for pair in choice.outcomes.windows(2) {
                if let (
                    OutcomeExpr::Replace { action: prev_ref, .. },
                    OutcomeExpr::Replace { .. },
                ) = (&pair[0], &pair[1])
                    && let Ok(prev_id) = resolve_action(prev_ref, &actions, rule.span)
                    && explicit_after_pairs.insert(prev_id)
                {
                    let synth_rule = RuleStmt {
                        trigger: Trigger::After(prev_ref.clone()),
                        conditions: rule.conditions.clone(),
                        choices: alloc::vec![crate::parser::WeightedChoice {
                            percent: 100,
                            outcomes: alloc::vec![pair[1].clone()],
                        }],
                        priority: rule.priority,
                        span: rule.span,
                    };
                    let entry = compile_rule(&synth_rule, &actions, &uses, &mut emitter)?;
                    entries.push(entry);
                }
            }
        }
    }

    validate_program(&entries, &emitter.code, &emitter.consts)
        .map_err(|err| Error::new(format!("compiled program failed validation: {err}")))?;

    Ok(CompiledProgram {
        kind: doc.kind,
        entries,
        code: emitter.code,
        consts: emitter.consts,
    })
}

fn resolve_action(
    ref_: &ActionRef,
    actions: &BTreeMap<&str, ActionId>,
    span: Span,
) -> Result<ActionId, Error> {
    match ref_ {
        ActionRef::Literal(id) => Ok(*id),
        ActionRef::Alias(name) => actions
            .get(name.as_str())
            .copied()
            .ok_or_else(|| Error::at(span, format!("unknown action alias '{name}'"))),
    }
}

fn resolve_extension_name(
    path: &[String],
    uses: &BTreeMap<&str, String>,
    span: Span,
) -> Result<String, Error> {
    match path {
        [ns, name] => Ok(format!("{ns}::{name}")),
        [alias] => {
            if let Some(full) = uses.get(alias.as_str()) {
                Ok(full.clone())
            } else {
                Ok(format!("mhgu::{alias}"))
            }
        }
        _ => Err(Error::at(span, "invalid extension path")),
    }
}

fn flatten_and<'a>(cond: &'a CondExpr, out: &mut Vec<&'a CondExpr>) {
    if let CondExpr::And(lhs, rhs) = cond {
        flatten_and(lhs, out);
        flatten_and(rhs, out);
    } else {
        out.push(cond);
    }
}

fn compile_rule(
    rule: &RuleStmt,
    actions: &BTreeMap<&str, ActionId>,
    uses: &BTreeMap<&str, String>,
    emitter: &mut Emitter,
) -> Result<ProgramEntry, Error> {
    let (kind, trigger) = match &rule.trigger {
        Trigger::On(a) => (
            TriggerKind::ActionRequest,
            resolve_action(a, actions, rule.span)?,
        ),
        Trigger::After(a) => (
            TriggerKind::AfterAction,
            resolve_action(a, actions, rule.span)?,
        ),
        Trigger::Think(Some((table_id, state_id))) => {
            (TriggerKind::Think, ActionId::new(*table_id, *state_id))
        }
        Trigger::Think(None) => (TriggerKind::Think, ActionId::ANY),
        Trigger::Macro(_) => unreachable!(),
    };

    let start_pc = u32::try_from(emitter.code.len())
        .map_err(|_| Error::at(rule.span, "program exceeds u32 instruction address"))?;

    let mut jumps_to_native: Vec<usize> = Vec::new();
    let mut flat_conds = Vec::new();
    for cond in &rule.conditions {
        flatten_and(cond, &mut flat_conds);
    }

    for cond in flat_conds {
        let mut reg = 0u8;
        let cond_reg = compile_cond(cond, actions, uses, rule.span, emitter, &mut reg)?;
        let jpc = emitter.code.len();
        emitter.code.push(encode_imm16(Opcode::JumpIfFalse, cond_reg, 0));
        jumps_to_native.push(jpc);
    }

    let mut reg = 0u8;

    let total_pct: u16 = rule.choices.iter().map(|c| u16::from(c.percent)).sum();
    if total_pct > 100 {
        return Err(Error::at(
            rule.span,
            format!("choice weights sum to {total_pct}%, maximum is 100%"),
        ));
    }

    if rule.choices.len() == 1 && rule.choices[0].percent == 100 {
        emit_outcome(&rule.choices[0].outcomes[0], actions, uses, rule.span, emitter, &mut reg)?;
    } else {
        let roll_reg = alloc_reg(&mut reg, rule.span)?;
        emitter
            .code
            .push(encode(Opcode::LoadField, roll_reg, FieldId::RngRoll as u8, 0));
        let mut cumulative: u32 = 0;
        let loop_base_reg = reg;
        for choice in &rule.choices {
            reg = loop_base_reg;
            cumulative += u32::from(choice.percent);
            let thresh_idx = emitter.intern_const(cumulative);
            let thresh_reg = alloc_reg(&mut reg, rule.span)?;
            emitter
                .code
                .push(encode_imm16(Opcode::LoadConst, thresh_reg, thresh_idx));
            let cmp_reg = alloc_reg(&mut reg, rule.span)?;
            emitter
                .code
                .push(encode(Opcode::CmpLtU32, cmp_reg, roll_reg, thresh_reg));
            let skip_pc = emitter.code.len();
            emitter
                .code
                .push(encode_imm16(Opcode::JumpIfFalse, cmp_reg, 0));
            emit_outcome(&choice.outcomes[0], actions, uses, rule.span, emitter, &mut reg)?;
            let target = emitter.code.len();
            patch_jump(&mut emitter.code, skip_pc, target);
        }
    }

    let native_pc = emitter.code.len();
    emitter.code.push(encode(Opcode::RetNative, 0, 0, 0));
    for jpc in jumps_to_native {
        patch_jump(&mut emitter.code, jpc, native_pc);
    }

    let len = u16::try_from(emitter.code.len() - start_pc as usize)
        .map_err(|_| Error::at(rule.span, "rule bytecode exceeds u16 length"))?;

    Ok(ProgramEntry {
        kind,
        trigger,
        priority: rule.priority,
        start_pc,
        len,
    })
}

fn compile_cond(
    cond: &CondExpr,
    actions: &BTreeMap<&str, ActionId>,
    uses: &BTreeMap<&str, String>,
    span: Span,
    emitter: &mut Emitter,
    reg: &mut u8,
) -> Result<u8, Error> {
    match cond {
        CondExpr::FieldCmp { field, op, value } => {
            if matches!(field.as_str(), "enraged" | "fatigued" | "ferocious")
                && *op == CmpOp::Eq
                && *value == 1.0
            {
                let field_id = match field.as_str() {
                    "enraged" => FieldId::Enraged,
                    "fatigued" => FieldId::Fatigued,
                    "ferocious" => FieldId::Ferocious,
                    _ => unreachable!(),
                };
                let dst = alloc_reg(reg, span)?;
                emitter
                    .code
                    .push(encode(Opcode::LoadField, dst, field_id as u8, 0));
                return Ok(dst);
            }
            let field_id = match field.as_str() {
                "hp" => {
                    if !value.is_finite() || !(0.0..=1.0).contains(value) {
                        return Err(Error::at(span, "hp threshold must be within 0%..=100%"));
                    }
                    FieldId::HealthRatio
                }
                "target_distance" => {
                    if !value.is_finite() || *value < 0.0 {
                        return Err(Error::at(span, "target_distance threshold must be >= 0"));
                    }
                    FieldId::TargetDistance
                }
                "area" => {
                    if *op != CmpOp::Eq || !is_u8_float(*value) {
                        return Err(Error::at(span, "area only supports .eq(0..=255)"));
                    }
                    FieldId::Area
                }
                "sub_kind" => {
                    if *op != CmpOp::Eq || !is_u8_float(*value) {
                        return Err(Error::at(span, "sub_kind only supports .eq(0..=255)"));
                    }
                    FieldId::SubKind
                }
                "quest_rank" => {
                    if !matches!(op, CmpOp::Eq | CmpOp::Lt | CmpOp::Ge) || !is_u8_float(*value) {
                        return Err(Error::at(span, "quest_rank supports .eq/.lt/.ge(0..=255)"));
                    }
                    FieldId::QuestRank
                }
                "target_kind" => {
                    if *op != CmpOp::Eq || !is_u8_float(*value) {
                        return Err(Error::at(span, "target_kind only supports == 0..=255"));
                    }
                    FieldId::TargetKind
                }
                "combat_mode" => {
                    if *op != CmpOp::Eq || !is_u8_float(*value) {
                        return Err(Error::at(span, "combat_mode only supports == 0..=255"));
                    }
                    FieldId::CombatMode
                }
                "emc_mode" => {
                    if *op != CmpOp::Eq || !is_u8_float(*value) {
                        return Err(Error::at(span, "emc_mode only supports == 0..=255"));
                    }
                    FieldId::EmcMode
                }
                "state" => {
                    if *op != CmpOp::Eq || !is_u8_float(*value) {
                        return Err(Error::at(span, "state only supports == 0..=255"));
                    }
                    FieldId::EmcState
                }
                "quest_map" => {
                    if *op != CmpOp::Eq || !is_u8_float(*value) {
                        return Err(Error::at(span, "quest_map only supports == 0..=255"));
                    }
                    FieldId::QuestMap
                }
                "target_angle" => {
                    if !value.is_finite() || *value < 0.0 || *value > 180.0 {
                        return Err(Error::at(span, "target_angle must be within 0..=180"));
                    }
                    FieldId::TargetAngle
                }
                "target_dy" => {
                    if !value.is_finite() || *value < 0.0 {
                        return Err(Error::at(span, "target_dy must be >= 0"));
                    }
                    FieldId::TargetDy
                }
                "ground_height" => {
                    if !value.is_finite() || *value < 0.0 {
                        return Err(Error::at(span, "ground_height must be >= 0"));
                    }
                    FieldId::SelfGroundHeight
                }
                other => return Err(Error::at(span, format!("unknown field '{other}'"))),
            };

            let lhs = alloc_reg(reg, span)?;
            emitter
                .code
                .push(encode(Opcode::LoadField, lhs, field_id as u8, 0));
            let is_u32_field = matches!(
                field_id,
                FieldId::Area
                    | FieldId::SubKind
                    | FieldId::QuestRank
                    | FieldId::TargetKind
                    | FieldId::CombatMode
                    | FieldId::EmcMode
                    | FieldId::EmcState
                    | FieldId::QuestMap
            );
            let const_bits = if is_u32_field {
                *value as u32
            } else {
                value.to_bits()
            };
            let idx = emitter.intern_const(const_bits);
            let rhs = alloc_reg(reg, span)?;
            emitter.code.push(encode_imm16(Opcode::LoadConst, rhs, idx));
            let dst = alloc_reg(reg, span)?;
            match (field_id, op) {
                (
                    FieldId::Area
                    | FieldId::SubKind
                    | FieldId::QuestRank
                    | FieldId::TargetKind
                    | FieldId::CombatMode
                    | FieldId::EmcMode
                    | FieldId::EmcState
                    | FieldId::QuestMap,
                    CmpOp::Eq,
                ) => {
                    emitter.code.push(encode(Opcode::CmpEqU32, dst, lhs, rhs));
                }
                (FieldId::QuestRank, CmpOp::Lt) => {
                    emitter.code.push(encode(Opcode::CmpLtU32, dst, lhs, rhs));
                }
                (FieldId::QuestRank, CmpOp::Ge) => {
                    let lt = alloc_reg(reg, span)?;
                    emitter.code.push(encode(Opcode::CmpLtU32, lt, lhs, rhs));
                    emitter.code.push(encode(Opcode::Not, dst, lt, 0));
                }
                (_, CmpOp::Lt) => emitter.code.push(encode(Opcode::CmpLtF32, dst, lhs, rhs)),
                (_, CmpOp::Le) => emitter.code.push(encode(Opcode::CmpLeF32, dst, lhs, rhs)),
                (_, CmpOp::Gt) => emitter.code.push(encode(Opcode::CmpGtF32, dst, lhs, rhs)),
                (_, CmpOp::Ge) => emitter.code.push(encode(Opcode::CmpGeF32, dst, lhs, rhs)),
                (_, CmpOp::Eq) => return Err(Error::at(span, "float fields do not support .eq()")),
            }
            Ok(dst)
        }
        CondExpr::FieldBetween { field, min, max } => {
            if !min.is_finite() || !max.is_finite() || *min < 0.0 || min > max {
                return Err(Error::at(span, "invalid .between(min, max) range"));
            }
            let lower = compile_cond(
                &CondExpr::FieldCmp {
                    field: field.clone(),
                    op: CmpOp::Ge,
                    value: *min,
                },
                actions,
                uses,
                span,
                emitter,
                reg,
            )?;
            let upper = compile_cond(
                &CondExpr::FieldCmp {
                    field: field.clone(),
                    op: CmpOp::Le,
                    value: *max,
                },
                actions,
                uses,
                span,
                emitter,
                reg,
            )?;
            let dst = alloc_reg(reg, span)?;
            emitter.code.push(encode(Opcode::And, dst, lower, upper));
            Ok(dst)
        }
        CondExpr::Prev(action_ref) | CondExpr::Curr(action_ref) => {
            let field = if matches!(cond, CondExpr::Prev(_)) {
                FieldId::PreviousAction
            } else {
                FieldId::CurrentAction
            };
            let action = resolve_action(action_ref, actions, span)?;
            let packed = u32::from(action.group) << 8 | u32::from(action.slot);
            let lhs = alloc_reg(reg, span)?;
            emitter
                .code
                .push(encode(Opcode::LoadField, lhs, field as u8, 0));
            let idx = emitter.intern_const(packed);
            let rhs = alloc_reg(reg, span)?;
            emitter.code.push(encode_imm16(Opcode::LoadConst, rhs, idx));
            let dst = alloc_reg(reg, span)?;
            emitter.code.push(encode(Opcode::CmpEqU32, dst, lhs, rhs));
            Ok(dst)
        }
        CondExpr::PartBroken(part) => {
            compile_bit_test(FieldId::PartBrokenMask, *part, emitter, reg, span)
        }
        CondExpr::HasTarget(slot) => {
            if *slot >= 8 {
                return Err(Error::at(span, "has_target slot must be 0..=7"));
            }
            compile_bit_test(FieldId::TargetValidMask, *slot, emitter, reg, span)
        }
        CondExpr::ActorFlag(bit) => {
            if *bit >= 32 {
                return Err(Error::at(span, "actor_flag bit must be 0..=31"));
            }
            compile_bit_test(FieldId::ActorFlags, *bit, emitter, reg, span)
        }
        CondExpr::StatusFlag(bit) => {
            if *bit >= 32 {
                return Err(Error::at(span, "status_flag bit must be 0..=31"));
            }
            compile_bit_test(FieldId::StatusFlags, *bit, emitter, reg, span)
        }
        CondExpr::Custom { path, arg } => {
            if let [bare] = path.as_slice()
                && *arg == 0
                && let Some(field_id) = match bare.as_str() {
                    "enraged" => Some(FieldId::Enraged),
                    "fatigued" => Some(FieldId::Fatigued),
                    "ferocious" => Some(FieldId::Ferocious),
                    _ => None,
                }
            {
                let dst = alloc_reg(reg, span)?;
                emitter
                    .code
                    .push(encode(Opcode::LoadField, dst, field_id as u8, 0));
                return Ok(dst);
            }
            let full = resolve_extension_name(path, uses, span)?;
            let cstr = CString::new(full)
                .map_err(|_| Error::at(span, "extension name contains NUL byte"))?;
            let id = PredicateId::from_name(&cstr);
            let arg_idx = emitter.intern_const(*arg);
            let dst = alloc_reg(reg, span)?;
            emitter
                .code
                .push(encode_imm16(Opcode::LoadConst, dst, arg_idx));
            let pred_idx = emitter.intern_const(id.0);
            emitter
                .code
                .push(encode_imm16(Opcode::CallPred, dst, pred_idx));
            Ok(dst)
        }
        CondExpr::And(lhs, rhs) => {
            let l = compile_cond(lhs, actions, uses, span, emitter, reg)?;
            let r = compile_cond(rhs, actions, uses, span, emitter, reg)?;
            let dst = alloc_reg(reg, span)?;
            emitter.code.push(encode(Opcode::And, dst, l, r));
            Ok(dst)
        }
        CondExpr::Or(lhs, rhs) => {
            let l = compile_cond(lhs, actions, uses, span, emitter, reg)?;
            let r = compile_cond(rhs, actions, uses, span, emitter, reg)?;
            let dst = alloc_reg(reg, span)?;
            emitter.code.push(encode(Opcode::Or, dst, l, r));
            Ok(dst)
        }
        CondExpr::Not(inner) => {
            let v = compile_cond(inner, actions, uses, span, emitter, reg)?;
            let dst = alloc_reg(reg, span)?;
            emitter.code.push(encode(Opcode::Not, dst, v, 0));
            Ok(dst)
        }
    }
}

fn compile_bit_test(
    field: FieldId,
    bit: u8,
    emitter: &mut Emitter,
    reg: &mut u8,
    span: Span,
) -> Result<u8, Error> {
    let lhs = alloc_reg(reg, span)?;
    emitter
        .code
        .push(encode(Opcode::LoadField, lhs, field as u8, 0));
    let idx = emitter.intern_const(u32::from(bit));
    let rhs = alloc_reg(reg, span)?;
    emitter.code.push(encode_imm16(Opcode::LoadConst, rhs, idx));
    let dst = alloc_reg(reg, span)?;
    emitter.code.push(encode(Opcode::BitTest, dst, lhs, rhs));
    Ok(dst)
}

fn emit_outcome(
    outcome: &OutcomeExpr,
    actions: &BTreeMap<&str, ActionId>,
    uses: &BTreeMap<&str, String>,
    span: Span,
    emitter: &mut Emitter,
    reg: &mut u8,
) -> Result<(), Error> {
    match outcome {
        OutcomeExpr::Replace { action, mode } => {
            let id = resolve_action(action, actions, span)?;
            emitter
                .code
                .push(encode(Opcode::RetReplace, id.group, id.slot, *mode as u8));
        }
        OutcomeExpr::Block => {
            emitter.code.push(encode(Opcode::RetBlock, 0, 0, 0));
        }
        OutcomeExpr::Goto(_)
        | OutcomeExpr::CallMacro(_)
        | OutcomeExpr::Wait
        | OutcomeExpr::Nop
        | OutcomeExpr::Native(_) => {
            emitter.code.push(encode(Opcode::RetNative, 0, 0, 0));
        }
        OutcomeExpr::Effect { path, arg } => {
            let full = resolve_extension_name(path, uses, span)?;
            let cstr = CString::new(full)
                .map_err(|_| Error::at(span, "extension name contains NUL byte"))?;
            let id = EffectId::from_name(&cstr);
            let arg_idx = emitter.intern_const(*arg);
            let dst = alloc_reg(reg, span)?;
            emitter
                .code
                .push(encode_imm16(Opcode::LoadConst, dst, arg_idx));
            let eff_idx = emitter.intern_const(id.0);
            emitter
                .code
                .push(encode_imm16(Opcode::RetEffect, dst, eff_idx));
        }
    }
    Ok(())
}

#[derive(Default)]
struct Emitter {
    code: Vec<u32>,
    consts: Vec<u32>,
}

impl Emitter {
    fn intern_const(&mut self, value: u32) -> u16 {
        if let Some(pos) = self.consts.iter().position(|&v| v == value) {
            return pos as u16;
        }
        let idx = self.consts.len() as u16;
        self.consts.push(value);
        idx
    }
}

fn alloc_reg(next: &mut u8, span: Span) -> Result<u8, Error> {
    if usize::from(*next) >= REG_COUNT {
        return Err(Error::at(span, "expression exceeds 16 virtual registers"));
    }
    let reg = *next;
    *next += 1;
    Ok(reg)
}

fn patch_jump(code: &mut [u32], jump_pc: usize, target_pc: usize) {
    let [op, dst, _, _] = code[jump_pc].to_le_bytes();
    let offset = (target_pc as isize - (jump_pc as isize + 1)) as i16;
    let [a, b] = offset.to_le_bytes();
    code[jump_pc] = u32::from_le_bytes([op, dst, a, b]);
}
