#![no_std]

extern crate alloc;

use core::{
    ffi::c_void,
    sync::atomic::{AtomicBool, Ordering},
};
use mhgu_sdk::{
    monster::{
        ActionDecision, ActionId, BehaviorEvent, MonsterKind, MonsterSelector, TransitionMode,
        behavior::BehaviorHooks,
        context::MonsterContext,
        species::{
            MonsterBase, ResourceSource, SpeciesDefinition, SpeciesIcon,
            SpeciesName,
        },
    },
    scene::{self, Scene},
    stage::{self, MapId, StageManager},
};

mod effects;
mod native;
mod projectile;
mod resources;
mod rewards;

const SOURCE_FINGERPRINT: &str = env!("SHEN_SOURCE_FINGERPRINT");

// Private cross-plugin ABIs. Only resident code pointers are shared, never actor storage.
const BONES_V1: &core::ffi::CStr = c"em019::AfterBonesV1";
const BONES_TAG: u32 = u32::from_le_bytes(*b"EB01");
type AfterBones = unsafe extern "C" fn(u32);
#[repr(C)]
struct BonesV1 {
    attach: unsafe extern "C" fn(AfterBones) -> u32,
}

const PART_DAMAGE_V1: &core::ffi::CStr = c"em019::PartDamageV1";
const PART_DAMAGE_TAG: u32 = u32::from_le_bytes(*b"EP01");
type PartDamageObserver = unsafe extern "C" fn(*const u32, i32);
#[repr(C)]
struct PartDamageV1 {
    size: u32,
    version: u32,
    attach: unsafe extern "C" fn(PartDamageObserver) -> u32,
}

const BACK_RAY_V1: &core::ffi::CStr = c"em019::BackRayV1";
const BACK_RAY_TAG: u32 = u32::from_le_bytes(*b"EG01");
type BackRayObserver = unsafe extern "C" fn(u32, *mut f32, *mut c_void, *mut c_void, i32) -> i32;
#[repr(C)]
struct BackRayV1 {
    size: u32,
    version: u32,
    attach: unsafe extern "C" fn(BackRayObserver) -> u32,
}

const BACK_GROUND_V1: &core::ffi::CStr = c"em019::BackGroundV1";
const BACK_GROUND_TAG: u32 = u32::from_le_bytes(*b"EC01");
type BackGroundCallback = unsafe extern "C" fn(u32);
#[repr(C)]
struct BackGroundV1 {
    size: u32,
    version: u32,
    attach: unsafe extern "C" fn(BackGroundCallback, BackGroundCallback) -> u32,
}

const DAMAGE_END_V1: &core::ffi::CStr = c"em019::DamageEndV1";
const DAMAGE_END_TAG: u32 = u32::from_le_bytes(*b"ED01");
type DamageEndObserver = unsafe extern "C" fn(u32);
#[repr(C)]
struct DamageEndV1 {
    size: u32,
    version: u32,
    attach: unsafe extern "C" fn(DamageEndObserver) -> u32,
}

unsafe extern "C" {
    fn shen_attach_after_bones(callback: AfterBones) -> u32;
    fn shen_attach_part_damage(callback: PartDamageObserver) -> u32;
    fn shen_attach_back_ray(callback: BackRayObserver) -> u32;
    fn shen_attach_back_ground(before: BackGroundCallback, after: BackGroundCallback) -> u32;
    fn shen_attach_damage_end(callback: DamageEndObserver) -> u32;
}

static BONES: BonesV1 = BonesV1 {
    attach: shen_attach_after_bones,
};
static PART_DAMAGE: PartDamageV1 = PartDamageV1 {
    size: core::mem::size_of::<PartDamageV1>() as u32,
    version: 1,
    attach: shen_attach_part_damage,
};
static BACK_RAY: BackRayV1 = BackRayV1 {
    size: core::mem::size_of::<BackRayV1>() as u32,
    version: 1,
    attach: shen_attach_back_ray,
};
static BACK_GROUND: BackGroundV1 = BackGroundV1 {
    size: core::mem::size_of::<BackGroundV1>() as u32,
    version: 1,
    attach: shen_attach_back_ground,
};
static DAMAGE_END: DamageEndV1 = DamageEndV1 {
    size: core::mem::size_of::<DamageEndV1>() as u32,
    version: 1,
    attach: shen_attach_damage_end,
};

