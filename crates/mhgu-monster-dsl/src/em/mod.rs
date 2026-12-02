//! Structured GU command tables. Each native script is evaluated by GU itself.
use crate::emc::{self as layout, Tables};
mod encoding;
mod reader;
mod writer;

use crate::Error;
use alloc::{string::String, vec::Vec};

/// Species ID from the EM header and the complete native rEnemyCmd image.
pub struct Program {
    pub kind: u16,
    pub image: Vec<u8>,
}

pub fn compile(source: &str) -> Result<Program, Error> {
    reader::compile(source)
}

pub fn decompile(kind: u16, image: &[u8]) -> Result<String, Error> {
    writer::decompile(kind, image, None)
}

/// Use verified species-specific result names when the source ARC identifies its class.
pub fn decompile_class(kind: u16, image: &[u8], class: &str) -> Result<String, Error> {
    writer::decompile(
        kind,
        image,
        species_queries(kind).filter(|q| q.class == class),
    )
}

mod semantics;
use semantics::*;

#[cfg(test)]
mod tests {
    use super::*;
    use crate::{emc::ImageLayout, emcasm};

    #[test]
    fn language_versions_and_species_ids_are_independent() {
        let source = "version 1; species 57; state[0] {}";
        let program = compile(source).unwrap();
        let em = decompile(program.kind, &program.image).unwrap();
        assert!(em.starts_with("version 1;\nspecies 57;\n"));
        assert_eq!(compile(&em).unwrap().kind, 57);
        let asm = emcasm::disassemble(program.kind, &program.image).unwrap();
        assert!(asm.starts_with("emcasm 1\nspecies 57\n"));
        assert_eq!(emcasm::assemble(&asm).unwrap(), (57, program.image));
        assert!(compile(&em.replace("version 1;", "em 1;")).is_err());
        assert!(compile(&em.replace("version 1;", "version 2;")).is_err());
        assert!(compile(&em.replace("species 57", "monster 57")).is_err());
        assert!(emcasm::assemble(&asm.replace("species 57", "monster 57")).is_err());
    }

    #[test]
    fn nested_native_control_flow_and_case_order() {
        let src = r#"version 1; species 12;
            actions { bite = 4:24; }
            think { state[0] { if self.query(12) == 3 {
                random { 0% => actions.bite(); 30% => attack(); 70% => run state[0]; }
            } else { if !self.enraged() { self.check_current_target(); } } } }
            fn attack() { advance 3; }
            events { flash[0] { match self.move_mode {
                MoveMode::Air => action[4:2](); MoveMode::Air => action[4:3](); else => {}
            } } }"#;
        let p = compile(src).unwrap();
        let d = ImageLayout::read(&p.image).unwrap();
        assert_eq!(
            &p.image[d.slots[0][0].clone()],
            &[
                0x6f, 0, 12, 0x6f, 1, 3, 2, 0, 2, 1, 0, 0, 4, 24, 2, 1, 30, 0x14, 0, 2, 1, 70,
                0x20, 0, 2, 255, 0x6f, 2, 0x24, 0, 0x24, 2, 0x48, 0x24, 255, 0x6f, 255, 255
            ]
        );
        let asm = emcasm::disassemble(p.kind, &p.image).unwrap();
        assert!(asm.contains("op_20 3"));
        let (kind, image) = emcasm::assemble(&asm).unwrap();
        let em = decompile(kind, &image).unwrap();
        assert!(em.contains("advance 3"));
        assert!(em.contains("if !self.enraged()"));
        assert!(em.contains("MoveMode::Air"));
        assert_eq!(compile(&em).unwrap().image, image);
        assert!(compile(&em.replace("advance 3", "run state[3]")).is_err());
    }

