/* The GU sound component also runs for non-hunter objects. Its +164
 * owner must be a known water player before any equipment lookup. */
static bool water_audio_owned(Cpu *c, uint32_t component, uint32_t site) {
    if (!component || (site == 0x4d75ec && !c->r[2])) return false;
    if (!s.actor_valid || !local_actor || !quest_active()) return false;
    if (site == 0x4d5e90 && !u8(component + 4)) return false;

    uint32_t actor = read32(component + 0x164);
    if (!actor) return false;
    if (actor == local_actor) {
        if (actor != s.actor || s.fault) return false;
    } else if (!water_room_remote(actor)) {
        return false;
    }
    if (site == 0x4d5e90) {
        unsigned state = u8(actor + 0xc) & 7;
        if (state != 1 && state != 2) return false;
    }
    return water_equipment_ref(actor) != 0;
}

static void water_audio_route(Cpu *c, uint32_t component, uint32_t site,
                              unsigned bit, GuestFn handler) {
    if (water_audio_owned(c, component, site)) {
        handler(c);
        return;
    }
    /* One record per site. Never inspect a rejected component for logging. */
    static unsigned reported;
    if (!(reported & bit) && entry_log) {
        reported |= bit;
        entry_log("[WaterAudio] native site=%08x lr=%08x component=%08x local=%08x\n",
                  site, c->r[14], component, local_actor);
    }
    original(c, MAIN + site);
}

static void water_audio_update_site(Cpu *c) {
    water_audio_route(c, c->r[0], 0x4d5e90, 1, water_weapon_audio_update_hook);
}
static void water_audio_clock_site(Cpu *c) {
    water_audio_route(c, c->r[0], 0x4d64a8, 2, water_weapon_audio_clock_hook);
}
static void water_audio_command_site(Cpu *c) {
    water_audio_route(c, c->r[1], 0x4d75ec, 4, water_weapon_audio_command_hook);
}
