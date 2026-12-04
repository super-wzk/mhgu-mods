use super::{ARCHIVE, TYPE, motion};
use mhgu_sdk::weapon::{
    Element, EquipmentId, EquipmentLevel, EquipmentModel, WeaponEquipment,
    registry::WeaponRegistry,
    style::{RegisterError, part_motion},
    trade::{self, Material, Recipe},
};

const ITEM: EquipmentId = EquipmentId::new(0x1101).unwrap();
const TIGREX: EquipmentId = EquipmentId::new(0x1102).unwrap();

const fn level(
    attack: i16,
    affinity: i8,
    slots: u8,
    sharpness_type: u8,
    sharpness_level: u8,
) -> EquipmentLevel {
    EquipmentLevel {
        attack,
        sharpness_type,
        sharpness_level,
        slots,
        defense: 0,
        affinity,
        element_values: [0; 2],
    }
}

static TRIAL_LEVELS: [EquipmentLevel; 8] = [
    level(100, 0, 0, 12, 0),
    level(110, 0, 0, 17, 5),
    level(140, 0, 1, 13, 7),
    level(170, 0, 1, 16, 9),
    level(210, 0, 1, 18, 9),
    level(240, 0, 2, 68, 9),
    level(290, 0, 2, 14, 10),
    level(320, 0, 3, 129, 10),
];

static TIGREX_LEVELS: [EquipmentLevel; 4] = [
    level(280, -15, 3, 131, 10),
    level(300, -15, 3, 131, 10),
    level(320, -15, 3, 131, 10),
    level(340, -15, 3, 131, 12),
];

fn recipe(zenny: u32, materials: [(u16, u16); 4]) -> Recipe {
    Recipe {
        zenny,
        materials: materials.map(|(item, quantity)| Material { item, quantity }),
    }
}

pub fn register(registry: &WeaponRegistry) -> Result<(), RegisterError> {
    registry.register_equipment(
        &WeaponEquipment {
            id: ITEM,
            weapon: TYPE,
            rarity: 1,
            elements: [Element::NONE; 2],
            special_skill: 0,
            sound_material: 0,
            sound_request: 0,
        },
        &TRIAL_LEVELS,
        c"试作型穿龙棍",
        c"采用特殊钢材才首次制成的穿龙棍。量产仍有许多难题。",
        // PC mhfdat +0x7c, row 11767: 試作型穿龍棍, model 4010.
        Some(EquipmentModel { archive: ARCHIVE, model: cr"weapon\frontier\tonfa\wi010" }),
    )?;
    // wk007 is FZ model 6007. PC mhfdat +0x7c, 52-byte rows 15491..15494.
    registry.register_equipment(
        &WeaponEquipment {
            id: TIGREX,
            weapon: TYPE,
            rarity: 10,
            elements: [Element::NONE; 2],
            special_skill: 0,
            sound_material: 0,
            sound_request: 0,
        },
        &TIGREX_LEVELS,
        c"死兆･加利",
        c"用轰龙的翼膜制成的坚固穿龙棍。为了寻找猎物而狂暴肆虐。≪辿异武器≫",
        Some(EquipmentModel { archive: ARCHIVE, model: cr"weapon\frontier\tonfa\wk007" }),
    )?;
    for (id, offhand) in [(ITEM, &motion::TRIAL_OFFHAND), (TIGREX, &motion::TIGREX_OFFHAND)] {
        if !part_motion::bind_offhand(id, offhand) {
            return Err(RegisterError::Invalid);
        }
    }
    // GU G-rank Tigrex replacements for unobtainable Frontier materials.
    // English itemData 1377/1380/1385/1388/1390/1391.
    trade::register_recipe(
        TIGREX,
        recipe(500000, [(1380, 3), (1385, 2), (1377, 4), (0, 0)]),
    )?;
    trade::register_sale_price(TIGREX, 0, 250000)?;
    for (index, (cost, materials)) in [
        (1500000, [(1385, 3), (1388, 2), (1377, 4), (0, 0)]),
        (3000000, [(1388, 4), (1380, 4), (1390, 1), (0, 0)]),
        (5000000, [(1391, 1), (1385, 5), (1388, 3), (1390, 2)]),
    ]
    .into_iter()
    .enumerate()
    {
        trade::register_upgrade(TIGREX, index as u16, recipe(cost, materials))?;
        trade::register_sale_price(TIGREX, index as u16 + 1, cost / 2)?;
    }
    trade::register_sale_price(ITEM, 0, 50)?;
    trade::register_purchase(ITEM, 100)?;
    let potion = recipe(0, [(9, 1), (0, 0), (0, 0), (0, 0)]);
    trade::register_recipe(ITEM, potion)?;
    for next in 1..TRIAL_LEVELS.len() as u16 {
        trade::register_upgrade(ITEM, next - 1, potion)?;
        trade::register_sale_price(ITEM, next, 50)?;
    }
    Ok(())
}
