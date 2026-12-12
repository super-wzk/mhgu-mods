//! MH3U em020 and em070 share a script, but not a model, DTI or reward table.
use mhgu_sdk::monster::{
    ActionId, BehaviorEvent, MonsterKind, MonsterSelector,
    behavior::{self, BehaviorHooks, BehaviorRegistry},
    context::MonsterContext,
    rewards,
    species::{ResourceSource, SpeciesDefinition, SpeciesIcon, SpeciesManager, SpeciesName},
};
use super::ce_resources::*;

const HOST: MonsterKind = MonsterKind(58);
const NORMAL: MonsterKind = MonsterKind(0x043a);
const GOLD: MonsterKind = MonsterKind(0x053a);
static SELECTORS: [MonsterSelector; 2] = [
    MonsterSelector::for_species(NORMAL),
    MonsterSelector::for_species(GOLD),
];

unsafe extern "C" {
    fn ce_bind_actor(actor: u32) -> bool;
    fn ce_authority(actor: u32, local: bool);
    fn ce_retire(actor: u32);
}
extern "C" fn create(ctx: &mut MonsterContext<'_>) {
    if !unsafe { ce_bind_actor(ctx.actor_address()) } {
        forge::log::prelude::error!("ceadeus private table mismatch");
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
extern "C" fn bind() {
    let Some(reg) = BehaviorRegistry::current() else { return };
    for selector in &SELECTORS {
        if let Err(e) = reg.register_hooks(selector, &HOOKS) {
            forge::log::prelude::error!("ceadeus behavior registration {e:?}");
        }
    }
}
use core::sync::atomic::{AtomicBool, Ordering};
static ENABLED: AtomicBool = AtomicBool::new(false);
pub(super) fn enable() { ENABLED.store(true, Ordering::Release); }

pub(super) fn register(manager: SpeciesManager) {
    if !ENABLED.load(Ordering::Acquire) { return; }
    for (kind, rows, code, path, names, rank, parts) in [
        (NORMAL, ROW4, 6004, c"GUI\\abyssal\\species\\em058_04",
         [c"ナバルデウス",c"Ceadeus",c"大海龍",c"大海龙"],2,&BUI4),
        (GOLD, ROW5, 6005, c"GUI\\abyssal\\species\\em058_05",
         [c"ナバルデウス亜種",c"Goldbeard Ceadeus",c"皇海龍",c"皇海龙"],4,&BUI5),
    ] {
        let [jp,en,tw,cn]=names;
        let species = SpeciesDefinition {
            name: SpeciesName::Localized([Some(jp),Some(en),Some(en),Some(en),Some(en),Some(en),None,Some(tw),Some(cn)]),
            resources: ResourceSource::Native { base: HOST, overrides: rows },
            icon: SpeciesIcon::Texture { code, path },
            on_create: Some(create),
            ..SpeciesDefinition::variant_of(kind,HOST)
        };
        if let Err(e)=manager.register(&species) {
            forge::log::prelude::error!("ceadeus species {} {e:?}",kind.0);
        } else if unsafe { rewards::register(kind,rank,parts) } != 0 {
            forge::log::prelude::error!("ceadeus rewards {}",kind.0);
        } else {
            super::native::ready(if kind.0 == NORMAL.0 { 2 } else { 4 });
        }
    }
    behavior::when_ready(bind);
}
