/* Shared GU callbacks also run outside the water controller. Only check
 * equipment after confirming a bound hunter. The guest reserves [0, 64 KiB).
 * Alignment and range checks are not a substitute for owner identity. */
static uint32_t water_equipment_ref(uint32_t actor) {
    uint32_t eq = read32(actor + 0x13c4);
    return eq >= 0x10000u && eq <= (UINT32_MAX - 0x4d7u) && !(eq & 3u) ? eq : 0;
}

static bool water_local_swimmer(uint32_t actor) {
    return actor && actor == local_actor && owned(actor) && quest_active();
}

/* The entry site owns the original trampoline. An equipment change can
 * decline the water override but must never choose another original. */
static bool water_gunner_matches(uint32_t actor, unsigned expected) {
    if (!water_local_swimmer(actor) || !water_lbg_active()) return false;
    uint32_t eq = water_equipment_ref(actor);
    return eq && u8(eq + 0x4d4) == expected;
}

static void water_gunner_close(Cpu *c, uint32_t site, unsigned kind) {
    if (water_gunner_matches(c->r[0], kind) && water_lbg_host_state(c->r[0])) {
        c->r[0] = 0;
        return;
    }
    original(c, MAIN + site);
}

static void water_gunner_select(Cpu *c, uint32_t site, unsigned kind) {
    uint32_t actor = c->r[0];
    if (c->r[14] == MAIN + 0x2fe358 && !c->r[1] &&
        water_gunner_matches(actor, kind) && private_action(actor)) {
        c->r[0] = water_lbg_selection_locked();
        return;
    }
    original(c, MAIN + site);
}

static void water_gunner_muzzle(Cpu *c, uint32_t site, unsigned kind) {
    uint32_t actor = c->r[0];
    if (!water_gunner_matches(actor, kind)) {
        original(c, MAIN + site);
        return;
    }
    WaterLbgNativePoseSaved saved = water_lbg_native_pose_install(actor, true);
    original(c, MAIN + site);
    water_lbg_native_pose_restore(actor, saved);
}

static void water_hbg_close_site(Cpu *c)  { water_gunner_close(c, 0x1188b94, 4); }
static void water_lbg_close_site(Cpu *c)  { water_gunner_close(c, 0x1195498, 6); }
static void water_hbg_muzzle_site(Cpu *c) { water_gunner_muzzle(c, 0x11891fc, 4); }
static void water_lbg_muzzle_site(Cpu *c) { water_gunner_muzzle(c, 0x1195e38, 6); }
static void water_hbg_select_site(Cpu *c) { water_gunner_select(c, 0x1189ee4, 4); }
static void water_lbg_select_site(Cpu *c) { water_gunner_select(c, 0x1196cd8, 6); }

static void water_ammo_owner_site(Cpu *c) {
    if ((c->r[1] & 0x100000) && water_gunner_matches(c->r[0], 4))
        water_hbg_host_ammo_flags_hook(c);
    else
        original(c, MAIN + 0x2a3018);
}

static void water_attachment_owner_site(Cpu *c) {
    uint32_t actor = c->r[0];
    if (actor && s.actor_valid && local_actor && quest_active() &&
        (actor == local_actor ? owned(actor) :
         water_lbg_net_remote(actor) || water_sns_net_remote(actor)) &&
        water_equipment_ref(actor)) {
        water_weapon_attachment_hook(c);
        return;
    }
    original(c, MAIN + 0x288738);
}

/* GU 1720D4 receives the attacker as argument five. Match the same peer
 * records used by the DB/LS hit handlers before reading any hunter field. */
static bool water_hit_owner(uint32_t actor) {
    if (!actor) return false;
    if (actor == local_actor) return owned(actor);
    WaterDbPeer *dual = water_db_peer(actor, false);
    if (dual && dual->active) return true;
    WaterLsPeer *sword = water_ls_peer(actor, false);
    return sword && sword->active;
}

static void water_hit_owner_site(Cpu *c) {
    if (s.actor_valid && local_actor && quest_active() && c->r[13]) {
        uint32_t actor = read32(c->r[13]);
        if (water_hit_owner(actor) && water_equipment_ref(actor)) {
            water_room_hit_hook(c);
            return;
        }
    }
    original(c, MAIN + 0x1720d4);
}