const SHEN: MonsterKind = MonsterKind(0x0213);
const DAIMYO: MonsterKind = MonsterKind(0x0013);
const ICON: u32 = 6001;
const FORTRESS: MapId = MapId(51);
static SELECTOR: MonsterSelector = MonsterSelector::for_species(SHEN);
static HOOKS: BehaviorHooks = BehaviorHooks {
    on_spawn: Some(spawned),
    on_think: None,
    on_action_request: Some(on_action_request),
    on_action_tick: None,
    on_event: Some(on_event),
};
static REGISTERED: AtomicBool = AtomicBool::new(false);

extern "C" fn created(ctx: &mut MonsterContext<'_>) {
    if !REGISTERED.load(Ordering::Acquire) {
        return;
    }
    if ctx.kind() != SHEN || ctx.sub_kind() != 2 {
        forge::log::prelude::error!("shen-gaoren: unexpected species or variant");
        return;
    }
    if unsafe { native::shen_sdk_created(ctx.actor_address()) } == 0 {
        forge::log::prelude::error!("shen-gaoren: CommonLarge private vtable binding failed");
    }
}

unsafe extern "C" fn spawned(ctx: &mut MonsterContext<'_>) {
    let sp = ctx.spawn();
    unsafe {
        native::shen_sdk_on_spawn(
            ctx.actor_address(),
            u32::from(sp.set_id),
            u32::from(sp.revision),
        );
    }
    forge::log::prelude::info!(
        "shen-gaoren: spawn species={:x} variant={} area={} hp={:?}",
        ctx.kind().0,
        ctx.sub_kind(),
        ctx.character().area(),
        ctx.health()
    );
}

unsafe extern "C" fn on_action_request(
    ctx: &mut MonsterContext<'_>,
    requested: ActionId,
    mode: TransitionMode,
) -> ActionDecision {
    match unsafe {
        native::shen_sdk_action_request(ctx.actor_address(), requested.group, requested.slot)
    } {
        0 => ActionDecision::Native,
        2 => ActionDecision::Replace {
            action: ActionId::new(0, 0),
            mode,
        },
        _ => ActionDecision::Block,
    }
}

unsafe extern "C" fn on_event(ctx: &mut MonsterContext<'_>, event: BehaviorEvent) {
    if let BehaviorEvent::Spawned = event {
        let sp = ctx.spawn();
        unsafe {
            native::shen_sdk_on_spawn(
                ctx.actor_address(),
                u32::from(sp.set_id),
                u32::from(sp.revision),
            );
        }
    }
}

static SPECIES: SpeciesDefinition = SpeciesDefinition {
    id: SHEN,
    base: MonsterBase::CommonLarge,
    resources: ResourceSource::Native {
        base: DAIMYO,
        overrides: resources::RESOURCES,
    },
    name: SpeciesName::Localized([
        Some(c"シェンガオレン"),
        Some(c"Shen Gaoren"),
        None,
        None,
        None,
        None,
        None,
        Some(c"砦蟹"),
        Some(c"砦蟹"),
    ]),
    icon: SpeciesIcon::Texture {
        code: ICON,
        path: c"GUI\\shen\\species\\em019_02",
    },
    hunter_rank_points: None,
    alerts_hunters: None,
    on_create: Some(created),
};
static DEFINITION: mhgu_sdk::monster::MonsterDefinition = mhgu_sdk::monster::MonsterDefinition {
    entities: &[mhgu_sdk::monster::MonsterEntity {
        selector: SELECTOR,
        hooks: Some(&HOOKS),
        ..mhgu_sdk::monster::MonsterEntity::new(&SPECIES)
    }],
    ..mhgu_sdk::monster::MonsterDefinition::DEFAULT
};

