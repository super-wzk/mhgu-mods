#![no_std]
extern crate alloc;

use core::sync::atomic::{AtomicBool, AtomicU8, Ordering};
use mhgu_sdk::{
    monster::{
        MonsterKind,
        context::MonsterContext,
        species::{
            MonsterBase, ResourceSource, SpeciesDefinition, SpeciesIcon,
        },
    },
    particle,
    scene::{self, Scene},
    sound::bgm,
    stage::{self, MapId, StageManager},
    weapon::{
        controller::{self, ControllerGroup, ExitReason, HunterController},
        style::Input,
    },
};

mod names;
mod native_hooks;
mod resources;
mod rewards;
mod shells;

const DAHREN_KIND: MonsterKind = MonsterKind(0x080d);
const KIND: MonsterKind = MonsterKind(0x0a0d);
const HALLOWED_KIND: MonsterKind = MonsterKind(0x070d);
const BGM_STQR_PATH: &core::ffi::CStr = c"sound\\bgm\\jhen\\bgm_jhen_sdk";
const BGM_SEQ_SHIP: u32 = 0x09f4;
const BGM_SEQ_SHOWDOWN: u32 = 0x09f5;
const BGM_SEQ_HERO: u32 = 0x09f6;

unsafe extern "C" {
    static mut g_main_base: u32;
    fn jhen_prepare() -> bool;
    fn jhen_created(actor: u32, set_id: u32, revision: u32, variant: u32);
    fn jhen_on_leave_quest();
    fn jhen_fx_on_release(unit: u32);
    fn jhen_bgm_phase() -> u32;
    fn dh_music_phase(set_id: u32) -> u32;
    fn sand_matches(actor: u32) -> bool;
    fn sand_select(actor: u32, v: &mut u16) -> u32;
    fn sand_enter(actor: u32, peer: bool, v: u16) -> bool;
    fn sand_update(actor: u32) -> bool;
    fn sand_release(actor: u32);
}

#[unsafe(no_mangle)]
extern "C" fn jhen_scene_is_quest() -> u8 {
    u8::from(matches!(Scene::current(), Some(Scene::Quest(q)) if matches!(q.number(), 10011497 | 10011498 | 10011499)))
}

static SPECIES: SpeciesDefinition = SpeciesDefinition {
    id: KIND,
    base: MonsterBase::CommonLarge,
    resources: ResourceSource::Native {
        base: MonsterKind(0x0d),
        overrides: resources::RESOURCES,
    },
    name: names::NAME,
    icon: SpeciesIcon::Texture {
        code: 6066,
        path: c"GUI\\jhen\\species\\em013_10",
    },
    hunter_rank_points: None,
    alerts_hunters: None,
    on_create: Some(created),
};

static HALLOWED_SPECIES: SpeciesDefinition = SpeciesDefinition {
    id: HALLOWED_KIND,
    base: MonsterBase::CommonLarge,
    resources: ResourceSource::Native {
        base: MonsterKind(0x0d),
        overrides: resources::HALLOWED_RESOURCES,
    },
    name: names::HALLOWED_NAME,
    icon: SpeciesIcon::Texture {
        code: 6067,
        path: c"GUI\\jhen\\species\\em013_07",
    },
    hunter_rank_points: None,
    alerts_hunters: None,
    on_create: Some(created),
};

static DAHREN_SPECIES: SpeciesDefinition = SpeciesDefinition {
    id: DAHREN_KIND,
    base: MonsterBase::CommonLarge,
    resources: ResourceSource::Native {
        base: MonsterKind(0x0d),
        overrides: resources::DAHREN_RESOURCES,
    },
    name: names::DAHREN_NAME,
    icon: SpeciesIcon::Texture {
        code: 6068,
        path: c"GUI\\jhen\\species\\em013_08",
    },
    hunter_rank_points: None,
    alerts_hunters: None,
    on_create: Some(created),
};

