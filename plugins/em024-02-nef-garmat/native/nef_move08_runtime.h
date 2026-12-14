/* MHXR Cat7:37/59 -> 1002DF428(variant0/1): A06 and A07.
 * Reuse native paired sequences, clocks, predicates, HDE and full020. */
static bool g_a07_raised_selection;
#define NEF_MOVE08_PRIMARY 0x0240u
#define NEF_MOVE08_SECONDARY 0x0241u
#define NEF_MOVE08_HDE 57u
#define NEF_MOVE08_HDE_RAISED 58u

static void move08_tail_se(Cpu *c, uint32_t actor) {
    /* Same verified sGSound world-request ABI as move07_play_root_se,
     * but source75 is located at tail144, not the owner origin. */
    float x, y, z;
    if (!get_nef_joint_world_pos(actor, 144u, &x, &y, &z)) return;
    uint32_t manager = read32(MAIN + 0x1896f5cu), resource = read32(actor + 4748u);
    GuestFn fn = lookup(MAIN + 0x4ee980u);
    if (!manager || !resource || !fn || g_in_guest_call || c->r[13] < 0x12000u) return;
    Cpu saved = *c;
    uint32_t sp = (saved.r[13] - 96u) & ~15u;
    uint8_t old[96]; memcpy(old, (void *)(GB + sp), 96u);
    memset((void *)(GB + sp), 0, 96u);
    write32(sp, actor); write32(sp + 4u, sp + 32u); write32(sp + 8u, actor);
    writef32(sp + 32u, x); writef32(sp + 36u, y); writef32(sp + 40u, z);
    c->r[0] = manager; c->r[1] = 11u; c->r[2] = resource; c->r[3] = 10075u;
    c->r[13] = sp; c->pc = MAIN + 0x4ee980u;
    g_in_guest_call = true; fn(c); g_in_guest_call = false;
    *c = saved; memcpy((void *)(GB + sp), old, 96u);
}

static void move08_layer_speed(Cpu *c, uint32_t actor, float local) {
    /* 1007F11DC changes BOTH primary and selected secondary clocks. The
     * source state multiplier is shared, not an extra differential speed. */
    set_nef_motion_speed(c, actor, local);
    float state = g_nef.move05_raised ? 1.2f : 1.1f;
    guest_call_motion(c, 0x53a154u, actor, 0u, local * state, 0.0f);
}

static void start_tail_pair(Cpu *c, uint32_t actor, uint32_t rec, uint16_t serial, uint8_t cat, uint8_t act, bool alternate) {
    uint16_t startup=alternate?0x0242u:NEF_MOT_PILLAR_START;
    uint32_t epoch = g_nef.motion_epoch;
    guest_call_motion(c, RVA_SET_MOTION, actor, startup, 4.0f, 0.0f);
    if (epoch == g_nef.motion_epoch || read16(actor + 0x4b4u) != startup) return;
    if(alternate) {
        g_nef.phase=g_a07_raised_selection?NEF_PHASE_AWAKENED:NEF_PHASE_NORMAL;
        g_nef.tail_crystal_attached=g_a07_raised_selection;g_nef.pending_phase2_trans=false;
        if(g_move05.owner!=actor) move05_forget(c);
        g_move05.owner=actor;g_move05.channel=read32(actor+0xb624u);
        g_nef.move05_raised=g_a07_raised_selection;g_nef.move05_raise_step=0;
        sync_nef_vis_mask(actor);
    }
    /* Standalone #13 supplies the source raised precondition only after the
     * native model accepts205. Keep the existing raised lifetime/consumers. */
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
    g_act.source_move08 = true;
    g_act.source_a07 = alternate;
    g_act.variant_control = true;
    g_act.kind = NEF_CUST_SOURCE_TAIL08;
    g_act.actor = actor;
    g_act.serial = serial;
    g_act.cat = cat;
    g_act.act = act;
    g_act.owned_motion = startup;
    g_act.source_arc_channel = read32(actor + 0xb624u);
    write8(rec + 0x1a1u, 1u);
    guest_call4(c, RVA_SET_TARGET_MODE, actor, 0u, 0u, 0u);
    disarm_nef_hitboxes(c, actor);
    set_nef_motion_speed(c, actor, 1.0f);
}

