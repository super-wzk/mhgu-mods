//! GU 1.4 script vocabulary. Native field offsets are documented in the opcode catalog.
pub(super) const SELECTORS: &[(u8, &str)] = &[
    (0x05, "area.transfer"),
    (0x07, "self.area"),
    (0x08, "self.behavior_mode"),
    (0x09, "self.behavior_submode"),
    (0x0a, "self.phase"),
    (0x0b, "self.distance_band"),
    (0x0c, "self.move_mode"),
    (0x0e, "self.has_area_record"),
    (0x11, "self.has_target_slot"),
    (0x13, "area.record_counter"),
    (0x15, "area.movement_mode"),
    (0x16, "self.target_distance_3d"),
    (0x17, "self.saved_point_distance_3d"),
    (0x18, "self.area_point_distance_xz"),
    (0x1c, "self.fatigued"),
    (0x1d, "self.target_angle_test"),
    (0x1f, "self.area_timer_expired"),
    (0x21, "self.has_positive_status_timer"),
    (0x22, "script.sequence"),
    (0x24, "self.enraged"),
    (0x25, "area.record_matches_current"),
    (0x27, "area.has_record_target"),
    (0x29, "quest.map"),
    (0x2a, "self.stage"),
    (0x2e, "self.target_angle_sign_clear"),
    (0x32, "area.inside_subregion"),
    (0x33, "self.target_pitch"),
    (0x34, "self.elapsed_time_at_least"),
    (0x35, "self.low_hp"),
    (0x38, "self.timer_reached_limit"),
    (0x3a, "self.terrain_route_check"),
    (0x3d, "script.state_parameter"),
    (0x3f, "self.has_area_change_request"),
    (0x40, "self.area_route_type"),
    (0x41, "self.part_status_threshold"),
    (0x43, "self.environment_check"),
    (0x49, "self.next_area"),
    (0x4a, "script.saved_weighted_roll"),
    (0x4b, "self.target_check"),
    (0x4c, "self.target_ray_clear"),
    (0x4e, "self.has_pending_behavior"),
    (0x54, "self.has_cross_area_route"),
    (0x56, "self.destination_area"),
    (0x57, "self.distance_band_xz"),
    (0x58, "self.target_distance_xz"),
    (0x5b, "self.script_vars"),
    (0x5c, "self.saved_point_distance_xz"),
    (0x5e, "self.at_next_area"),
    (0x5f, "self.health_ratio"),
    (0x61, "self.has_area_transition"),
    (0x65, "script.local_value"),
    (0x67, "self.area_status_check"),
    (0x6a, "quest.emc_value"),
    (0x6c, "self.target_yaw_in_sector"),
    (0x6d, "self.target_kind"),
    (0x6e, "script.previous_function"),
    (0x6f, "self.query"),
    (0x70, "self.above_target"),
    (0x71, "self.target_terrain_ray"),
    (0x72, "self.monster_status"),
    (0x73, "self.target_height_difference"),
    (0x74, "self.target_ground_height_difference"),
    (0x75, "self.actor_flag_mask"),
    (0x76, "self.status_flag_mask"),
    (0x77, "self.distance_band_3d_profile"),
    (0x78, "self.distance_band_xz_profile"),
    (0x79, "self.behavior_flags"),
    (0x7a, "self.ground_height"),
    (0x7b, "self.secondary_target_valid"),
    (0x7c, "self.status_distance_threshold"),
    (0x7d, "self.target_yaw_within"),
    (0x7e, "self.part_status"),
    (0x82, "self.target_ground_clearance"),
    (0x84, "self.ground_path_clear"),
    (0x85, "self.exhaust_recovery"),
    (0x86, "self.target_counter_clear"),
    (0x87, "self.target_in_area_on_ground"),
    (0x89, "self.status_timer_test"),
    (0x8a, "self.in_area_zero"),
    (0x8e, "quest.global_flag"),
    (0x8f, "self.ground_height_margin"),
    (0x90, "self.target_player_status"),
    (0x91, "self.sub_kind"),
    (0x92, "self.variant"),
    (0x93, "area.has_other_active_monster"),
    (0x98, "quest.special_level"),
    (0x9c, "self.phase_route_check"),
];