extern "C" fn created(ctx: &mut MonsterContext<'_>) {
    ensure_fx_observer();
    forge::log::prelude::info!("Jhen spawn {:x}", ctx.kind().0);
    let is_jhen = ctx.kind() == KIND && ctx.sub_kind() == 10;
    let is_hallowed = ctx.kind() == HALLOWED_KIND && ctx.sub_kind() == 7;
    let is_dahren = ctx.kind() == DAHREN_KIND && ctx.sub_kind() == 8
        && matches!(Scene::current(), Some(Scene::Quest(q)) if q.number()==10011497);
    let variant = if is_dahren { 2 } else { u32::from(is_hallowed) };
    if is_jhen || is_hallowed || is_dahren {
        let actor = ctx.actor_address();
        let sp = ctx.spawn();
        unsafe {
            if native_hooks::bind_private(actor) {
                jhen_created(
                    actor,
                    u32::from(sp.set_id),
                    u32::from(sp.revision),
                    variant,
                );
            } else {
                forge::log::prelude::error!("jhen: CommonLarge private vtable binding failed");
                jhen_created(0, 0, 0, variant);
            }
        }
    }
}

static MAP_READY: AtomicU8 = AtomicU8::new(0);
static READY: AtomicU8 = AtomicU8::new(0);
static RESCUE_READY: AtomicBool = AtomicBool::new(false);
static FX_OBSERVER_READY: AtomicBool = AtomicBool::new(false);

extern "C" fn on_fx_release(unit: u32) {
    shells::released(unit);
    unsafe { jhen_fx_on_release(unit) };
}

fn ensure_fx_observer() {
    if !FX_OBSERVER_READY.load(Ordering::Acquire) && particle::observe_release(on_fx_release) {
        FX_OBSERVER_READY.store(true, Ordering::Release);
    }
}

fn select_jhen_bgm(quest: u32) -> u32 {
    if !matches!(Scene::current(), Some(Scene::Quest(q)) if q.number() == quest) {
        return bgm::NO_OVERRIDE;
    }
    match unsafe { jhen_bgm_phase() } {
        1 => BGM_SEQ_SHIP,
        2 => BGM_SEQ_SHOWDOWN,
        3 => BGM_SEQ_HERO,
        _ => bgm::NO_OVERRIDE,
    }
}

extern "C" fn ship(_: u16) -> u32 { select_jhen_bgm(10011498) }
extern "C" fn hallowed(_: u16) -> u32 { select_jhen_bgm(10011499) }

// MH4U 30E4E4, STQ rows 11..13. BBG1 owns bank 4 and the GU
// fallback. Only return inner STQR IDs, never a virtual BGM1 handle.
const DAHREN_BGM: &core::ffi::CStr = c"sound\\bgm\\dahren\\bgm_dh68";
extern "C" fn dahren(set_id: u16) -> u32 {
    if !matches!(Scene::current(), Some(Scene::Quest(q)) if q.number() == 10011497) {
        return bgm::NO_OVERRIDE;
    }
    match unsafe { dh_music_phase(u32::from(set_id)) } {
        1 => 0x0d68,
        2 => 0x0d69,
        3 => 0x0d6a,
        _ => bgm::NO_OVERRIDE,
    }
}

static JHEN: mhgu_sdk::monster::MonsterDefinition = mhgu_sdk::monster::MonsterDefinition {
    entities: &[mhgu_sdk::monster::MonsterEntity::new(&SPECIES)],
    ..mhgu_sdk::monster::MonsterDefinition::DEFAULT
};
static HALLOWED: mhgu_sdk::monster::MonsterDefinition = mhgu_sdk::monster::MonsterDefinition {
    entities: &[mhgu_sdk::monster::MonsterEntity::new(&HALLOWED_SPECIES)],
    ..mhgu_sdk::monster::MonsterDefinition::DEFAULT
};
static DAHREN: mhgu_sdk::monster::MonsterDefinition = mhgu_sdk::monster::MonsterDefinition {
    entities: &[mhgu_sdk::monster::MonsterEntity {
        ..mhgu_sdk::monster::MonsterEntity::new(&DAHREN_SPECIES)
    }],
    ..mhgu_sdk::monster::MonsterDefinition::DEFAULT
};

