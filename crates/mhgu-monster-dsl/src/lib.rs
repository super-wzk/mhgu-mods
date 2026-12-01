#![no_std]

extern crate alloc;

pub mod compile;
pub mod decompile;
pub mod emc_compile;
pub mod lexer;
pub mod mbhb;
pub mod parser;

use alloc::{collections::BTreeMap, format, vec::Vec};

pub use compile::{CompiledProgram, compile, compile_document};
pub use decompile::decompile;
pub use emc_compile::{CompiledEmcScript, compile_emc_scripts};
pub use lexer::Error;
pub use mbhb::{decode_mbhb, encode_mbhb};
pub use parser::{Document, parse};

/// Semantic event name for EMC tables `2..=20` (Monster Hunter community conventions).
pub const fn event_table_name(table_id: u8) -> Option<&'static str> {
    match table_id {
        2 => Some("area_change"),
        3 => Some("notice"),
        4 => Some("alert"),
        5 => Some("aggro"),
        6 => Some("eat"),
        7 => Some("phase_step"),
        8 => Some("status_timer"),
        9 => Some("enrage_phase3"),
        10 => Some("terrain_route"),
        11 => Some("retreat"),
        12 => Some("fallback"),
        13 => Some("flash"),
        14 => Some("group16"),
        15 => Some("reserved15"),
        16 => Some("special_mode"),
        17 => Some("exhaust_eat"),
        18 => Some("waypoint_route"),
        19 => Some("exhaust_end"),
        20 => Some("zone_reset"),
        _ => None,
    }
}

/// Resolve an event name in `events { ... }` to its EMC table ID (`2..=20`).
pub fn event_table_id(name: &str) -> Option<u8> {
    (2..=20u8).find(|&id| event_table_name(id) == Some(name))
}

/// Semantic event name for specific `(table_id, state_id)` entries (e.g. `tbl5[1]` -> `reaggro`).
pub const fn event_entry_name(table_id: u8, state_id: u8) -> Option<&'static str> {
    match (table_id, state_id) {
        (5, 1) => Some("reaggro"),
        (_, 0) => event_table_name(table_id),
        _ => None,
    }
}

/// Resolve an event name in `events { ... }` to `(table_id, state_id)`.
pub fn event_entry_id(name: &str) -> Option<(u8, u8)> {
    if name == "reaggro" {
        Some((5, 1))
    } else {
        event_table_id(name).map(|id| (id, 0))
    }
}

pub fn compile_emc(source: &str) -> Result<Vec<CompiledEmcScript>, Error> {
    let doc = parse(source)?;
    let mut actions = BTreeMap::new();
    for decl in &doc.actions {
        actions.insert(decl.name.as_str(), decl.action);
    }
    let mut uses = BTreeMap::new();
    for decl in &doc.uses {
        uses.insert(decl.alias.as_str(), format!("{}::{}", decl.namespace, decl.name));
    }
    compile_emc_scripts(&doc, &actions, &uses)
}

#[cfg(test)]
mod tests {
    use super::*;
    use alloc::vec;
    use mhgu_sdk::monster::{
        ActionDecision, ActionId, TransitionMode,
        policy::{EffectId, PredicateId, RuleEvalState},
        program::{TriggerKind, VmContext, VmOutcome, execute_entry},
    };

    #[test]
    fn compiles_and_executes_block_dsl() {
        let source = r#"
            mbh 1;
            monster 1;

            actions {
                roar      = 0:3;
                tail_whip = 1:12;
                backflip  = 2:4;
                charge    = 1:7;
            }

            use frenzy::is_apex;

            remap {
                on actions.roar => {
                    if self.target_distance() > 600 {
                        block;
                    }
                }
                on actions.roar priority 10 => {
                    if self.hp < 35% && self.area == 5 {
                        force(actions.backflip);
                    }
                }
            }

            after {
                actions.charge => {
                    if is_apex(1) && self.target_distance().between(0, 450) {
                        fx::spawn_nova(42);
                    }
                }
            }
        "#;

        let program = compile(source).unwrap();
        assert_eq!(program.kind.get(), 1);
        assert_eq!(program.entries.len(), 3);

        let apex_id = PredicateId::from_name(c"frenzy::is_apex");
        let nova_id = EffectId::from_name(c"fx::spawn_nova");

        let ctx = VmContext {
            eval: RuleEvalState {
                area: 5,
                previous_action: ActionId::new(1, 7),
                health_ratio: 0.25,
                target_distance: Some(700.0),
                ..RuleEvalState::default()
            },
            current_action: ActionId::new(0, 3),
            rng_roll: 0,
        };

        assert_eq!(
            execute_entry(program.entries[0], &program.code, &program.consts, &ctx, |_, _| false),
            VmOutcome::Block
        );

        assert_eq!(
            execute_entry(program.entries[1], &program.code, &program.consts, &ctx, |_, _| false),
            VmOutcome::Replace {
                action: ActionId::new(2, 4),
                mode: TransitionMode::Force,
            }
        );

        let close_ctx = VmContext {
            eval: RuleEvalState {
                target_distance: Some(300.0),
                ..ctx.eval
            },
            ..ctx
        };
        let outcome = execute_entry(
            program.entries[2],
            &program.code,
            &program.consts,
            &close_ctx,
            |id, arg| id == apex_id && arg == 1,
        );
        assert_eq!(
            outcome.into_decision(|id, arg| {
                assert_eq!(id, nova_id);
                assert_eq!(arg, 42);
                ActionDecision::Block
            }),
            ActionDecision::Block
        );
    }

