use mhgu_sdk::{
    monster::context::MonsterContext,
    weapon::{EquippedWeapon, registry::WeaponRegistry, style::{handoff::{self, Handler}, particle}},
};

unsafe extern "C" {
    fn abyssal_hunter_install() -> bool;
    fn abyssal_quest_access_install() -> bool;
    fn abyssal_monster_install() -> bool;
    fn abyssal_monster_bind_destructors(actor: u32) -> bool;
    fn abyssal_hunter_poll(actor: u32);
    fn abyssal_hunter_dispatch(actor: u32, original: u32) -> u32;
    fn abyssal_hunter_weapon_dispatch(actor: u32, original: u32) -> u32;
    fn abyssal_hunter_pack(packet: u32, actor: u32, flags: u32, original: u32) -> u32;
    fn abyssal_hunter_owns_packet(actor: u32, group: u16, slot: u16) -> bool;
    fn abyssal_hunter_unpack(packet: u32, actor: u32, original: u32) -> u32;
    fn abyssal_hunter_departure(actor: u32);
    fn abyssal_hunter_destroy(actor: u32);
    fn abyssal_hunter_shared_call(site: u32, original: u32, r0: u32, r1: u32, r2: u32, r3: u32) -> u64;
    fn abyssal_hunter_particle_released(unit: u32);
    fn abyssal_monster_particle_released(unit: u32);
}

static HANDLER: Handler = Handler {
    group: 16,
    slot: 0x81e0,
    packet_group: 0xc5a5,
    poll: abyssal_hunter_poll,
    dispatch: abyssal_hunter_dispatch,
    weapon_dispatch: abyssal_hunter_weapon_dispatch,
    pack: abyssal_hunter_pack,
    owns_packet: abyssal_hunter_owns_packet,
    unpack: abyssal_hunter_unpack,
    peer_departure: abyssal_hunter_departure,
    destroy: abyssal_hunter_destroy,
    shared_call: abyssal_hunter_shared_call,
};

#[unsafe(no_mangle)]
extern "C" fn abyssal_handoff_begin(actor: u32) -> bool {
    unsafe { HANDLER.begin(actor) }
}
#[unsafe(no_mangle)]
extern "C" fn abyssal_handoff_commit(actor: u32) -> bool {
    unsafe { HANDLER.commit(actor) }
}
#[unsafe(no_mangle)]
extern "C" fn abyssal_handoff_release(actor: u32) {
    unsafe { HANDLER.release(actor) }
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
        HANDLER.register() && abyssal_hunter_install() && abyssal_monster_install() && abyssal_quest_access_install()
    } {
        forge::log::prelude::error!("abyssal-water: native controller initialization failed");
        return;
    }
    mhgu_sdk::stage::when_ready(super::register_ruins);
    super::vortex::register();
    mhgu_sdk::monster::species::when_ready(super::register_abyssal);
}

pub(super) fn start() {
    handoff::when_ready(install);
}
