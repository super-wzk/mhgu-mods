//! Frontier Magnet Spike for GU 1.4.
#![no_std]

extern crate alloc;

mod battle;
mod bind;
mod combat;
mod controls;
mod flight;
mod fx;
mod magnet;
mod motion;
mod native_media;
mod peer;
mod program;
mod shock;
mod sound;

use mhgu_sdk::weapon::{
    Weapon, WeaponId,
    registry::{self, WeaponRegistry},
    style::{RegisterError, Style, hud, manual, part_motion, remote, rules, world_contact},
};

const MAGNET_SPIKE: WeaponId = WeaponId::new(16).unwrap();
const MAGNET_SPIKE_ICON: u8 = 255;

static WEAPON: Weapon = Weapon {
    id: MAGNET_SPIKE,
    ranged: false,
    icon: MAGNET_SPIKE_ICON,
};

const EQUIPMENT_MANIFEST: &core::ffi::CStr = c"nativeNX/loc/frontier/magnet_spike_equipment.bin";

static STYLE: Style = Style {
    id: 16,
    weapon: MAGNET_SPIKE.style_key(),
    encode: Some(motion::encode),
    decode: Some(motion::decode),
    independent: true,
    art_slots: 3,
    controller: Some(battle::dispatch),
    request: None,
    actions: program::ACTIONS,
    guard: Some(battle::guard_policy),
    commands: Some(run_commands),
};
unsafe extern "C" fn run_commands(actor: u32, table: u32) -> *const mhgu_sdk::weapon::style::action::command::CommandSet {
    use mhgu_sdk::weapon::style::{action, movement};
    let (group, slot) = unsafe { action::current(actor) };
    if matches!(action::custom_id(group, slot), Some(40 | 41 | 44 | 45)) {
        movement::climb_commands(table)
    } else {
        core::ptr::null()
    }
}

extern "C" fn skill_applicable(skill: u32) -> i8 {
    if matches!(skill, 172 | 173 | 265 | 302 | 306) {
        1
    } else {
        -1
    }
}

static RULES: rules::Rules = rules::Rules {
    // FZ 81813350 reads w13's 90-degree half-angle at mhfdat[0x65c].
    ground_motion: Some(motion::finish_ground_motion),
    guard_half_angle: 0x4000,
    deflection: Some(mhfz_sdk::combat::deflection),
    camera_yaw: Some(bind::camera_yaw),
    camera_lens: Some(bind::camera_lens),
    skill_applicable: Some(skill_applicable),
    ..rules::Rules::EMPTY
};

#[allow(clippy::not_unsafe_ptr_arg_deref)]
mod entry {
    use super::*;

    #[forge::entry]
    fn main() {
        registry::when_ready(register);
    }

    extern "C" fn register() {
        match register_weapon() {
            Ok(()) => {
                forge::log::prelude::info!("Magnet Spike: weapon, icon and trade offers registered")
            }
            Err(error) => forge::log::prelude::warn!("Magnet Spike registration failed: {error:?}"),
        }
    }
}

fn register_weapon() -> Result<(), RegisterError> {
    let registry = WeaponRegistry::current().ok_or(RegisterError::Invalid)?;
    registry.register_icon(MAGNET_SPIKE_ICON, c"GUI\\frontier_magnet_spike\\icon")?;
    registry.register(
        &WEAPON,
        &STYLE,
        c"磁斩锤",
        c"极之型磁斩锤",
        c"磁斩锤专属极之型。",
    )?;
    mhfz_sdk::equipment::register_manifest(
        EQUIPMENT_MANIFEST,
        WEAPON.id,
        cr"arc\frontier\magnet_spike",
        &registry,
    )?;
    if !unsafe { mhgu_sdk::weapon::style::preload::bind(STYLE.id, motion::preload) } {
        return Err(RegisterError::Invalid);
    }
    if !part_motion::bind(STYLE.id, &motion::PARTS)
        || !rules::bind(STYLE.id, &RULES)
        || !mhgu_sdk::weapon::style::action::hitstop::bind(STYLE.id, combat::hitstop)
        || !mhgu_sdk::weapon::style::input::bind_filter(STYLE.id, controls::poll)
        || !unsafe { remote::bind_playback(STYLE.id, &peer::PLAYBACK) }
        || !remote::bind_position_state(STYLE.id, &peer::POSITION)
        || !remote::bind_position_events(STYLE.id, magnet::network::receive)
        || !remote::bind_target_events(STYLE.id, magnet::network::receive_target)
        || !fx::bind(STYLE.id)
        || !shock::bind()
        || !bind::bind()
        || !hud::bind_meter(STYLE.id, magnet::meter)
        || !world_contact::bind_attack(STYLE.id, battle::evade_contact)
        || !world_contact::bind_hurt(STYLE.id, magnet::update)
        || !mhgu_sdk::weapon::style::action::melee::bind_strike_contact(
            STYLE.id,
            magnet::strike_contact,
        )
        || !manual::bind(STYLE.id, include_str!("manual.txt"))
    {
        return Err(RegisterError::Invalid);
    }
    mhfz_sdk::effects::model::install();
    Ok(())
}
