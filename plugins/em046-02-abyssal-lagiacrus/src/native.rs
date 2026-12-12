use mhgu_sdk::{
    monster::context::MonsterContext,
    weapon::{EquippedWeapon, registry::WeaponRegistry, controller::{self, CameraLens, ControllerGroup, HunterController, ExitReason}, style::{Input, particle}},
};

unsafe extern "C" {
    fn ce_install() -> bool;
    fn ce_particle_release(unit: u32);
    fn abyssal_hunter_install() -> bool;
    fn abyssal_quest_access_install() -> bool;
    fn abyssal_monster_install() -> bool;
    fn abyssal_monster_bind_destructors(actor: u32) -> bool;
    fn swim_matches(actor: u32) -> bool;
    fn swim_select(actor: u32, value: &mut u16) -> u32;
    fn swim_enter(actor: u32, peer: bool, value: u16) -> bool;
    fn swim_resume(actor: u32, peer: bool, value: u16) -> bool;
    fn swim_update(actor: u32, input: &Input) -> u32;
    fn swim_exit(actor: u32, reason: ExitReason);
    fn swim_keep(actor: u32, group: u16, slot: u16) -> bool;
    fn swim_row(actor: u32, index: u32) -> *const [u32;14];
    fn swim_factor(actor: u32, contact: u32) -> f32;
    fn swim_lens(actor: u32, elapsed: f32, lens: &mut CameraLens);
    fn swim_offset(actor: u32, elapsed: f32, eye: *const [f32;3]) -> f32;
    fn swim_yaw(actor: u32) -> i32;
    fn abyssal_hunter_particle_released(unit: u32);
    fn abyssal_monster_particle_released(unit: u32);
}

static WATER: ControllerGroup = ControllerGroup {
    matches: Some(swim_matches), select: Some(swim_select),
    ..ControllerGroup::new(u32::from_le_bytes(*b"M062"), 10)
};
static SWIM: HunterController = HunterController {
    slot: 0x81e0, enter: Some(swim_enter), resume: Some(swim_resume),
    keep_native: Some(swim_keep), attack_row: Some(swim_row), physical_factor: Some(swim_factor),
    camera_lens: Some(swim_lens), camera_offset: Some(swim_offset), camera_yaw: Some(swim_yaw),
    ..HunterController::new(&WATER, 1, swim_update, swim_exit)
};

use core::sync::atomic::{AtomicU32, Ordering};
static QUESTS: AtomicU32 = AtomicU32::new(0);
pub(super) fn ready(bit: u32) { QUESTS.fetch_or(bit, Ordering::Release); }
#[unsafe(no_mangle)]
extern "C" fn water_ready(qid: u32) -> bool {
    let bit = match qid { 10011582 => 1, 10011586 => 2, 10011583 => 4, _ => 0 };
    QUESTS.load(Ordering::Acquire) & bit != 0
}

#[unsafe(no_mangle)]
extern "C" fn abyssal_equipped_weapon() -> u32 {
    match WeaponRegistry::current().and_then(|registry| registry.equipped()) {
        Some(EquippedWeapon::Native(kind)) => u32::from(kind.gu_id()),
        Some(EquippedWeapon::Custom(id)) => id.style_key(),
        None => u32::MAX,
    }
}

#[unsafe(no_mangle)]
extern "C" fn abyssal_water_weapon_allowed() -> bool {
    matches!(abyssal_equipped_weapon(), 0..=4 | 6..=12)
}

extern "C" fn particle_released(unit: u32) {
    unsafe {
        ce_particle_release(unit);
        abyssal_monster_particle_released(unit);
        abyssal_hunter_particle_released(unit);
    }
}

pub(super) extern "C" fn on_create(context: &mut MonsterContext<'_>) {
    if !unsafe { abyssal_monster_bind_destructors(context.actor_address()) } {
        forge::log::prelude::error!("abyssal-water: private destructor binding failed");
    }
}

extern "C" fn install() {
    if !particle::observe_release(particle_released) || !unsafe {
        abyssal_quest_access_install() && SWIM.register() && abyssal_hunter_install() && abyssal_monster_install()
    } {
        forge::log::prelude::error!("abyssal-water: native controller initialization failed");
        return;
    }
    if unsafe { ce_install() } {
        super::ceadeus::enable();
    } else {
        forge::log::prelude::error!("ceadeus: skipped species registration after hook failure");
    }
    super::vortex::register();
    mhgu_sdk::stage::when_ready(super::register_ruins);
}

pub(super) fn start() {
    controller::when_ready(install);
}
