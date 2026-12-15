//! Dire Miralis (0x050D) WR01 registration — independent of Map 52, Abyssal, and Ceadeus.
use core::sync::atomic::{AtomicBool, Ordering};
use mhgu_sdk::monster::{
    ActionDecision, ActionId, MonsterKind, MonsterSelector, TransitionMode,
    behavior::{self, BehaviorHooks, BehaviorRegistry},
    context::MonsterContext,
    rewards,
    species::{
        MonsterBase, ResourceSource, SpeciesDefinition, SpeciesIcon, SpeciesManager, SpeciesName,
    },
};
use mhgu_water_api::ShellResult;
use super::dire_resources::{BREAKS, FILES};

const DIRE: MonsterKind = MonsterKind(0x050d);
const HOST: MonsterKind = MonsterKind(13);
static SELECTOR: MonsterSelector = MonsterSelector::for_species(DIRE);

unsafe extern "C" {
    fn dire_install() -> bool;
    fn dire_bind_actor(actor: u32) -> bool;
    fn dire_script_request(actor: u32, group: u32, slot: u32) -> bool;
    fn dire_shell_provider(actor: u32, family: u32, request: u32, out: *mut ShellResult);
    fn dire_world_origin(parent: u32, child: u32) -> u32;
    fn dire_camera(camera: u32, reset: u32);
}

extern "C" fn create(ctx: &mut MonsterContext<'_>) {
    if !unsafe { dire_bind_actor(ctx.actor_address()) } {
        forge::log::prelude::error!("Dire CommonLarge private vtable mismatch");
    } else {
        super::bgm::prepare_dire();
    }
}

unsafe extern "C" fn request(
    ctx: &mut MonsterContext<'_>,
    id: ActionId,
    mode: TransitionMode,
) -> ActionDecision {
    if matches!(mode, TransitionMode::Normal)
        && ctx.locally_owned()
        && unsafe { dire_script_request(ctx.actor_address(), id.group.into(), id.slot.into()) }
    {
        ActionDecision::Block
    } else {
        ActionDecision::Native
    }
}

static HOOKS: BehaviorHooks = BehaviorHooks {
    on_action_request: Some(request),
    ..BehaviorHooks::EMPTY
};

static REGISTERED: AtomicBool = AtomicBool::new(false);
static BOUND: AtomicBool = AtomicBool::new(false);

extern "C" fn bind() {
    if BOUND.swap(true, Ordering::AcqRel) {
        return;
    }
    let Some(reg) = BehaviorRegistry::current() else {
        BOUND.store(false, Ordering::Release);
        return;
    };
    if reg.register_hooks(&SELECTOR, &HOOKS).is_ok() && super::query::bind(DIRE) {
        super::native::ready(8);
    } else {
        forge::log::prelude::error!("Dire behavior registration failed");
    }
}

pub(super) fn register(manager: SpeciesManager) {
    if REGISTERED.swap(true, Ordering::AcqRel) {
        return;
    }
    let Some(rt) = super::native::runtime() else {
        return;
    };
    if !unsafe { dire_install() } {
        forge::log::prelude::error!("Dire hook/shared installation failed");
        return;
    }
    if let Err(err) = rt.register_shell_provider(10, dire_shell_provider) {
        forge::log::prelude::error!("Dire shell provider failed: {err:?}");
        return;
    }
    if let Err(err) = rt.register_world_origin_provider(10, dire_world_origin) {
        forge::log::prelude::error!("Dire world-origin provider failed: {err:?}");
        return;
    }
    if let Err(err) = rt.register_camera_observer(10, dire_camera) {
        forge::log::prelude::error!("Dire camera observer failed: {err:?}");
        return;
    }

    let en = Some(c"Dire Miralis");
    let species = SpeciesDefinition {
        id: DIRE,
        base: MonsterBase::CommonLarge,
        resources: ResourceSource::Native {
            base: HOST,
            overrides: FILES,
        },
        name: SpeciesName::Localized([
            Some(c"グラン・ミラオス"),
            en,
            en,
            en,
            en,
            en,
            None,
            Some(c"煉黑龍"),
            Some(c"炼黑龙"),
        ]),
        icon: SpeciesIcon::Texture {
            code: 6008,
            path: c"GUI\\abyssal\\species\\em013_05",
        },
        // Inherit HR points and awareness from resource_template (HOST=13, row 117).
        hunter_rank_points: None,
        alerts_hunters: None,
        on_create: Some(create),
    };
    if manager.register(&species).is_ok() && rewards::register(DIRE, 4, &BREAKS).is_ok() {
        behavior::when_ready(bind);
    } else {
        forge::log::prelude::error!("Dire species/rewards registration failed");
    }
}
