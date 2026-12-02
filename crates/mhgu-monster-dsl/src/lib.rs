#![no_std]

extern crate alloc;

pub mod em;
pub mod emc;
pub mod emcasm;
mod error;

pub use error::Error;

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

/// Resolve an event name in `events { ... }` to `(table_id, state_id)`.
pub fn event_entry_id(name: &str) -> Option<(u8, u8)> {
    if name == "reaggro" {
        Some((5, 1))
    } else {
        event_table_id(name).map(|id| (id, 0))
    }
}