// QST4 runs before manifest evaluation. Defer success and all unrelated quests to GU.
extern "C" fn quest_guard(id: u32) -> mhgu_sdk::quest::UnlockDecision {
    use mhgu_sdk::quest::UnlockDecision;
    let bit = match id {
        10011498 => 1, 10011499 => 2, 10011497 => 4,
        _ => return UnlockDecision::Native,
    };
    if MAP_READY.load(Ordering::Acquire) & bit == 0
        || READY.load(Ordering::Acquire) & bit == 0
        || !FX_OBSERVER_READY.load(Ordering::Acquire)
        || !RESCUE_READY.load(Ordering::Acquire) {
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
    let mut registered = 0u8;
    for (bit, definition, reward) in [
        (1, &JHEN, rewards::register as fn() -> i32),
        (2, &HALLOWED, rewards::register_hallowed as fn() -> i32),
        (4, &DAHREN, rewards::register_dahren as fn() -> i32),
    ] {
        if let Err(error) = mhgu_sdk::monster::register(definition) {
            forge::log::prelude::error!("Sand ship species bit {bit}: {error:?}");
            continue;
        }
        let code = reward();
        if code != 0 {
            forge::log::prelude::error!("Sand ship rewards bit {bit}: {code}");
            continue;
        }
        registered |= bit;
    }
    if registered == 0 { return; }
    if !native_hooks::install() {
        forge::log::prelude::error!("Jhen native callbacks unavailable");
        return;
    }
    ensure_fx_observer();
    let mut ready = u8::from(registered & 1 != 0 && bgm::register(KIND, BGM_STQR_PATH, ship));
    ready |= u8::from(registered & 2 != 0 && bgm::register(HALLOWED_KIND, BGM_STQR_PATH, hallowed)) << 1;
    ready |= u8::from(registered & 4 != 0 && bgm::register(DAHREN_KIND, DAHREN_BGM, dahren)) << 2;
    READY.store(ready, Ordering::Release);
    forge::log::prelude::info!("Jhen species/rewards/BGM mask (0A0D=1 070D=2 080D=4): {ready}");
}

extern "C" fn scene_check() {
    ensure_fx_observer();
    if !matches!(Scene::current(), Some(Scene::Quest(_))) {
        unsafe { jhen_on_leave_quest() };
    }
}

#[allow(clippy::not_unsafe_ptr_arg_deref)]
#[forge::entry]
fn start() {
    forge::log::prelude::info!(concat!(
        "JHEN_SRC_",
        env!("JHEN_SOURCE_FINGERPRINT"),
        "_END"
    ));
    unsafe {
        g_main_base = forge::mem::text_addr();
    }
    assert!(unsafe { jhen_prepare() });
    stage::when_ready(register_map);
    controller::when_ready(register_sand);
    mhgu_sdk::monster::when_ready(bind);
    scene::when_ready(scene_check);
}

extern "C" fn register_map() {
    if let Some(mgr) = StageManager::current() {
        if let Err(e) = mgr.register(
            MapId(56),
            3,
            [
                Some(c"大砂漠"),
                Some(c"Great Desert"),
                None,
                None,
                None,
                None,
                None,
                Some(c"大沙漠"),
                Some(c"大沙漠"),
            ],
        ) {
            forge::log::prelude::error!("Jhen map 56 {e:?}");
        } else {
            MAP_READY.fetch_or(1, Ordering::Release);
        }
        if let Err(e) = mgr.register(
            MapId(57),
            3,
            [
                Some(c"大砂漠〈夜〉"),
                Some(c"Great Desert (Night)"),
                None,
                None,
                None,
                None,
                None,
                Some(c"大沙漠〈夜〉"),
                Some(c"大沙漠（夜）"),
            ],
        ) {
            forge::log::prelude::error!("Hallowed Jhen map 57 {e:?}");
        } else {
            MAP_READY.fetch_or(2, Ordering::Release);
        }
        if let Err(e) = mgr.register(
            MapId(58),
            3,
            [
                Some(c"大砂漠"),
                Some(c"Great Desert"),
                None,
                None,
                None,
                None,
                None,
                Some(c"大沙漠"),
                Some(c"大沙漠"),
            ],
        ) {
            forge::log::prelude::error!("Dahren map 58 {e:?}");
        } else {
            MAP_READY.fetch_or(4, Ordering::Release);
        }
    }
}

unsafe extern "C" fn update(p: u32, _: &Input) -> u32 {
    if unsafe { sand_update(p) } {
        0
    } else {
        controller::FINISH
    }
}
unsafe extern "C" fn exit(p: u32, _: ExitReason) {
    unsafe { sand_release(p) }
}
static GROUP: ControllerGroup = ControllerGroup {
    matches: Some(sand_matches),
    select: Some(sand_select),
    ..ControllerGroup::new(0x4a48454e, 1)
};
static RESCUE: HunterController = HunterController {
    slot: 0x86d1,
    enter: Some(sand_enter),
    ..HunterController::new(&GROUP, 0x86d1, update, exit)
};
#[unsafe(no_mangle)]
unsafe extern "C" fn dh_sand_landed(actor: u32) {
    let mut value = 0;
    if unsafe { sand_select(actor, &mut value) } == u32::from(RESCUE.slot) {
        // The SDK still owns eligibility, forced actions and slot acceptance.
        unsafe { RESCUE.start(actor, value); }
    }
}
extern "C" fn register_sand() {
    if unsafe { RESCUE.register() } {
        RESCUE_READY.store(true, Ordering::Release);
    } else {
        forge::log::prelude::error!("Jhen rescue registration failed");
    }
}

#[unsafe(no_mangle)]
extern "C" fn jhen_sinf(x: f32) -> f32 {
    libm::sinf(x)
}
#[unsafe(no_mangle)]
extern "C" fn jhen_cosf(x: f32) -> f32 {
    libm::cosf(x)
}
#[unsafe(no_mangle)]
extern "C" fn jhen_atan2f(y: f32, x: f32) -> f32 {
    libm::atan2f(y, x)
}
#[unsafe(no_mangle)]
extern "C" fn jhen_floorf(x: f32) -> f32 {
    libm::floorf(x)
}
#[unsafe(no_mangle)]
extern "C" fn jhen_hypotf(x: f32, y: f32) -> f32 {
    libm::hypotf(x, y)
}
#[unsafe(no_mangle)]
pub extern "C" fn jhen_sqrtf(x: f32) -> f32 {
    libm::sqrtf(x)
}
// Keep the same ABI as the other C -> Rust math bridges, including the return.
#[unsafe(no_mangle)]
pub extern "C" fn jhen_fmaf(x: f32, y: f32, z: f32) -> f32 {
    libm::fmaf(x, y, z)
}
#[unsafe(no_mangle)]
extern "C" fn jhen_fmodf(x: f32, y: f32) -> f32 {
    libm::fmodf(x, y)
}
#[unsafe(no_mangle)]
extern "C" fn jhen_lroundf(x: f32) -> i32 {
    libm::roundf(x) as i32
}
#[unsafe(no_mangle)]
unsafe extern "C" fn jhen_alloc(n: usize) -> *mut u8 {
    unsafe { alloc::alloc::alloc_zeroed(core::alloc::Layout::from_size_align(n, 4).unwrap()) }
}
#[unsafe(no_mangle)]
unsafe extern "C" fn jhen_free(p: *mut u8, n: usize) {
    unsafe { alloc::alloc::dealloc(p, core::alloc::Layout::from_size_align(n, 4).unwrap()) }
}

#[unsafe(no_mangle)]
extern "C" fn jhen_status(kind: u32, id: u32, a: u32, b: u32, c: u32, d: u32) {
    forge::log::prelude::info!(
        "[Jhen-CL02] event={} id={} data={:x},{:x},{:x},{:x}",
        kind,
        id,
        a,
        b,
        c,
        d
    );
}
#[unsafe(no_mangle)]
extern "C" fn jhen_prop_report(area: u32, slot: u32, hit: u32) {
    forge::log::prelude::info!(
        "[Jhen-CL02] area={} slot={} resolved={}",
        area,
        slot,
        hit
    );
}
#[unsafe(no_mangle)]
extern "C" fn jhen_draw_report(
    area: u32,
    motion: u32,
    flags: u32,
    mask: u32,
    scale: u32,
    alpha: u32,
    x: u32,
    y: u32,
    z: u32,
) {
    forge::log::prelude::info!(
        "[Jhen-CL02] area/actor/old/draw={:08x} wanted/live={:08x} flags={:x} parts={:x} scale={:x} alpha={:x} pos={:x},{:x},{:x}",
        area,
        motion,
        flags,
        mask,
        scale,
        alpha,
        x,
        y,
        z
    );
}
#[unsafe(no_mangle)]
unsafe extern "C" fn jhen_trace_report(ptr: *const [u32; 16]) {
    let v = unsafe { &*ptr };
    forge::log::prelude::info!(
        "[JCL02] {} {} {:x} {:x} {:x} {:x} {:x} {:x} {:x} {:x} {:x} {:x} {:x} {:x} {:x} {:x}",
        v[0],
        v[1],
        v[2],
        v[3],
        v[4],
        v[5],
        v[6],
        v[7],
        v[8],
        v[9],
        v[10],
        v[11],
        v[12],
        v[13],
        v[14],
        v[15]
    );
}