pub(super) const COMMANDS: &[(u8, &str)] = &[
    (0x01, "self.select_target"),
    (0x0f, "self.approach_target_point"),
    (0x19, "self.run_area_movement"),
    (0x1a, "self.save_position"),
    (0x1b, "self.configure_target"),
    (0x2b, "self.sync_position"),
    (0x2c, "self.set_rotation"),
    (0x30, "self.init_movement_distance"),
    (0x48, "self.check_current_target"),
    (0x4f, "self.run_species_callback"),
    (0x55, "self.set_primary_target_id"),
    (0x6b, "self.reset_phase"),
    (0x7f, "self.update_target_mask"),
    (0x81, "self.configure_target_route"),
    (0x94, "self.init_area_route"),
    (0x95, "self.enter_area_route"),
    (0x96, "self.update_area_route"),
    (0x97, "self.finish_area_route"),
    (0x99, "self.set_area_target_position"),
    (0x9a, "self.build_area_route"),
    (0xa0, "self.apply_area_position"),
    (0xa3, "self.species_command"),
];

// The public IDs are the GU script operations. They do not depend on actor
// layout. Keep unresolved operations distinct from species virtual queries.
pub(super) const SCRIPT_CONDITIONS: &[u8] = &[
    0x12, 0x23, 0x26, 0x28, 0x3e, 0x42, 0x44, 0x45, 0x47, 0x50, 0x51, 0x52, 0x53, 0x59, 0x63, 0x66,
    0x68, 0x83, 0x8b, 0x9b, 0x9d, 0xa2,
];
pub(super) const DISABLED_BLOCKS: &[u8] = &[0x3b, 0x69, 0x80, 0x8c];
pub(super) const SCRIPT_COMMANDS: &[u8] = &[0x04, 0x1e, 0x37, 0x5d, 0x88];

/// Direct script values use property syntax. All other named selectors are calls.
pub(super) fn is_property(op: u8) -> bool {
    matches!(
        op,
        0x07 | 0x08
            | 0x09
            | 0x0a
            | 0x0c
            | 0x15
            | 0x29
            | 0x2a
            | 0x3d
            | 0x40
            | 0x49
            | 0x56
            | 0x65
            | 0x6e
            | 0x91
            | 0x92
    )
}

// Short opcodes with no side effects in the Switch jump table. Keep the
// encoding and its ignored operands since several NOPs have identical widths.
pub(super) const NOPS: &[u8] = &[
    0x03, 0x06, 0x2d, 0x36, 0x39, 0x46, 0x4d, 0x8d, 0x9f, 0xa4, 0xa5, 0xa6,
];

pub(super) const CONTROLS: &[(u8, &str)] = &[
    (0x0d, "dispatch_state"),
    (0x10, "finish_script"),
    (0x2f, "exit_script"),
    (0xa1, "dispatch_area_macro"),
];

pub(super) fn distance_units(op: u8) -> bool {
    matches!(
        op,
        0x16 | 0x17 | 0x18 | 0x58 | 0x5c | 0x73 | 0x74 | 0x7a | 0x7c | 0x82
    )
}

pub(super) fn comparison(op: u8) -> Option<&'static str> {
    match op {
        0x07 | 0x08 | 0x09 | 0x0a | 0x0c | 0x23 | 0x26 | 0x29 | 0x2a | 0x3d | 0x3e | 0x40
        | 0x47 | 0x49 | 0x51 | 0x56 | 0x5b | 0x63 | 0x65 | 0x6d | 0x6e | 0x6f | 0x91 | 0x92
        | 0x9d => Some("=="),
        0x6a => Some(">="),
        0x0b | 0x57 | 0x77 | 0x78 | 0x5f | 0x98 => Some("<="),
        _ if distance_units(op) => Some("<="),
        _ => None,
    }
}

