//! 褪色者。武器类型提供 GU 控制器，Classic 词条或 Newtype 特性选择动作集。
#![no_std]

extern crate alloc;

mod armament;
mod ash;
mod battle;
mod bleed;
mod controls;
mod equipment;
mod infusion;
mod media;
mod motion;
mod moveset;
mod newtype;
mod rivers;
mod ruins;
mod shock;
mod starscourge;
mod sweep;
mod terrain;

use mhgu_sdk::{
    archive,
    combat::hit,
    hunter::party,
    weapon::{
        Weapon, WeaponId,
        controller::{ControllerGroup, HunterController},
        customization,
        registry::{self, WeaponRegistry},
        style::{RegisterError, Style, manual, part_motion, preload, remote, rules},
    },
};

const TYPE: WeaponId = WeaponId::new(100).unwrap();
const STYLE_ID: u32 = 100;
const ICON: u8 = 252;
static GROUP: ControllerGroup = ControllerGroup::new(u32::from_le_bytes(*b"ELDR"), 0);

static CONTROLS: HunterController = HunterController {
    filter_input: Some(battle::filter),
    suspend: Some(battle::suspend),
    ..HunterController::new(&GROUP, STYLE_ID, battle::update, battle::exit)
};

extern "C" fn skill_applicable(skill: u32) -> i8 {
    match skill {
        // Status Atk +2 / +1 / -1, Critical Status, and compound Status+2 skills.
        78 | 79 | 80 | 148 | 270 | 288 => 1,
        _ => -1,
    }
}

extern "C" fn begin_hunt() {
    shock::begin_hunt();
    bleed::reset();
}

static RULES: rules::Rules = rules::Rules {
    ground_motion: Some(motion::ground_motion),
    guard_half_angle: 0x4000,
    skill_applicable: Some(skill_applicable),
    ..rules::Rules::EMPTY
};

static STYLE: Style = Style {
    id: STYLE_ID,
    weapon: TYPE.style_key(),
    independent: true,
    art_slots: 3,
    encode: Some(motion::encode),
    decode: Some(motion::decode),
    controls: Some(&CONTROLS),
    request: None,
    actions: equipment::ACTIONS,
    guard: Some(battle::guard),
    commands: None,
};

#[allow(clippy::not_unsafe_ptr_arg_deref)]
mod entry {
    #[forge::entry]
    fn main() {
        super::registry::when_ready(register);
        mhgu_utilities_api::damage_numbers::when_ready(super::bleed::register_damage_style);
    }

    extern "C" fn register() {
        if let Err(error) = super::register() {
            forge::log::prelude::warn!("Tarnished registration failed: {error:?}");
        }
    }
}

fn register() -> Result<(), RegisterError> {
    let registry = WeaponRegistry::current().ok_or(RegisterError::Invalid)?;
    equipment::register()?;
    registry.register_icon(ICON, cr"GUI\er_tarnished\icon")?;
    registry.register(
        &Weapon {
            id: TYPE,
            ranged: false,
            icon: ICON,
        },
        &STYLE,
        c"褪色者",
        c"褪色者",
        c"招式与派生随装备改变。可在工房绑定战灰与质变，按 ZR 发动战灰。",
    )?;
    mhgu_sdk::weapon::style::skills::observe_guards(STYLE_ID);
    customization::bind(TYPE, &ash::PROVIDER)?;
    if !archive::bind(archive::Route {
        namespace: c"tarnished",
        archive: cr"arc\er\tarnished",
        dependency: None,
    }) || !rules::bind(STYLE_ID, &RULES)
        || !manual::bind(STYLE_ID, include_str!("manual.txt"))
        || !unsafe { preload::bind_with_resources(STYLE_ID, motion::required, motion::preload) }
        || !unsafe { remote::bind_playback(STYLE_ID, &battle::PLAYBACK) }
        || !remote::bind_monster_state(STYLE_ID, bleed::receive)
        || !part_motion::bind(STYLE_ID, &motion::PRIMARY)
        || !part_motion::bind_offhand_template(TYPE, &motion::OFFHAND)
        || !hit::bind(
            STYLE_ID,
            &hit::HitHooks {
                begin_hunt: Some(begin_hunt),
                enqueue: Some(shock::enqueue),
                expand: Some(battle::expand),
                observe_hurt: Some(battle::gravity),
                on_part: Some(bleed::on_part),
                finish_pass: Some(bleed::finish_pass),
                ..Default::default()
            },
        )
        || !media::bind()
        || !unsafe { party::enable_style(STYLE_ID) }
    {
        return Err(RegisterError::Invalid);
    }
    equipment_newtype_api::register_embedded_pack!(crate::newtype::register);
    Ok(())
}