extern "C" fn register_species() {
    if REGISTERED.load(Ordering::Acquire) {
        return;
    }
    if let Err(error) = mhgu_sdk::monster::register(&DEFINITION) {
        forge::log::prelude::error!("shen-gaoren species: {error:?}");
        return;
    }
    if !rewards::register() {
        forge::log::prelude::error!("shen-gaoren: MRW1 registration failed");
        return;
    }
    if native::install() {
        // Publish shared services only after all trampolines and originals are ready.
        let eb = unsafe { mhgu_sdk::service::publish(BONES_V1, BONES_TAG, &BONES) };
        let ep = unsafe { mhgu_sdk::service::publish(PART_DAMAGE_V1, PART_DAMAGE_TAG, &PART_DAMAGE) };
        let eg = unsafe { mhgu_sdk::service::publish(BACK_RAY_V1, BACK_RAY_TAG, &BACK_RAY) };
        let ec = unsafe { mhgu_sdk::service::publish(BACK_GROUND_V1, BACK_GROUND_TAG, &BACK_GROUND) };
        let ed = unsafe { mhgu_sdk::service::publish(DAMAGE_END_V1, DAMAGE_END_TAG, &DAMAGE_END) };
        if eb && ep && eg && ec && ed {
            REGISTERED.store(true, Ordering::Release);
            forge::log::prelude::info!(
                "em019: EB01/EP01/EG01/EC01/ED01 ready (CommonLarge, 38 hooks, 4 vtables, 6 private slots, src={SOURCE_FINGERPRINT})"
            );
        } else {
            forge::log::prelude::error!(
                "shen-gaoren: shared service publish failed eb={eb} ep={ep} eg={eg} ec={ec} ed={ed}"
            );
        }

    }
}

extern "C" fn register_fortress() {
    if let Some(stages) = StageManager::current() {
        let names = [
            Some(c"砦"),
            Some(c"Fortress"),
            None,
            None,
            None,
            None,
            None,
            Some(c"砦"),
            Some(c"砦"),
        ];
        if let Err(error) = stages.register(FORTRESS, 7, names) {
            forge::log::prelude::error!("shen-gaoren stage: {error:?}");
        } else {
            MAP_READY.store(true, Ordering::Release);
        }
    }
}

extern "C" fn scene_check() {
    if !matches!(Scene::current(), Some(Scene::Quest(_))) {
        unsafe { native::shen_sdk_retire_if_absent(0) };
    }
}

mod ashen;
static ASH_READY: AtomicBool = AtomicBool::new(false);
// QST4 runs before manifest evaluation. Defer success and all unrelated quests to GU.
static MAP_READY: AtomicBool = AtomicBool::new(false);

extern "C" fn quest_guard(id: u32) -> mhgu_sdk::quest::UnlockDecision {
    use mhgu_sdk::quest::UnlockDecision;
    if (matches!(id, 10011580 | 11003127) && !MAP_READY.load(Ordering::Acquire))
        || (id == 10011580 && !REGISTERED.load(Ordering::Acquire))
        || (id == 11003127 && !ASH_READY.load(Ordering::Acquire)) {
        UnlockDecision::Locked
    } else {
        UnlockDecision::Native
    }
}

extern "C" fn bind() {
    if !mhgu_sdk::quest::QuestManager::current().is_some_and(|m| m.register_unlock(quest_guard).is_ok()) {
        forge::log::prelude::error!("QST4 registration failed");
        return;
    }
    register_species();
    if ashen::register() { ASH_READY.store(true, Ordering::Release); }
}

#[forge::entry]
fn start() {
    stage::when_ready(register_fortress);
    mhgu_sdk::monster::when_ready(bind);
    scene::when_ready(scene_check);
}

#[unsafe(no_mangle)]
unsafe extern "C" fn shen_sdk_mark_break(actor: u32, index: u32) {
    if let Some(mut ctx) = unsafe { MonsterContext::from_raw(actor) } {
        ctx.mark_broken_parts(1 << index);
    }
}