    #[test]
    fn round_trips_compiled_program_through_decompiler() {
        let source = r#"
            mbh 1;
            monster 1;
            remap {
                on action[0:3] priority 10 => {
                    if self.hp < 35% && self.area == 5 {
                        force(action[2:4]);
                    }
                }
            }
        "#;
        let compiled = compile(source).unwrap();
        assert_eq!(compiled.entries[0].kind, TriggerKind::ActionRequest);

        let regenerated = decompile(
            compiled.kind,
            &compiled.entries,
            &compiled.code,
            &compiled.consts,
        )
        .unwrap();
        let recompiled = compile(&regenerated).unwrap();
        assert_eq!(recompiled.entries.len(), 1);

        let ctx = VmContext {
            eval: RuleEvalState {
                area: 5,
                health_ratio: 0.2,
                ..RuleEvalState::default()
            },
            current_action: ActionId::new(0, 3),
            rng_roll: 0,
        };
        assert_eq!(
            execute_entry(
                recompiled.entries[0],
                &recompiled.code,
                &recompiled.consts,
                &ctx,
                |_, _| false
            ),
            VmOutcome::Replace {
                action: ActionId::new(2, 4),
                mode: TransitionMode::Force,
            }
        );
    }

    #[test]
    fn compiles_native_monster_state_fields_and_choose_blocks() {
        let source = r#"
            mbh 1;
            monster 21;
            remap {
                on action[7:5] => if self.enraged && !self.fatigued && self.sub_kind == 2 {
                    action[7:59]();
                }
            }
            think {
                if quest.rank >= 5 && quest.map != 3 {
                    choose {
                        25% => action[2:1]();
                        75% => action[5:1]();
                    }
                }
            }
        "#;
        let compiled = compile(source).unwrap();
        assert_eq!(compiled.entries.len(), 2);
        let ctx = VmContext {
            eval: RuleEvalState {
                sub_kind: 2,
                enraged: true,
                fatigued: false,
                ..RuleEvalState::default()
            },
            current_action: ActionId::new(7, 5),
            rng_roll: 0,
        };
        assert_eq!(
            execute_entry(compiled.entries[0], &compiled.code, &compiled.consts, &ctx, |_, _| false),
            VmOutcome::Replace {
                action: ActionId::new(7, 59),
                mode: TransitionMode::Normal,
            }
        );
    }

    #[test]
    fn compiles_and_executes_extended_emc_vm_fields() {
        let source = r#"
            mbh 1;
            monster 1;
            think {
                if self.has_target()
                    && self.target_angle() > 45
                    && self.combat_mode == 3
                    && self.target_kind == 1
                    && self.emc_mode == 1
                    && self.target_dy() <= 200
                    && self.ground_height() <= 100
                    && self.actor_flag(6)
                    && self.status_flag(2)
                {
                    action[4:4]();
                }
            }
        "#;
        let compiled = compile(source).unwrap();
        let ctx = VmContext {
            eval: RuleEvalState {
                target_valid_mask: 0b0000_0001,
                target_angle: 90.0,
                combat_mode: 3,
                target_kind: 1,
                emc_mode: 1,
                target_dy: 120.0,
                self_ground_h: 50.0,
                actor_flags: 1 << 6,
                status_flags: 1 << 2,
                ..RuleEvalState::default()
            },
            current_action: ActionId::new(0, 0),
            rng_roll: 0,
        };
        assert_eq!(
            execute_entry(compiled.entries[0], &compiled.code, &compiled.consts, &ctx, |_, _| false),
            VmOutcome::Replace {
                action: ActionId::new(4, 4),
                mode: TransitionMode::Normal,
            }
        );
    }

