//! MH3U em020 and em070 share a script, but not a model, DTI or reward table.
use mhgu_sdk::monster::{
    ActionId, BehaviorEvent, MonsterKind, MonsterSelector,
    behavior::BehaviorHooks,
    context::MonsterContext,
    rewards,
    species::{
        MonsterBase, ResourceSource, SpeciesDefinition, SpeciesIcon, SpeciesName,
    },
};
use mhgu_water_api::ShellResult;
use super::ce_resources::*;

const HOST: MonsterKind = MonsterKind(58);
const NORMAL: MonsterKind = MonsterKind(0x043a);
const GOLD: MonsterKind = MonsterKind(0x053a);
static SELECTORS: [MonsterSelector; 2] = [
    MonsterSelector::for_species(NORMAL),
    MonsterSelector::for_species(GOLD),
];

unsafe extern "C" {
    fn ce_install() -> bool;
    fn ce_particle_release(unit: u32);
    fn ce_camera_observer(camera: u32, reset: u32);
    fn ce_shell_provider(actor: u32, family: u32, request: u32, out: *mut ShellResult);
    fn ce_bind_actor(actor: u32) -> bool;
    fn ce_authority(actor: u32, local: bool);
    fn ce_retire(actor: u32);
}

extern "C" fn create(ctx: &mut MonsterContext<'_>) {
    if !unsafe { ce_bind_actor(ctx.actor_address()) } {
        forge::log::prelude::error!("ceadeus private table mismatch");
    } else {
        super::bgm::prepare_ceadeus();
    }
}

unsafe extern "C" fn event(ctx: &mut MonsterContext<'_>, ev: BehaviorEvent) {
    if let BehaviorEvent::AreaChanged { .. } = ev {
        unsafe { ce_retire(ctx.actor_address()) }
    }
}

unsafe extern "C" fn tick(ctx: &mut MonsterContext<'_>, _: ActionId) {
    unsafe { ce_authority(ctx.actor_address(), ctx.locally_owned() && ctx.health().0 != 0) }
}

static HOOKS: BehaviorHooks = BehaviorHooks {
    on_event: Some(event),
    on_action_tick: Some(tick),
    ..BehaviorHooks::EMPTY
};

static SPECIES4: SpeciesDefinition = {
    let [jp, en, tw, cn] = [c"ナバルデウス", c"Ceadeus", c"大海龍", c"大海龙"];
    SpeciesDefinition {
        id: NORMAL,
        base: MonsterBase::CommonLarge,
        resources: ResourceSource::Native { base: HOST, overrides: ROW4 },
        name: SpeciesName::Localized([
            Some(jp), Some(en), Some(en), Some(en), Some(en), Some(en), None, Some(tw), Some(cn),
        ]),
        icon: SpeciesIcon::Texture { code: 6004, path: c"GUI\\abyssal\\species\\em058_04" },
        hunter_rank_points: None,
        alerts_hunters: None,
        on_create: Some(create),
    }
};
static DEF4: mhgu_sdk::monster::MonsterDefinition = mhgu_sdk::monster::MonsterDefinition {
    entities: &[mhgu_sdk::monster::MonsterEntity {
        selector: SELECTORS[0],
        hooks: Some(&HOOKS),
        emc_query: Some(super::query::ceadeus),
        ..mhgu_sdk::monster::MonsterEntity::new(&SPECIES4)
    }],
    ..mhgu_sdk::monster::MonsterDefinition::DEFAULT
};

static SPECIES5: SpeciesDefinition = {
    let [jp, en, tw, cn] = [c"ナバルデウス亜種", c"Goldbeard Ceadeus", c"皇海龍", c"皇海龙"];
    SpeciesDefinition {
        id: GOLD,
        base: MonsterBase::CommonLarge,
        resources: ResourceSource::Native { base: HOST, overrides: ROW5 },
        name: SpeciesName::Localized([
            Some(jp), Some(en), Some(en), Some(en), Some(en), Some(en), None, Some(tw), Some(cn),
        ]),
        icon: SpeciesIcon::Texture { code: 6005, path: c"GUI\\abyssal\\species\\em058_05" },
        hunter_rank_points: None,
        alerts_hunters: None,
        on_create: Some(create),
    }
};
static DEF5: mhgu_sdk::monster::MonsterDefinition = mhgu_sdk::monster::MonsterDefinition {
    entities: &[mhgu_sdk::monster::MonsterEntity {
        selector: SELECTORS[1],
        hooks: Some(&HOOKS),
        emc_query: Some(super::query::ceadeus),
        ..mhgu_sdk::monster::MonsterEntity::new(&SPECIES5)
    }],
    ..mhgu_sdk::monster::MonsterDefinition::DEFAULT
};

pub(super) fn register() {
    let Some(rt) = super::native::runtime() else {
        return;
    };
    if !unsafe { ce_install() } {
        forge::log::prelude::error!("ceadeus: skipped species registration after hook failure");
        return;
    }
    if let Err(err) = rt.register_shell_provider(20, ce_shell_provider) {
        forge::log::prelude::error!("ceadeus: shell provider failed: {err:?}");
        return;
    }
    if let Err(err) = rt.register_camera_observer(20, ce_camera_observer) {
        forge::log::prelude::error!("ceadeus: camera observer failed: {err:?}");
        return;
    }
    if let Err(err) = rt.register_particle_release_observer(10, ce_particle_release) {
        forge::log::prelude::error!("ceadeus: particle observer failed: {err:?}");
        return;
    }

    for (def, kind, rank, parts, bit) in [
        (&DEF4, NORMAL, 2, &BUI4, 2),
        (&DEF5, GOLD, 4, &BUI5, 4),
    ] {
        if let Err(e) = mhgu_sdk::monster::register(def) {
            forge::log::prelude::error!("ceadeus species {} {e:?}", kind.0);
        } else if rewards::register(kind, rank, parts).is_err() {
            forge::log::prelude::error!("ceadeus rewards {}", kind.0);
        } else {
            super::native::ready(bit);
        }
    }
}
