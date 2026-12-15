//! MH3U em020 and em070 share a script, but not a model, DTI or reward table.
use core::sync::atomic::{AtomicBool, AtomicU32, Ordering};
use mhgu_sdk::monster::{
    ActionId, BehaviorEvent, MonsterKind, MonsterSelector,
    behavior::{self, BehaviorHooks, BehaviorRegistry},
    context::MonsterContext,
    rewards,
    species::{
        MonsterBase, ResourceSource, SpeciesDefinition, SpeciesIcon, SpeciesManager, SpeciesName,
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

static REGISTERED: AtomicBool = AtomicBool::new(false);
static BOUND: AtomicBool = AtomicBool::new(false);
static PENDING_BITS: AtomicU32 = AtomicU32::new(0);

extern "C" fn bind() {
    if BOUND.swap(true, Ordering::AcqRel) {
        return;
    }
    let Some(reg) = BehaviorRegistry::current() else {
        BOUND.store(false, Ordering::Release);
        return;
    };
    let pending = PENDING_BITS.load(Ordering::Acquire);
    for (selector, kind, bit) in [(&SELECTORS[0], NORMAL, 2u32), (&SELECTORS[1], GOLD, 4u32)] {
        if pending & bit == 0 {
            continue;
        }
        if let Err(e) = reg.register_hooks(selector, &HOOKS) {
            forge::log::prelude::error!("ceadeus behavior registration bit={bit} {e:?}");
        } else if super::query::bind(kind) {
            super::native::ready(bit);
        }
    }
}

pub(super) fn register(manager: SpeciesManager) {
    if REGISTERED.swap(true, Ordering::AcqRel) {
        return;
    }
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

    let mut ready_bits = 0u32;
    for (kind, rows, code, path, names, rank, parts, bit) in [
        (
            NORMAL,
            ROW4,
            6004,
            c"GUI\\abyssal\\species\\em058_04",
            [c"ナバルデウス", c"Ceadeus", c"大海龍", c"大海龙"],
            2,
            &BUI4,
            2u32,
        ),
        (
            GOLD,
            ROW5,
            6005,
            c"GUI\\abyssal\\species\\em058_05",
            [c"ナバルデウス亜種", c"Goldbeard Ceadeus", c"皇海龍", c"皇海龙"],
            4,
            &BUI5,
            4u32,
        ),
    ] {
        let [jp, en, tw, cn] = names;
        let species = SpeciesDefinition {
            id: kind,
            base: MonsterBase::CommonLarge,
            resources: ResourceSource::Native {
                base: HOST,
                overrides: rows,
            },
            name: SpeciesName::Localized([
                Some(jp),
                Some(en),
                Some(en),
                Some(en),
                Some(en),
                Some(en),
                None,
                Some(tw),
                Some(cn),
            ]),
            icon: SpeciesIcon::Texture { code, path },
            // Inherit HR points and awareness flags (0x400C0001) from resource_template (HOST=58, row 46).
            hunter_rank_points: None,
            alerts_hunters: None,
            on_create: Some(create),
        };
        if let Err(e) = manager.register(&species) {
            forge::log::prelude::error!("ceadeus species {} {e:?}", kind.0);
        } else if rewards::register(kind, rank, parts).is_err() {
            forge::log::prelude::error!("ceadeus rewards {}", kind.0);
        } else {
            ready_bits |= bit;
        }
    }
    if ready_bits != 0 {
        PENDING_BITS.store(ready_bits, Ordering::Release);
        behavior::when_ready(bind);
    }
}