    #[test]
    fn compiles_and_matches_think_states() {
        let source = r#"
            mbh 1;
            monster 1;
            think {
                state[0] => action[1:1]();
                state[4] => {
                    action[4:4]();
                }
                action[2:2]();
            }
            events {
                flash => action[1:24]();
            }
        "#;
        let compiled = compile(source).unwrap();
        assert_eq!(compiled.entries.len(), 4);
        assert!(compiled.entries[0].matches_think(0, 0));
        assert!(!compiled.entries[0].matches_think(0, 4));
        assert!(compiled.entries[1].matches_think(0, 4));
        assert!(!compiled.entries[1].matches_think(0, 0));
        assert!(compiled.entries[2].matches_think(0, 0));
        assert!(compiled.entries[2].matches_think(13, 4));
        assert!(compiled.entries[3].matches_think(13, 0));
        assert!(!compiled.entries[3].matches_think(0, 0));
    }

    #[test]
    fn compiles_native_emc_with_extension_opcodes() {
        use mhgu_sdk::monster::emc::{EXT_EFFECT_OP, EXT_PRED_OP, insn_len};

        let source = r#"
            mbh 1;
            monster 1;
            use frenzy::is_apex;
            think {
                state[4] => {
                    if self.enraged && is_apex(1) {
                        choose {
                            60% => action[4:4]();
                            40% => action[7:48]();
                        }
                    }
                    fx::spawn_nova(42);
                    goto(state[6]);
                }
            }
            macro 10 {
                action[2:2]();
                wait();
                native(0x94, 0x00, 0x00);
            }
        "#;
        let scripts = compile_emc(source).unwrap();
        assert_eq!(scripts.len(), 2);
        let s4 = &scripts[0];
        assert_eq!((s4.table, s4.index), (0, 4));
        // Walk entire byte stream with insn_len to verify 100% alignment
        let mut i = 0;
        let mut saw_pred = false;
        let mut saw_eff = false;
        while i < s4.bytes.len() {
            if s4.bytes[i] == EXT_PRED_OP {
                saw_pred = true;
            }
            if s4.bytes[i] == EXT_EFFECT_OP {
                saw_eff = true;
            }
            let len = insn_len(&s4.bytes, i).unwrap();
            i += len;
        }
        assert_eq!(i, s4.bytes.len());
        assert!(saw_pred);
        assert!(saw_eff);

        let m10 = &scripts[1];
        assert_eq!((m10.table, m10.index), (1, 10));
        assert_eq!(m10.bytes, vec![0x00, 0x02, 0x02, 0x48, 0x94, 0x00, 0x00, 0xFF]);
    }

    #[test]
    fn round_trips_compiled_program_through_mbhb() {
        let source = r#"
            mbh 1;
            monster 1;
            think {
                state[4] => {
                    if self.target_distance() > 600 && quest.map != 2 {
                        choose {
                            60% => action[4:4]();
                            40% => nop;
                        }
                    }
                }
            }
        "#;
        let compiled = compile(source).unwrap();
        let bytes = encode_mbhb(&compiled);
        let decoded = decode_mbhb(&bytes).unwrap();
        assert_eq!(decoded, compiled);
    }

    #[test]
    fn compiles_match_enums_and_choose_sequences() {
        let source = r#"
            mbh 1;
            monster 1;
            think {
                state[2] => {
                    match self.combat_mode {
                        CombatMode::Combat => {
                            if quest.rank >= QuestRank::G && self.target_kind == TargetKind::Player {
                                choose {
                                    50% => action[2:2]();
                                    50% => { action[1:7](); action[2:6](); action[7:1](); }
                                }
                            }
                        }
                        else => action[1:1]();
                    }
                }
            }
        "#;
        let compiled = compile(source).unwrap();
        assert!(compiled.entries.iter().any(|e| e.kind == TriggerKind::AfterAction && e.trigger == ActionId::new(1, 7)));
        assert!(compiled.entries.iter().any(|e| e.kind == TriggerKind::AfterAction && e.trigger == ActionId::new(2, 6)));

        let scripts = compile_emc(source).unwrap();
        assert_eq!(scripts.len(), 1);
    }
}
