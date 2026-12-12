#![no_std]

use mhgu_sdk::{
    monster::{
        MonsterKind,
        species::{ResourceSource, SpeciesDefinition, SpeciesIcon, SpeciesManager, SpeciesName},
    },
    stage::{MapId, StageManager},
};

mod native;
mod ceadeus;
mod ce_resources;
mod projectile;
mod resources;
mod rewards;
mod vortex;

const RUINS: MapId = MapId(62);
const ABYSSAL: MonsterKind = MonsterKind(0x022e);
const LAGIACRUS: MonsterKind = MonsterKind(0x002e);

extern "C" fn register_ruins() {
    let Some(stage) = StageManager::current() else {
        return;
    };
    let names = [
        Some(c"海底遺跡"),
        Some(c"Underwater Ruin"),
        Some(c"Ruines sous-marines"),
        Some(c"Ruinas submarinas"),
        Some(c"Unterwasserruine"),
        Some(c"Rovine sommerse"),
        None,
        Some(c"海底遺跡"),
        Some(c"海底遗迹"),
    ];
    if let Err(error) = stage.register(RUINS, 4, names) {
        forge::log::prelude::error!("abyssal-water map 62: {error:?}");
    } else {
        mhgu_sdk::monster::species::when_ready(register_abyssal);
    }
}

extern "C" fn register_abyssal() {
    let Some(manager) = SpeciesManager::current() else {
        return;
    };
    ceadeus::register(manager);
    let definition = SpeciesDefinition {
        name: SpeciesName::Localized([
            Some(c"ラギアクルス希少種"),
            Some(c"Abyssal Lagiacrus"),
            Some(c"Lagiacrus abyssal"),
            Some(c"Lagiacrus abisal"),
            Some(c"Abyss-Lagiacrus"),
            Some(c"Lagiacrus abissale"),
            None,
            Some(c"冥海龍"),
            Some(c"冥海龙"),
        ]),
        resources: ResourceSource::Native {
            base: LAGIACRUS,
            overrides: resources::RESOURCES,
        },
        icon: SpeciesIcon::Texture {
            code: 6003,
            path: c"GUI\\abyssal\\species\\em046_02",
        },
        on_create: Some(native::on_create),
        ..SpeciesDefinition::variant_of(ABYSSAL, LAGIACRUS)
    };
    if let Err(error) = manager.register(&definition) {
        forge::log::prelude::error!("abyssal-water species 0x022e: {error:?}");
        return;
    }
    projectile::register();
    if !rewards::register() {
        forge::log::prelude::error!("abyssal-water: part rewards registration failed");
    } else {
        native::ready(1);
    }
}

#[forge::entry]
fn start() {
    native::start();
}
