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
    Element, EquipmentId, EquipmentLevel, EquipmentModel, Weapon, WeaponEquipment, WeaponId,
    registry::{self, WeaponRegistry},
    style::{RegisterError, Style, hud, manual, part_motion, remote, rules, world_contact},
    trade::{self, Material, Recipe},
};

const MAGNET_SPIKE: WeaponId = WeaponId::new(16).unwrap();
const MAGNET_SPIKE_ICON: u8 = 255;

static WEAPON: Weapon = Weapon {
    id: MAGNET_SPIKE,
    ranged: false,
    icon: MAGNET_SPIKE_ICON,
};

const TRIAL_SPIKE: WeaponEquipment = WeaponEquipment {
    id: EquipmentId::new(0x1001).unwrap(),
    weapon: MAGNET_SPIKE,
    rarity: 1,
    elements: [Element::NONE; 2],
    special_skill: 0,
    sound_material: 0,
    sound_request: 0,
};
const PHANTOM: WeaponEquipment = WeaponEquipment {
    id: EquipmentId::new(0x1002).unwrap(),
    rarity: 9,
    ..TRIAL_SPIKE
};

const fn level(
    attack: i16,
    sharpness_type: u8,
    sharpness_level: u8,
    slots: u8,
) -> EquipmentLevel {
    EquipmentLevel {
        attack,
        sharpness_type,
        sharpness_level,
        slots,
        defense: 0,
        affinity: 0,
        element_values: [0; 2],
    }
}

static TRIAL_LEVELS: [EquipmentLevel; 8] = [
    level(100, 12, 0, 0),
    level(110, 17, 5, 0),
    level(140, 13, 7, 1),
    level(170, 16, 9, 1),
    level(210, 18, 9, 1),
    level(240, 68, 9, 2),
    level(270, 14, 10, 2),
    level(300, 129, 10, 3),
];
// Original raw 520:450 (mhfdat rows 16881 and 16975). Translate tower
// customization to GU's three slots and a short purple bar with Sharpness +2.
static PHANTOM_LEVELS: [EquipmentLevel; 3] = [
    level(300, 68, 9, 3),
    level(320, 68, 10, 3),
    level(335, 68, 10, 3),
];

const POTION_RECIPE: Recipe = Recipe {
    zenny: 0,
    materials: [
        Material {
            item: 9,
            quantity: 1,
        },
        Material::EMPTY,
        Material::EMPTY,
        Material::EMPTY,
    ],
};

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
    registry.register_equipment(
        &TRIAL_SPIKE,
        &TRIAL_LEVELS,
        c"试作型磁斩锤－α",
        c"运用西方流传的技术打造的第一把磁斩锤。能够操纵磁力的全新力量。",
        Some(EquipmentModel {
            archive: cr"arc\frontier\magnet_spike",
            model: cr"weapon\frontier\magnet_spike\wk400",
        }),
    )?;
    registry.register_equipment(
        &PHANTOM,
        &PHANTOM_LEVELS,
        c"幻影神威",
        c"运用在天廊发现的未知技术制成的武器。扩展性出色。≪天廊武器≫",
        Some(EquipmentModel {
            archive: c"arc\\frontier\\magnet_spike",
            model: c"weapon\\frontier\\magnet_spike\\wk451",
        }),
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
    // Use GU w07 series 1, levels 4–11 for the shop badges and sale prices.
    for level in 0..TRIAL_LEVELS.len() {
        trade::register_native_level(TRIAL_SPIKE.id, level as u16, mhgu_sdk::weapon::WeaponKind::from_gu(7).unwrap(), 1, level as u8 + 4)?;
    }
    trade::register_purchase(TRIAL_SPIKE.id, 100)?;
    trade::register_recipe(TRIAL_SPIKE.id, POTION_RECIPE)?;
    for level in 0..TRIAL_LEVELS.len() - 1 {
        trade::register_upgrade(TRIAL_SPIKE.id, level as u16, POTION_RECIPE)?;
    }
    // GU Meldspar Ore, Purecrystal and Dragonbone Artifact.
    let materials = |zenny, ore, crystal, bone| Recipe {
        zenny,
        materials: [
            Material { item: 331, quantity: ore },
            Material { item: 333, quantity: crystal },
            Material { item: 428, quantity: bone },
            Material::EMPTY,
        ],
    };
    trade::register_recipe(PHANTOM.id, materials(30000, 5, 1, 1))?;
    trade::register_upgrade(PHANTOM.id, 0, materials(45000, 8, 2, 2))?;
    trade::register_upgrade(PHANTOM.id, 1, materials(60000, 10, 3, 3))?;
    for (index, price) in [15000, 22500, 30000].into_iter().enumerate() {
        trade::register_sale_price(PHANTOM.id, index as u16, price)?;
    }
    Ok(())
}
