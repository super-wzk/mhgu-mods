//! Four-monster water content plugin (`em046_02_abyssal_lagiacrus.nro` in WR01).
//!
//! Hosts Abyssal Lagiacrus (0x022E, CommonLarge), Ceadeus (0x043A, CommonLarge),
//! Goldbeard Ceadeus (0x053A, CommonLarge), and Dire Miralis (0x050D, CommonLarge),
//! consuming `mhgu-water-runtime.nro` through `mhgu-water-api`.
#![no_std]

use core::sync::atomic::{AtomicBool, Ordering};
use mhgu_sdk::monster::{
    MonsterKind,
    species::{
        MonsterBase, ResourceSource, SpeciesDefinition, SpeciesIcon, SpeciesName,
    },
};
use mhgu_water_api::ShellResult;

mod bgm;
mod ce_resources;
mod ceadeus;
mod dire;
mod dire_resources;
mod native;
mod projectile;
mod query;
mod resources;
mod rewards;
mod vortex;

const ABYSSAL: MonsterKind = MonsterKind(0x022e);
const LAGIACRUS: MonsterKind = MonsterKind(0x002e);

unsafe extern "C" {
    fn abyssal_monster_install(enable_five_wave: bool) -> bool;
    fn abyssal_monster_particle_released(unit: u32);
    fn abyssal_shell_provider(actor: u32, family: u32, request: u32, out: *mut ShellResult);
}

static MAP52_OK: AtomicBool = AtomicBool::new(false);
static MAP55_OK: AtomicBool = AtomicBool::new(false);
static ABYSSAL_ATTEMPTED: AtomicBool = AtomicBool::new(false);
static CEADEUS_ATTEMPTED: AtomicBool = AtomicBool::new(false);
static DIRE_ATTEMPTED: AtomicBool = AtomicBool::new(false);

static SPECIES: SpeciesDefinition = SpeciesDefinition {
    id: ABYSSAL,
    base: MonsterBase::CommonLarge,
    resources: ResourceSource::Native {
        base: LAGIACRUS,
        overrides: resources::RESOURCES,
    },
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
    icon: SpeciesIcon::Texture {
        code: 6003,
        path: c"GUI\\abyssal\\species\\em046_02",
    },
    // Inherit HR points and awareness from resource_template (LAGIACRUS).
    hunter_rank_points: None,
    alerts_hunters: None,
    on_create: Some(native::on_create),
};
static DEFINITION: mhgu_sdk::monster::MonsterDefinition = mhgu_sdk::monster::MonsterDefinition {
    entities: &[mhgu_sdk::monster::MonsterEntity {
        selector: projectile::SELECTOR,
        hooks: Some(&projectile::HOOKS),
        emc_query: Some(query::abyssal),
        ..mhgu_sdk::monster::MonsterEntity::new(&SPECIES)
    }],
    ..mhgu_sdk::monster::MonsterDefinition::DEFAULT
};

fn register_abyssal() {
    if ABYSSAL_ATTEMPTED.swap(true, Ordering::AcqRel) {
        return;
    }
    let Some(rt) = native::runtime() else {
        return;
    };
    if !unsafe { abyssal_monster_install(native::five_wave_enabled()) } {
        forge::log::prelude::error!("abyssal-water: 022E native install or shared role bind failed");
        return;
    }
    if let Err(err) = rt.register_shell_provider(30, abyssal_shell_provider) {
        forge::log::prelude::error!("abyssal-water: shell provider registration failed: {err:?}");
        return;
    }
    if let Err(err) = rt.register_particle_release_observer(20, abyssal_monster_particle_released) {
        forge::log::prelude::error!("abyssal-water: particle observer registration failed: {err:?}");
        return;
    }
    if !vortex::register() {
        forge::log::prelude::error!("abyssal-water: vortex model renderer bind failed");
        return;
    }

    if let Err(error) = mhgu_sdk::monster::register(&DEFINITION) {
        forge::log::prelude::error!("abyssal-water species 0x022e: {error:?}");
        return;
    }
    if !rewards::register() {
        forge::log::prelude::error!("abyssal-water: part rewards registration failed");
        return;
    }
    native::ready(1);
}

static MONSTER_READY: AtomicBool = AtomicBool::new(false);
extern "C" fn on_monster_ready() {
    bgm::bind_all();
    MONSTER_READY.store(true, Ordering::Release);
    register_pending_species();
}

fn register_pending_species() {
    if !MONSTER_READY.load(Ordering::Acquire) { return; }
    if MAP52_OK.load(Ordering::Acquire) {
        register_abyssal();
        if !CEADEUS_ATTEMPTED.swap(true, Ordering::AcqRel) {
            ceadeus::register();
        }
    }
    if MAP55_OK.load(Ordering::Acquire) {
        if !DIRE_ATTEMPTED.swap(true, Ordering::AcqRel) {
            dire::register();
        }
    }
}

pub(crate) extern "C" fn on_map52_ready(_map_id: u8, ok: bool) {
    if !ok {
        forge::log::prelude::error!("water-content: map 52 unavailable; Abyssal/Ceadeus/Goldbeard closed");
        return;
    }
    MAP52_OK.store(true, Ordering::Release);
    register_pending_species();
}

pub(crate) extern "C" fn on_map55_ready(_map_id: u8, ok: bool) {
    if !ok {
        forge::log::prelude::error!("water-content: map 55 unavailable; Dire Miralis closed");
        return;
    }
    MAP55_OK.store(true, Ordering::Release);
    register_pending_species();
}

#[forge::entry]
fn start() {
    native::start();
}
