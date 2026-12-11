#![no_std]

extern crate alloc;

use core::sync::atomic::{AtomicBool, Ordering};
use mhgu_sdk::{
    monster::{
        MonsterKind, MonsterSelector,
        behavior::{BehaviorHooks, BehaviorRegistry},
        context::MonsterContext,
        species::{self, ResourceSource, SpeciesDefinition, SpeciesManager, SpeciesName, SpeciesIcon},
    },
    stage::{self, MapId, StageManager},
};

mod effects;
mod native;
mod projectile;
mod resources;
mod rewards;

const SHEN: MonsterKind = MonsterKind(0x0213);
const DAIMYO: MonsterKind = MonsterKind(0x0013);
const ICON: u32 = 6001;
const FORTRESS: MapId = MapId(61);
static SELECTOR: MonsterSelector = MonsterSelector::for_species(SHEN);
static HOOKS: BehaviorHooks = BehaviorHooks { on_spawn: Some(spawned), ..BehaviorHooks::EMPTY };
static REGISTERED: AtomicBool = AtomicBool::new(false);

extern "C" fn created(ctx: &mut MonsterContext<'_>) {
    if !REGISTERED.load(Ordering::Acquire) {
        return;
    }
    if ctx.kind() != SHEN || ctx.sub_kind() != 2 {
        forge::log::prelude::error!("shen-gaoren: unexpected native species or variant");
        return;
    }
    unsafe {
        native::bind_destroy(ctx.actor_address());
        native::shen_sdk_created(ctx.actor_address());
    }
}

unsafe extern "C" fn spawned(ctx: &mut MonsterContext<'_>) {
    forge::log::prelude::info!(
        "shen-gaoren: spawn species={:x} variant={} area={} hp={:?}",
        ctx.kind().0, ctx.sub_kind(), ctx.area(), ctx.health()
    );
}

extern "C" fn register_species() {
    let (Some(species), Some(behavior)) = (SpeciesManager::current(), BehaviorRegistry::current())
    else {
        return;
    };
    if REGISTERED.load(Ordering::Acquire) {
        return;
    }
    let definition = SpeciesDefinition {
        name: SpeciesName::Localized([
            Some(c"シェンガオレン"), Some(c"Shen Gaoren"), None, None, None, None, None,
            Some(c"砦蟹"), Some(c"砦蟹"),
        ]),
        resources: ResourceSource::Native { base: DAIMYO, overrides: resources::RESOURCES },
        icon: SpeciesIcon::Texture { code: ICON, path: c"GUI\\shen\\species\\em019_02" },
        on_create: Some(created),
        ..SpeciesDefinition::variant_of(SHEN, DAIMYO)
    };
    if let Err(error) = species.register(&definition) {
        forge::log::prelude::error!("shen-gaoren species: {error:?}");
        return;
    }
    if let Err(error) = behavior.register_hooks(&SELECTOR, &HOOKS) {
        forge::log::prelude::error!("shen-gaoren behavior: {error:?}");
        return;
    }
    if !rewards::register() {
        forge::log::prelude::error!("shen-gaoren: MRW1 registration failed");
        return;
    }
    if native::install() {
        REGISTERED.store(true, Ordering::Release);
    }
}

extern "C" fn register_fortress() {
    if let Some(stages) = StageManager::current() {
        let names = [
            Some(c"砦"), Some(c"Fortress"), None, None, None, None, None,
            Some(c"砦"), Some(c"砦"),
        ];
        if let Err(error) = stages.register(FORTRESS, 7, names) {
            forge::log::prelude::error!("shen-gaoren stage: {error:?}");
        }
    }
}

#[forge::entry]
fn start() {
    stage::when_ready(register_fortress);
    species::when_ready(register_species);
}


#[unsafe(no_mangle)]
unsafe extern "C" fn shen_sdk_mark_break(actor: u32, index: u32) {
    if let Some(mut ctx) = unsafe { MonsterContext::from_raw(actor) } {
        ctx.mark_broken_parts(1 << index);
    }
}