    #[test]
    fn state_aliases_resolve_in_declarations_and_calls() {
        let prefix = "version 1; species 1;";
        let named = "actions { patrol = 4:5; }
            think { state.entry { run state.patrol; } }
            state.patrol { actions.patrol(); }
            state { patrol = 1; entry = 0; }";
        let numeric = "state[0] { run state[1]; } state[1] { action[4:5](); }";
        let program = |src| compile(&alloc::format!("{prefix} {src}"));
        assert_eq!(
            program(named).unwrap().image,
            program(numeric).unwrap().image
        );
        for bad in [
            "state { patrol = 256; }",
            "state { a = 0; } state { a = 1; }",
            "state { a.b = 0; }",
            "think { state.missing {} }",
            "state[0] { run state.missing; }",
            "state { a = 1; } state[0] { run state.a; }",
            "state { a = 0; } state.a {} state[0] {}",
            "state { a = 0; } state.a {} fn f() { run state.a; }",
            "state { a = 0; } state.a {} events { flash { run state.a; } }",
        ] {
            assert!(program(bad).is_err(), "{bad}");
        }
    }

    #[test]
    fn random_and_area_route_shorthand_preserve_native_operands() {
        let source = "version 1; species 1; state[0] {
            random { 60% => run area_route; else => run area_route 0 7; }
            random saved_roll { 25% => run area_route 8 0; }
        }";
        let image = compile(source).unwrap().image;
        let layout = ImageLayout::read(&image).unwrap();
        assert_eq!(
            &image[layout.slots[0][0].clone()],
            &[
                2, 0, 2, 1, 60, 0x9e, 0, 0, 2, 2, 0x9e, 0, 7, 2, 255, 0x4a, 0, 0x4a, 1, 25, 0x9e,
                8, 0, 0x4a, 255, 255
            ]
        );
        let explicit = source.replace("run area_route;", "run area_route 0 0;");
        assert_eq!(compile(&explicit).unwrap().image, image);
        let text = decompile(1, &image).unwrap();
        for form in [
            "random {",
            "random saved_roll {",
            "run area_route;",
            "run area_route 0 7;",
            "run area_route 8 0;",
        ] {
            assert!(text.contains(form), "{form}");
        }
        assert_eq!(compile(&text).unwrap().image, image);
        for invalid in [
            "run area_route 0;",
            "run area_route 1 2 3;",
            "run area_route 0 256;",
        ] {
            assert!(compile(&source.replace("run area_route;", invalid)).is_err());
        }
        assert!(compile(&source.replace("random", "choose")).is_err());
    }

    #[test]
    fn phase_and_target_methods_round_trip_with_run_statements() {
        let source = r#"version 1; species 1;
            think {
                state[0] { if self.phase == 2 {
                    self.select_target(TargetSlot::Secondary, TargetFilter::Player, 0, 0);
                    run state[1];
                } }
                state[1] { attack(); self.reset_phase(); }
            }
            fn attack() { run area_route 1 2; }"#;
        let program = compile(source).unwrap();
        let layout = ImageLayout::read(&program.image).unwrap();
        assert_eq!(
            &program.image[layout.slots[0][0].clone()],
            &[0x0a, 0, 0x0a, 1, 2, 1, 1, 1, 0, 0, 0x20, 1, 0x0a, 255, 255]
        );
        assert_eq!(
            &program.image[layout.slots[0][1].clone()],
            &[0x14, 0, 0x6b, 255]
        );
        assert_eq!(
            &program.image[layout.slots[1][0].clone()],
            &[0x9e, 1, 2, 255]
        );
        let text = decompile(1, &program.image).unwrap();
        for spelling in [
            "self.phase == 2",
            "self.select_target(",
            "run state[1];",
            "func_0();",
            "run area_route 1 2;",
        ] {
            assert!(text.contains(spelling));
        }
        assert_eq!(compile(&text).unwrap().image, program.image);
        for (new, obsolete) in [
            ("self.select_target", "select_target"),
            ("self.phase", "self.ai_phase"),
            ("run state[1]", "call state[1]"),
            ("run state[1]", "run state 1"),
            ("attack()", "run macro[0]"),
        ] {
            assert!(compile(&source.replace(new, obsolete)).is_err());
        }
    }

    #[test]
    fn query_results_and_target_kinds_follow_native_operands() {
        let src = "version 1; species 1; state[0] {
            if self.query(2) == 2 {}
            match self.target_kind(TargetSlot::Secondary) {
                TargetKind::Palico => {} TargetKind::Monster => {} 253 => {}
            }
        }";
        let p = compile(src).unwrap();
        let d = ImageLayout::read(&p.image).unwrap();
        assert_eq!(
            &p.image[d.slots[0][0].clone()],
            &[
                0x6f, 0, 2, 0x6f, 1, 2, 0x6f, 255, 0x6d, 0, 1, 0x6d, 1, 2, 0x6d, 1, 3, 0x6d, 1,
                253, 0x6d, 255, 255
            ]
        );
        for (kind, class, expected) in [
            (1, "em001_00", "AreaPair::Matched"),
            (11, "em011_00", "2"),
            (1, "ems001_00", "2"),
            (1, "em001_02", "2"),
        ] {
            let out = decompile_class(kind, &p.image, class).unwrap();
            assert!(out.contains(&alloc::format!("self.query(2) == {expected}")));
            assert_eq!(compile(&out).unwrap().image, p.image);
        }
        assert!(compile(&src.replace("TargetKind::Palico", "TargetSlot::Primary")).is_err());
        assert!(compile(&src.replace("query(2)", "query(256)")).is_err());
    }

    #[test]
    fn bare_query_tests_one_and_preserves_blocks_without_a_case() {
        let src = "version 1; species 1; state[0] {
            if self.query(12) { end; }
            if !self.query(12) { end; }
            match self.query(12) { before_cases { end; } else => end; }
            if self.has_cross_area_route() { end; }
        }";
        let p = compile(src).unwrap();
        let d = ImageLayout::read(&p.image).unwrap();
        assert_eq!(
            &p.image[d.slots[0][0].clone()],
            &[
                0x6f, 0, 12, 0x6f, 1, 1, 255, 0x6f, 255, 0x6f, 0, 12, 0x6f, 1, 1, 0x6f, 2, 255,
                0x6f, 255, 0x6f, 0, 12, 255, 0x6f, 2, 255, 0x6f, 255, 0x54, 0, 255, 0x54, 255, 255
            ]
        );
        assert_eq!(
            compile(&src.replace("query(12) { end;", "query(12) == 1 { end;"))
                .unwrap()
                .image,
            p.image
        );
        let out = decompile_class(1, &p.image, "em001_00").unwrap();
        for text in [
            "if self.query(12) {",
            "if !self.query(12) {",
            "match self.query(12) {",
            "if self.has_cross_area_route() {",
        ] {
            assert!(out.contains(text));
        }
        assert_eq!(compile(&out).unwrap().image, p.image);
    }

    #[test]
    fn local_value_assignment_and_comparison_share_the_property() {
        let source = "version 1; species 1; state[0] { random {
            50% => script.local_value = 255; else => script.local_value = 0;
        } if script.local_value == 1 { end; } }";
        let image = compile(source).unwrap().image;
        let slots = ImageLayout::read(&image).unwrap().slots;
        assert_eq!(
            &image[slots[0][0].clone()],
            &[
                2, 0, 2, 1, 50, 0x64, 255, 2, 2, 0x64, 0, 2, 255, 0x65, 0, 0x65, 1, 1, 255, 0x65,
                255, 255,
            ]
        );
        let text = decompile(1, &image).unwrap();
        assert!(text.contains("50% => script.local_value = 255;"));
        assert!(text.contains("if script.local_value == 1 {"));
        assert_eq!(compile(&text).unwrap().image, image);
        for invalid in [
            "set_local_value(0)",
            "script.local_value == 0",
            "script.local_value = 256",
        ] {
            assert!(compile(&source.replace("script.local_value = 0", invalid)).is_err());
        }
        assert!(
            compile(&source.replace("if script.local_value ==", "if script.local_value ="))
                .is_err()
        );
    }

    #[test]
    fn properties_and_computations_have_distinct_syntax() {
        let src = "version 1; species 1; state[0] {
            if self.variant == 4 {
                if self.health_ratio() <= 0.4 { if self.has_cross_area_route() { end; } }
            }
        }";
        let p = compile(src).unwrap();
        let layout = ImageLayout::read(&p.image).unwrap();
        assert_eq!(
            &p.image[layout.slots[0][0].clone()],
            &[
                0x92, 0, 0x92, 1, 4, 0x5f, 0, 0x5f, 1, 40, 0x54, 0, 255, 0x54, 255, 0x5f, 255,
                0x92, 255, 255
            ]
        );
        let em = decompile(1, &p.image).unwrap();
        assert!(em.contains("if self.variant == 4") && em.contains("self.health_ratio() <= 40%"));
        assert_eq!(compile(&em).unwrap().image, p.image);
        for invalid in [
            src.replace("self.variant", "self.variant()"),
            src.replace("health_ratio()", "health_ratio"),
            src.replace("has_cross_area_route()", "has_cross_area_route"),
        ] {
            assert!(compile(&invalid).is_err());
        }
    }

    #[test]
    fn health_ratio_thresholds_preserve_all_native_bytes() {
        let native = "version 1; species 1; state[0] { if self.health_ratio() <= VALUE { end; } }";
        for byte in 0..=u8::MAX {
            let percent = alloc::format!("{byte}%");
            let ratio = alloc::format!("{}.{:02}", byte / 100, byte % 100);
            let p = compile(&native.replace("VALUE", &ratio)).unwrap();
            let slots = ImageLayout::read(&p.image).unwrap().slots;
            assert_eq!(
                &p.image[slots[0][0].clone()],
                &[0x5f, 0, 0x5f, 1, byte, 255, 0x5f, 255, 255]
            );
            let text = decompile(1, &p.image).unwrap();
            assert!(text.contains(&alloc::format!("self.health_ratio() <= {percent}")));
            assert_eq!(compile(&text).unwrap().image, p.image);
        }
        for invalid in ["40", "256%", "2.56", "0.405", "40.5%", "0.4.0"] {
            assert!(
                compile(&native.replace("VALUE", invalid)).is_err(),
                "{invalid}"
            );
        }
    }

    #[test]
    fn functions_reserve_slots_before_binding_names() {
        let source = "version 1; species 1;
            state[0] { second(); fixed(); first(); }
            fn first() { if script.previous_function == fixed { second(); return; } }
            // @slot(3) fn misleading() {}
            fn second() { fixed(); } // } fn ignored() {
            @slot(table = 1, index = 0) fn fixed() {}
            @slot(5) fn unused() {}
            events { flash[0] { first(); } }";
        let image = compile(source).unwrap().image;
        let slots = ImageLayout::read(&image).unwrap().slots;
        let functions = &slots[1];
        assert_eq!(functions.len(), 6);
        assert_eq!(
            &image[slots[0][0].clone()],
            &[0x14, 2, 0x14, 0, 0x14, 1, 255]
        );
        assert_eq!(
            &image[functions[1].clone()],
            &[0x6e, 0, 0x6e, 1, 0, 0x14, 2, 255, 0x6e, 255, 255]
        );
        assert_eq!(&image[functions[2].clone()], &[0x14, 0, 255]);
        for i in [0, 3, 4, 5] {
            assert_eq!(&image[functions[i].clone()], &[255]);
        }
        assert_eq!(&image[slots[13][0].clone()], &[0x14, 1, 255]);
        let em = decompile(1, &image).unwrap();
        assert!(em.contains("@slot(5)\nfn func_5() {}"));
        assert!(em.contains("script.previous_function == func_0"));
        assert!(em.contains("return;"));
        assert_eq!(
            compile(&em.replace("func_2", "turn_around")).unwrap().image,
            image
        );
        for invalid in [
            "fn a() {} fn a() {}",
            "@slot(7) fn a() {} @slot(7) fn b() {}",
            "@slot(256) fn a() {}",
            "@slot(table = 15, index = 0) fn a() {}",
            "fn a(x) {}",
            "fn a() { b(); }",
            "fn if() {}",
            "fn invalid.name() {}",
            "fn a() { a(1); }",
            "@slot(3) state[0] {}",
            "fn a() { if script.previous_function == missing {} }",
        ] {
            assert!(
                compile(&alloc::format!("version 1; species 1; {invalid}")).is_err(),
                "{invalid}"
            );
        }
        let mut full = String::from("version 1; species 1;");
        for i in 0..256 {
            full.push_str(&alloc::format!("fn f{i}() {{}}\n"));
        }
        assert!(compile(&full).is_ok());
        full.push_str("fn extra() {}");
        assert!(compile(&full).is_err());
    }

    #[test]
    fn repeat_and_irregular_case_layout_keep_every_marker() {
        let src = "version 1; species 1; fn retreat() {
            repeat RepeatMode::Count 2 { if self.enraged() { break; } }
            match self.move_mode {
                before_cases { nop[0x06](12, 34); }
                MoveMode::Air => {} else => {} else => advance 253;
            }
        }";
        let p = compile(src).unwrap();
        let d = ImageLayout::read(&p.image).unwrap();
        assert_eq!(
            &p.image[d.slots[1][0].clone()],
            &[
                0x31, 0, 1, 2, 0x24, 0, 0x31, 3, 0x24, 255, 0x31, 255, 0x0c, 0, 6, 12, 34, 0x0c, 1,
                1, 0x0c, 2, 0x0c, 2, 0x20, 253, 0x0c, 255, 255
            ]
        );
        let out = decompile(1, &p.image).unwrap();
        for word in [
            "repeat RepeatMode::Count 2",
            "break;",
            "before_cases",
            "advance 253;",
        ] {
            assert!(out.contains(word));
        }
        assert!(!out.contains("native("));
        assert_eq!(compile(&out).unwrap().image, p.image);
        for body in ["break;", "call_state(0);", "call_macro(0);", "advance 0;"] {
            assert!(
                compile(&alloc::format!(
                    "version 1; species 1; state[0] {{ {body} }}"
                ))
                .is_err()
            );
        }
    }

    #[test]
    fn empty_else_arms_preserve_original_encodings_until_the_slot_changes() {
        let source = "version 1; species 1;
            state[0] { random {
                60% => { random saved_roll { else => nop[0xa6]; } }
                else => { nop; nop[0x06](255, 2); }
                else => {} else => { nop; action[1:2](); }
            } }
            state[1] { match self.phase { 1 => {} 2 => {} else => nop[0xa6]; } }";
        let mut original = compile(source).unwrap().image;
        original[12] = 42; // Exercise the independent native layout template too.
        let text = decompile(1, &original).unwrap();
        let (body, metadata) = text.split_once("\nencoding {").unwrap();
        assert_eq!(body.matches("else => {}").count(), 4);
        assert_eq!(body.matches("nop;").count(), 1);
        assert!(!body.contains("nop["));
        assert!(metadata.contains("3906ff02;"));
        assert_eq!(
            compile(&text.replace("else => {}", "else => { // empty\n }"))
                .unwrap()
                .image,
            original
        );

        let edited = text.replacen("else => {}", "else => action[2:3]();", 1);
        let expected = compile(
            &source
                .replacen("else => nop[0xa6];", "else => action[2:3]();", 1)
                .replace("else => { nop; nop[0x06](255, 2); }", "else => {}"),
        )
        .unwrap();
        let edited = compile(&edited).unwrap();
        let actual_slots = ImageLayout::read(&edited.image).unwrap().slots;
        let expected_slots = ImageLayout::read(&expected.image).unwrap().slots;
        for (actual, expected_range) in actual_slots[0].iter().zip(&expected_slots[0]) {
            assert_eq!(
                edited.image[actual.clone()],
                expected.image[expected_range.clone()]
            );
        }
        assert_eq!(edited.image[12], 42);
        assert!(compile(&text.replace("3906ff02;", "000102;")).is_err());
        assert!(compile(&text.replace("3906ff02;", "06ff;")).is_err());
        let offset = metadata
            .lines()
            .find(|line| line.contains("3906ff02"))
            .unwrap()
            .trim();
        assert!(compile(&text.replace(offset, "1 3906ff02;")).is_err());
        let plain = "version 1; species 1; state[0] { random { else => {} } }";
        let p = compile(plain).unwrap();
        let slots = ImageLayout::read(&p.image).unwrap().slots;
        assert_eq!(p.image[slots[0][0].clone()], [2, 0, 2, 2, 2, 255, 255]);
        let output = decompile(1, &p.image).unwrap();
        assert!(output.contains("else => {}") && !output.contains("encoding {"));
    }

    #[test]
    fn custom_padding_and_shared_ranges_follow_edited_script() {
        let src = "version 1; species 1; state[0] { action[1:2](); } state[1] { action[1:2](); }";
        let mut image = compile(src).unwrap().image;
        let ptr = image[356..360].to_vec();
        image[372..376].copy_from_slice(&ptr);
        image[12] = 45;
        let text = decompile(1, &image).unwrap();
        assert!(text.contains("layout {"));
        assert_eq!(compile(&text).unwrap().image, image);
        let new = compile(&text.replace("action[1:2]();", "run state[0];")).unwrap();
        let dir = ImageLayout::read(&new.image).unwrap();
        assert_eq!(dir.slots[0][0], dir.slots[0][1]);
        assert_eq!(&new.image[dir.slots[0][0].clone()], &[0x20, 0, 255]);
    }

    #[test]
    fn scoped_commands_and_indexed_variables_keep_native_operands() {
        let script = "version 1; species 1; state[0] {
            self.script_vars[255] = 0;
            script.state_parameter = 255;
            script.repeat_counter = 2;
            if self.script_vars[255] == 0 { self.run_species_callback(); }
            match self.script_vars[0] { 1 => self.species_command(2, 3); 2 => self.sync_position(7); }
            if script.state_parameter == 255 { self.init_area_route(0, 1); }
        }";
        let image = compile(script).unwrap().image;
        let slots = ImageLayout::read(&image).unwrap().slots;
        assert_eq!(
            &image[slots[0][0].clone()],
            &[
                0x5a, 255, 0, 0x3c, 255, 0x60, 2, 0x5b, 0, 255, 0x5b, 1, 0, 0x4f, 0x5b, 255, 0x5b,
                0, 0, 0x5b, 1, 1, 0xa3, 2, 3, 0x5b, 1, 2, 0x2b, 7, 0x5b, 255, 0x3d, 0, 0x3d, 1,
                255, 0x94, 0, 1, 0x3d, 255, 255,
            ]
        );
        let text = decompile(1, &image).unwrap();
        for token in [
            "self.script_vars[255] = 0;",
            "if self.script_vars[255] == 0",
            "match self.script_vars[0]",
            "self.species_command(2, 3);",
            "script.repeat_counter = 2;",
        ] {
            assert!(text.contains(token), "{token}");
        }
        assert_eq!(compile(&text).unwrap().image, image);
        for (from, to) in [
            ("self.script_vars[255] = 0", "set_script_variable(255, 0)"),
            ("self.script_vars[255] = 0", "self.script_vars[256] = 0"),
            ("self.script_vars[255] == 0", "script.variable(255) == 0"),
            ("self.script_vars[0]", "self.script_vars(0)"),
            ("script.state_parameter = 255", "set_state_parameter(255)"),
            ("script.repeat_counter = 2", "set_repeat_counter(2)"),
            ("self.species_command", "species_command"),
            ("self.sync_position", "sync_position"),
        ] {
            assert!(compile(&script.replace(from, to)).is_err(), "{to}");
        }
    }

    #[test]
    fn rejects_removed_remap_syntax() {
        for clause in [
            "remap native;",
            "remap { on action[2:7] => replace(action[2:8]); }",
        ] {
            let source = alloc::format!("version 1; species 1; state[0] {{}} {clause}");
            let err = compile(&source).err().unwrap();
            assert_eq!(err.message, "unexpected top-level 'remap'");
        }
    }

    #[test]
    fn raw_commands_and_native_references_are_checked() {
        assert!(compile("version 1; species 1; state[0] { native(0x01,0); }").is_err());
        assert!(compile("version 1; species 1; state[0] { run macro[1]; }").is_err());
        assert!(
            compile(
                "version 1; species 1; state[0] { if self.target_distance_xz(1) <= 150 { end; } }"
            )
            .is_err()
        );
        assert!(compile("version 1; species 1; state[0] {} state[0] {}").is_err());
    }
}
