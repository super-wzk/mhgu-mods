/* XR Cat7:41 / 1002E0374:212(start10,blend16) ->213. Shell001
 * 132/133 launches along local X. 1041/2041 resolve to041 mask1/2;
 * the authored world effect stays at its launch pose, independently of hit shells. */
#define NEF_MOVE14_CHARGE 0x0236u
#define NEF_MOVE14_RELEASE 0x0237u

static void start_move14(Cpu *c, uint32_t actor, uint32_t rec, uint16_t serial, uint8_t cat, uint8_t act) {
    uint32_t epoch = g_nef.motion_epoch;
    guest_call_motion(c, RVA_SET_MOTION, actor, NEF_MOVE14_CHARGE, 16.0f, 10.0f);
    if (epoch == g_nef.motion_epoch || read16(actor + 0x4b4u) != NEF_MOVE14_CHARGE) return;
    if (g_nef.phase == NEF_PHASE_AWAKENED) {
        if (g_move05.owner != actor) move05_forget(c);
        g_move05.owner = actor;
        g_move05.channel = read32(actor + 0xb624u);
        g_nef.move05_raised = true;
        g_nef.move05_raise_step = 0u;
        sync_nef_vis_mask(actor);
    }
    memset(&g_act, 0, sizeof(g_act));
    g_act.active = true;
    g_act.source_move14 = true;
    g_act.kind = NEF_CUST_CRYSTAL_BEAM;
    g_act.actor = actor; g_act.serial = serial; g_act.cat = cat; g_act.act = act;
    g_act.owned_motion = NEF_MOVE14_CHARGE;
    g_act.source_arc_channel = read32(actor + 0xb624u);
    write8(rec + 0x1a1u, 1u);
    guest_call4(c, RVA_SET_TARGET_MODE, actor, 0u, 0u, 0u);
    disarm_nef_hitboxes(c, actor);
    set_nef_motion_speed(c, actor, 1.0f);
    arm_nef_hitbox(c, actor, 59u, 60u, 0u, true);
}

static void tick_move14(Cpu *c, uint32_t actor) {
    float cur = readf32(actor + 0x500u);
    if (g_act.stage == 0u) {
        if (!(g_act.flags & 1u) && move05_cross(c, actor, 130.0f)) {
            g_act.flags |= 1u;
            uint16_t root_yaw = read16(actor + 0xfecu);
            float angle = (float)root_yaw * (6.2831853071795864769f / 65536.0f);
            float sy = sinf(angle), cy = cosf(angle);
            float rx = readf32(actor + 0x40u), ry = readf32(actor + 0x44u), rz = readf32(actor + 0x48u);
            bool raised = g_nef.move05_raised;
            for (unsigned i = 0u; i < 2u; i++) {
                float lx = i ? -150.0f : 150.0f;
                uint16_t yaw = (uint16_t)(root_yaw + (i ? 32768u : 0u));
                float sign = i ? -1.0f : 1.0f;
                /* Source full velocity65/70 uses half-unit dt. GU shell
                 * integration consumes full dt, hence32.5/35 along localX. */
                float speed = raised ? 35.0f : 32.5f;
                spawn_nef_shell00_ex(c, actor, raised ? 13u : 12u,
                    rx + cy * lx + sy * 400.0f, ry, rz - sy * lx + cy * 400.0f,
                    sign * cy * speed, 0.0f, -sign * sy * speed, 0u, yaw, 1.0f, 0.0f);
            }
            if (raised) move07_play_root_se(c, actor, 10086u);
        }
        /* XR mode1 consumes the actual wrapped pair. GU recomputes current+
         * delta and can round just BELOW172 while its animation already wrapped
         * to110 (observed170.7999878 +1.2). Preserve that source wrap event. */
        if (!(g_act.flags & 2u) && (move05_frame_test(c, actor, 172.0f, 0x0b0a48u) ||
            readf32(actor + 0x4fcu) < cur)) g_act.flags |= 2u;
        if (g_act.flags & 2u) {
            uint32_t epoch = g_nef.motion_epoch;
            guest_call_motion(c, RVA_SET_MOTION, actor, NEF_MOVE14_RELEASE, 4.0f, 0.0f);
            if (epoch == g_nef.motion_epoch || read16(actor + 0x4b4u) != NEF_MOVE14_RELEASE) return;
            g_act.owned_motion = NEF_MOVE14_RELEASE;
            g_act.stage = 1u;
        }
        return;
    }
    if (cur >= 15.0f && guest_call4(c, RVA_IS_MOTION_END, actor, 0u, 0u, 0u) == 1u)
        end_nef_custom_action(c, actor);
}
