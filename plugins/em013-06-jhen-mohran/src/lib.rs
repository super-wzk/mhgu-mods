#![no_std]
extern crate alloc;

use core::sync::atomic::{AtomicBool, AtomicU16, Ordering};
use mhgu_sdk::{
    monster::{
        MonsterKind,
        context::MonsterContext,
        species::{
            self, MonsterBase, ResourceSource, SpeciesDefinition, SpeciesIcon, SpeciesManager,
        },
    },
    particle,
    scene::{self, Scene},
    sound::bgm::{self, BattleBgmDecision, BgmManager, BgmTrack, RawDecision, TrackHandle},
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

const KIND: MonsterKind = MonsterKind(0x060d);
const HALLOWED_KIND: MonsterKind = MonsterKind(0x070d);
const BGM_STQR_PATH: &core::ffi::CStr = c"sound\\bgm\\jhen\\bgm_jhen_sdk";
const BGM_SEQ_SHIP: u16 = 0x09f4;
const BGM_SEQ_SHOWDOWN: u16 = 0x09f5;
const BGM_SEQ_HERO: u16 = 0x09f6;

unsafe extern "C" {
    static mut g_main_base: u32;
    fn jhen_prepare() -> bool;
    fn jhen_created(actor: u32, set_id: u32, revision: u32, is_hallowed: u32);
    fn jhen_on_leave_quest();
    fn jhen_fx_on_release(unit: u32);
    fn jhen_bgm_phase() -> u32;
    fn sand_matches(actor: u32) -> bool;
    fn sand_select(actor: u32, v: &mut u16) -> u32;
    fn sand_enter(actor: u32, peer: bool, v: u16) -> bool;
    fn sand_update(actor: u32) -> bool;
    fn sand_release(actor: u32);
}

#[unsafe(no_mangle)]
extern "C" fn jhen_scene_is_quest() -> u8 {
    u8::from(matches!(Scene::current(), Some(Scene::Quest(q)) if matches!(q.number(), 10011498 | 10011499)))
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
        path: c"GUI\\jhen\\species\\em013_06",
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

extern "C" fn created(ctx: &mut MonsterContext<'_>) {
    ensure_fx_observer();
    forge::log::prelude::info!("Jhen spawn {:x}", ctx.kind().0);
    let is_jhen = ctx.kind() == KIND && ctx.sub_kind() == 6;
    let is_hallowed = ctx.kind() == HALLOWED_KIND && ctx.sub_kind() == 7;
    if is_jhen || is_hallowed {
        let actor = ctx.actor_address();
        let sp = ctx.spawn();
        unsafe {
            if native_hooks::bind_private(actor) {
                jhen_created(
                    actor,
                    u32::from(sp.set_id),
                    u32::from(sp.revision),
                    u32::from(is_hallowed),
                );
            } else {
                forge::log::prelude::error!("jhen: CommonLarge private vtable binding failed");
                jhen_created(0, 0, 0, u32::from(is_hallowed));
            }
        }
    }
}

static REGISTERED: AtomicBool = AtomicBool::new(false);
static FX_OBSERVER_READY: AtomicBool = AtomicBool::new(false);
static BGM_READY: AtomicBool = AtomicBool::new(false);

extern "C" fn on_fx_release(unit: u32) {
    unsafe { jhen_fx_on_release(unit) };
}

fn ensure_fx_observer() {
    if !FX_OBSERVER_READY.load(Ordering::Acquire) && particle::observe_release(on_fx_release) {
        FX_OBSERVER_READY.store(true, Ordering::Release);
    }
}
static BGM_SHIP_HANDLE: AtomicU16 = AtomicU16::new(0);
static BGM_SHOWDOWN_HANDLE: AtomicU16 = AtomicU16::new(0);
static BGM_HERO_HANDLE: AtomicU16 = AtomicU16::new(0);

extern "C" fn select_jhen_bgm(kind: MonsterKind, _slot: u16) -> RawDecision {
    let valid = match Scene::current() {
        Some(Scene::Quest(q)) => {
            (kind == KIND && q.number() == 10011498)
                || (kind == HALLOWED_KIND && q.number() == 10011499)
        }
        _ => false,
    };
    if !valid {
        return BattleBgmDecision::Native.to_raw();
    }
    let raw = match unsafe { jhen_bgm_phase() } {
        1 => BGM_SHIP_HANDLE.load(Ordering::Acquire),
        2 => BGM_SHOWDOWN_HANDLE.load(Ordering::Acquire),
        3 => BGM_HERO_HANDLE.load(Ordering::Acquire),
        _ => return BattleBgmDecision::Native.to_raw(),
    };
    match TrackHandle::from_raw(raw) {
        Some(handle) => BattleBgmDecision::Track(handle).to_raw(),
        None => BattleBgmDecision::Native.to_raw(),
    }
}

extern "C" fn bind_bgm() {
    if BGM_READY.load(Ordering::Acquire) {
        return;
    }
    let Some(bgm) = BgmManager::current() else {
        return;
    };
    let ship = match bgm.register_track(BgmTrack::new(BGM_STQR_PATH, BGM_SEQ_SHIP)) {
        Ok(h) => h,
        Err(e) => {
            forge::log::prelude::error!("jhen BGM ship track failed: {e:?}");
            return;
        }
    };
    let showdown = match bgm.register_track(BgmTrack::new(BGM_STQR_PATH, BGM_SEQ_SHOWDOWN)) {
        Ok(h) => h,
        Err(e) => {
            forge::log::prelude::error!("jhen BGM showdown track failed: {e:?}");
            return;
        }
    };
    let hero = match bgm.register_track(BgmTrack::new(BGM_STQR_PATH, BGM_SEQ_HERO)) {
        Ok(h) => h,
        Err(e) => {
            forge::log::prelude::error!("jhen BGM hero track failed: {e:?}");
            return;
        }
    };
    BGM_SHIP_HANDLE.store(ship.virtual_sequence(), Ordering::Release);
    BGM_SHOWDOWN_HANDLE.store(showdown.virtual_sequence(), Ordering::Release);
    BGM_HERO_HANDLE.store(hero.virtual_sequence(), Ordering::Release);
    if let Err(e) = bgm.register_selector(KIND, select_jhen_bgm) {
        forge::log::prelude::error!("jhen BGM selector failed: {e:?}");
        return;
    }
    if let Err(e) = bgm.register_selector(HALLOWED_KIND, select_jhen_bgm) {
        forge::log::prelude::error!("hallowed jhen BGM selector failed: {e:?}");
        return;
    }
    BGM_READY.store(true, Ordering::Release);
    forge::log::prelude::info!(
        "Jhen 060D+070D BGM1 ready (ship={:#x}, showdown={:#x}, hero={:#x})",
        ship.virtual_sequence(),
        showdown.virtual_sequence(),
        hero.virtual_sequence(),
    );
}

extern "C" fn bind() {
    if REGISTERED.load(Ordering::Acquire) {
        return;
    }
    let Some(manager) = SpeciesManager::current() else {
        return;
    };
    if let Err(error) = manager.register(&SPECIES) {
        forge::log::prelude::error!("jhen species: {error:?}");
        return;
    }
    if let Err(error) = manager.register(&HALLOWED_SPECIES) {
        forge::log::prelude::error!("hallowed jhen species: {error:?}");
        return;
    }
    if rewards::register() != 0 {
        forge::log::prelude::error!("jhen part rewards unavailable");
        return;
    }
    if !native_hooks::install() {
        forge::log::prelude::error!("Jhen native callbacks unavailable");
        return;
    }
    ensure_fx_observer();
    forge::log::prelude::info!(
        "Jhen 060D+070D CommonLarge ready (61 global hooks, 8 CommonLarge private slots each, BGM1+MWS1+PUR1) [Jhen-CL04]"
    );
    REGISTERED.store(true, Ordering::Release);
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
    species::when_ready(bind);
    bgm::when_ready(bind_bgm);
    scene::when_ready(scene_check);
}

extern "C" fn register_map() {
    if let Some(mgr) = StageManager::current() {
        if let Err(e) = mgr.register(
            MapId(66),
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
            forge::log::prelude::error!("Jhen map 66 {e:?}");
        }
        if let Err(e) = mgr.register(
            MapId(67),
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
            forge::log::prelude::error!("Hallowed Jhen map 67 {e:?}");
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
extern "C" fn register_sand() {
    if !unsafe { RESCUE.register() } {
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