#[derive(Clone, Copy)]
pub(super) struct Enum {
    pub name: &'static str,
    pub values: &'static [(u8, &'static str)],
}
const MOVE: Enum = Enum {
    name: "MoveMode",
    values: &[
        (0, "Ground"),
        (1, "Air"),
        (2, "Float"),
        (3, "Hover"),
        (4, "Submerged"),
        (5, "Wall"),
        (6, "Ceiling"),
    ],
};
const TARGET: Enum = Enum {
    name: "TargetKind",
    values: &[(0, "None"), (1, "Player"), (2, "Palico"), (3, "Monster")],
};
const SLOT: Enum = Enum {
    name: "TargetSlot",
    values: &[(0, "Primary"), (1, "Secondary")],
};
const BAND: Enum = Enum {
    name: "DistanceBand",
    values: &[(0, "First"), (1, "Second"), (2, "Third"), (3, "Fourth")],
};
pub(super) const REPEAT: Enum = Enum {
    name: "RepeatMode",
    values: &[(0, "Forever"), (1, "Count"), (2, "CounterLimit")],
};
// 87F6C takes (target slot, test, parameter). Name only cases whose operands
// and outcome are established. Other selectors keep their original number.
const TARGET_FILTER: Enum = Enum {
    name: "TargetFilter",
    values: &[
        (0, "PlayerOrPalico"),
        (1, "Player"),
        (2, "Palico"),
        (3, "Monster"),
        (4, "AnyActor"),
    ],
};
const TARGET_TEST: Enum = Enum {
    name: "TargetTest",
    values: &[(18, "SameArea")],
};

pub(super) fn case_enum(start: &[u8], query: Option<SpeciesQueries>) -> Option<Enum> {
    match start[0] {
        0x6f => query?
            .results
            .iter()
            .find(|(selector, _)| *selector == start[2])
            .map(|(_, domain)| *domain),
        0x0c | 0x47 => Some(MOVE),
        0x6d => Some(TARGET),
        0x0b | 0x57 | 0x77 | 0x78 => Some(BAND),
        _ => None,
    }
}

// Only the exact stock class establishes the implementation of virtual slot
// 133. Loose EMC and other variants can share a kind ID with different classes.
#[derive(Clone, Copy)]
pub(super) struct SpeciesQueries {
    pub class: &'static str,
    results: &'static [(u8, Enum)],
}

const BOOL: Enum = Enum {
    name: "bool",
    values: &[(0, "false"), (1, "true")],
};
const AREA_PAIR: Enum = Enum {
    name: "AreaPair",
    values: &[(0, "Other"), (2, "Matched")],
};

pub(super) fn species_queries(kind: u16) -> Option<SpeciesQueries> {
    match kind {
        1 => Some(SpeciesQueries {
            class: "em001_00",
            results: &[(2, AREA_PAIR), (10, BOOL), (12, BOOL)],
        }),
        11 => Some(SpeciesQueries {
            class: "em011_00",
            results: &[(0, BOOL), (1, BOOL), (2, BOOL)],
        }),
        _ => None,
    }
}
pub(super) fn operand_enum(op: u8, index: usize) -> Option<Enum> {
    match (op, index) {
        (0x4b, 1) => Some(TARGET_TEST),
        (0x01 | 0x1b, 0) => Some(SLOT),
        (0x01 | 0x1b, 1) => Some(TARGET_FILTER),
        (
            0x0b | 0x11 | 0x16 | 0x1d | 0x2e | 0x33 | 0x4b | 0x4c | 0x57 | 0x58 | 0x6c | 0x6d
            | 0x70 | 0x71 | 0x73 | 0x74 | 0x77 | 0x78 | 0x7d | 0x82,
            0,
        ) => Some(SLOT),
        _ => None,
    }
}
