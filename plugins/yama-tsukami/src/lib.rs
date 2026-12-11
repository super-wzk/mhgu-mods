#![no_std]

use mhgu_sdk::{
    monster::{
        MonsterKind,
        context::MonsterContext,
        species::{self, ResourceSource, SpeciesDefinition, SpeciesIcon, SpeciesManager, SpeciesName},
    },
    stage::{self, MapId, StageManager},
};

mod effects;
mod hurt_probe;
mod native;
mod resources;
mod world_attack;

const YAMA: MonsterKind = MonsterKind(0x0313);
const DAIMYO: MonsterKind = MonsterKind(0x0013);
const TOWER: MapId = MapId(90);

extern "C" fn created(ctx: &mut MonsterContext<'_>) {
    if ctx.kind() == YAMA && ctx.sub_kind() == 3 {
        unsafe { native::created(ctx.actor_address()) };
    }
}

extern "C" fn register_species() {
    let Some(manager) = SpeciesManager::current() else { return };
    if !native::install() {
        return;
    }
    let definition = SpeciesDefinition {
        name: SpeciesName::Localized([
            Some(c"ヤマツカミ"), Some(c"Yama Tsukami"), None, None, None, None, None,
            Some(c"浮岳龍"), Some(c"浮岳龙"),
        ]),
        resources: ResourceSource::Native { base: DAIMYO, overrides: resources::RESOURCES },
        icon: SpeciesIcon::Texture { code: 6002, path: c"GUI\\yama\\species\\em019_03" },
        on_create: Some(created),
        ..SpeciesDefinition::variant_of(YAMA, DAIMYO)
    };
    if let Err(error) = manager.register(&definition) {
        forge::log::prelude::error!("yama-tsukami species: {error:?}");
    } else {
        forge::log::prelude::info!("yama-tsukami: registered species 0x0313 for quest 10011581");
    }
}

extern "C" fn register_tower() {
    if let Some(manager) = StageManager::current() {
        let names = [
            Some(c"古塔"), Some(c"Tower"), None, None, None, None, None,
            Some(c"古塔"), Some(c"古塔"),
        ];
        if let Err(error) = manager.register(TOWER, 8, names) {
            forge::log::prelude::error!("yama-tsukami stage: {error:?}");
        }
    }
}

#[forge::entry]
fn start() {
    stage::when_ready(register_tower);
    species::when_ready(register_species);
}
