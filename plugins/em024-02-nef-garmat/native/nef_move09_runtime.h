/* Original transition: 1002D9CD0(Cat7:49) -> 1002E30B0 ->
 * 1002E1CBC(0), motion202. Old #09/218 is Cat7:43, not this state entry.
 * Reuse #05's verified 202 HDE, 17 XFS events, ESP and persistent092/093.
 * Native acceptance commits the source state entry, never a refused request. */
static void start_move09(Cpu *c, uint32_t actor, uint32_t rec,
                         uint16_t serial, uint8_t cat, uint8_t act) {
    uint32_t epoch = g_nef.motion_epoch;
    guest_call_motion(c, RVA_SET_MOTION, actor, NEF_MOT_NOVA_COMBO, 4.0f, 0.0f);
    if (epoch == g_nef.motion_epoch || read16(actor + 0x4b4u) != NEF_MOT_NOVA_COMBO) return;
    move05_release(c, actor);
    if (g_move05.owner != actor) move05_forget(c);
    g_move05.owner = actor;
    g_move05.channel = read32(actor + 0xb624u);
    memset(&g_act, 0, sizeof(g_act));
    g_act.active = true;
    g_act.source_move09 = true;
    g_act.source_arc_channel = g_move05.channel;
    g_act.actor = actor; g_act.serial = serial; g_act.cat = cat; g_act.act = act;
    g_act.kind = NEF_CUST_PHASE2_TRANS; g_act.owned_motion = NEF_MOT_NOVA_COMBO;
    write8(rec + 0x1a1u, 1u);
    guest_call4(c, RVA_SET_TARGET_MODE, actor, 0u, 0u, 0u);
    disarm_nef_hitboxes(c, actor);
    /* Source state producer sets +37B8=1,+37FC=1 before handler startup.
     * Source +37B8 getters feed the 1.2 clock and 1.4 attack multiplier.
     * B45 distinguishes raising (bit2) from completed (bit1); the source
     * node masks now preserve that split instead of merging all blue meshes. */
    g_nef.move05_raised = true; g_nef.move05_raise_step = 1u;
    g_nef.phase = NEF_PHASE_AWAKENED;
    g_nef.tail_crystal_attached = true;
    g_nef.pending_phase2_trans = false;
    sync_nef_vis_mask(actor);
    set_nef_motion_speed(c, actor, 1.0f);
    /* Source slot0 HTD37 roar, slot1 HTD36 burst, using accepted #05 rows. */
    arm_nef_hitbox(c, actor, 54u, 53u, 0u, true);
}
static void tick_move09(Cpu *c, uint32_t actor) {
    if (g_nef.move05_raise_step && move05_cross(c, actor, 180.0f)) {
        g_nef.move05_raise_step = 0u;
        sync_nef_vis_mask(actor);
    }
    if (readf32(actor + 0x500u) >= 15.0f &&
        guest_call4(c, RVA_IS_MOTION_END, actor, 0u, 0u, 0u) == 1u)
        end_nef_custom_action(c, actor);
}