static void start_move08(Cpu *c,uint32_t actor,uint32_t rec,uint16_t serial,uint8_t cat,uint8_t act) {
    start_tail_pair(c,actor,rec,serial,cat,act,false);
}
static void tick_move08(Cpu *c, uint32_t actor) {
    uint16_t primary=g_act.source_a07?0x0243u:NEF_MOVE08_PRIMARY;
    uint16_t secondary=g_act.source_a07?0x0244u:NEF_MOVE08_SECONDARY;
    float before = readf32(actor + 0x500u), advanced = readf32(actor + 0x4fcu);
    if (g_act.stage == 0u) {
        /* Source mode4 overlap consumes the current native frame pair. Its
         * rec+BD8 local multiplier also participates in the turn limiter. */
        float span = fmaxf(0.0f, fminf(advanced, 96.0f) - fmaxf(before, 70.0f));
        if (advanced > before && span > 0.0f) {
            float fraction = span / (advanced - before);
            uint16_t limit = (uint16_t)(int32_t)(2.0f * fraction * 65536.0f / 360.0f + 0.5f);
            guest_call4(c, RVA_TURN_TO_TARGET, actor, limit, 32768u, 0u);
        }
        /* Original 1007F14D4 reads advanced (29C), not current (2A0). */
        float t = fminf(1.0f, fmaxf(0.0f, (advanced - 120.0f) / 63.0f));
        set_nef_motion_speed(c, actor, 1.0f + 0.3999999761581421f * t);
        if (!(g_act.flags & 1u) && move05_frame_test(c, actor, 183.0f, 0x0b0a48u))
            g_act.flags |= 1u;
        if (g_act.flags & 1u) {
            uint32_t epoch = g_nef.motion_epoch;
            guest_call_motion(c, RVA_SET_MOTION, actor, primary, 4.0f, 0.0f);
            if (epoch == g_nef.motion_epoch || read16(actor + 0x4b4u) != primary) return;
            g_act.owned_motion = primary;
            guest_call_motion(c, RVA_SET_LAYER_MOTION, actor, secondary, 4.0f, 0.0f);
            if (read16(actor + 0x5f4u) != secondary) {
                /* Native model refused the simultaneous channel: cancel the
                 * accepted primary, never arm an incomplete paired attack. */
                end_nef_custom_action(c, actor);
                return;
            }
            g_act.paired_motion = secondary;
            g_act.stage = 1u;
            move08_layer_speed(c, actor, 1.3999999761581421f);
            arm_nef_hitbox(c, actor, g_nef.move05_raised ? NEF_MOVE08_HDE_RAISED : NEF_MOVE08_HDE, 0u, 0u, true);
            diag_log_stage(actor, 1u, primary, before, 1.4f, NEF_MOVE08_HDE);
        }
        return;
    }

    /* Source mode2 reads current (2A0); mode1 and ramp above read advanced. */
    move08_layer_speed(c, actor, before < 34.0f ? 1.3999999761581421f : 1.0f);
    if (before < 48.0f) {
        /* 1002DF4E0 calls 1007E9500(NULL) before reading the target.
         * Reuse #05's native selected-target position refresh, not a stale
         * startup position or a new nearest-player selection. */
        guest_call4(c, 0x0c46c8u, actor, 0u, 0u, 0u);
        uint32_t rec = read32(actor + 0x1428u);
        float dx = readf32(rec + 0x1d0u) - readf32(rec + 0x40u);
        float dz = readf32(rec + 0x1d8u) - readf32(rec + 0x48u);
        /* 100115984 uses fcvtzs(angle+.5), including negative directions. */
        uint16_t angle = (uint16_t)(int32_t)(atan2f(dx, dz) * (32768.0f / 3.14159265358979323846f) + 0.5f);
        float w = 1.0f + ((float)(uint16_t)(angle - read16(rec + 0x54u)) - 18204.0f) / -18205.0f;
        w = g_act.source_a07 ? fminf(1.0f,fmaxf(0.4000000059604645f,w))
                             : fminf(0.6000000238418579f,fmaxf(0.0f,w));
        writef32(actor + 1272u, w);
        writef32(actor + 1592u, 1.0f - w);
    }
    if (!(g_act.flags & 2u) && move05_cross(c, actor, 62.0f)) {
        g_act.flags |= 2u;
        emit_nef_source_impact_group(c, actor, true, g_nef.move05_raised);
        if (g_nef.move05_raised) move08_tail_se(c, actor);
        /* Exact GU preset correspondence for source9 is retained as a
         * documented engine difference; use the source joint/preset request. */
        guest_call4(c, RVA_CAM_SHAKE_JOINT, actor, 144u, 9u, 0u);
    }
    if (before >= 15.0f && guest_call4(c, RVA_IS_MOTION_END, actor, 0u, 0u, 0u) == 1u)
        end_nef_custom_action(c, actor);
}
