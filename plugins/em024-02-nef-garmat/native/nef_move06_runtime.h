/* XR Cat7:38 -> Cat7:70 (1002df930 -> 1002e293c), standalone right/left arcs (side 0/1, combo 0).
 * Native GU motion acceptance, collision clock and hit dispatcher remain owners.
 * Shell103 has no model; em120_030/031 supply its authored visual separately. */
/* GU 6016ABAC calls collider vtable+24 (6016919C) immediately followed by
 * 60169328 on the SAME collider, before submitting its HTS. XR 100377694
 * instead uses 100377CE8's return value: delay crossing remains ineligible
 * that update unless overshoot >=2 global frames. Native GU folds overshoot
 * into duration immediately. Keep that timer/lifetime, and gate only this
 * source admission difference using its actual global clock input.
 * One synchronous pair is live at a time; no object pointer survives a new
 * timer call. No collider storage or donor fields are repurposed. */
static void move07_play_root_se(Cpu *,uint32_t,uint32_t);
static float move06_distance(float f) {
    static const float keys[][2]={{39,400},{53,800},{60,950},{66,950},{76,650}};
    if(f<keys[0][0]) return keys[0][1];
    for(unsigned i=1;i<5;i++) if(f<keys[i][0]) {
        float t=(f-keys[i-1][0])/(keys[i][0]-keys[i-1][0]);
        return keys[i-1][1]+t*(keys[i][1]-keys[i-1][1]);
    }
    return keys[4][1];
}
static float move06_angle(float f) {
    if(f<39.0f) return -90.0f;
    if(f>=76.0f) return 110.0f;
    return -90.0f+(f-39.0f)/37.0f*200.0f;
}
static void start_move06(Cpu *c,uint32_t actor,uint32_t rec,uint16_t serial,uint8_t cat,uint8_t act,NefCustomKind kind) {
    uint32_t start=kind==NEF_CUST_ARC_CHARGE_L?NEF_MOT_ARC_L_START:NEF_MOT_ARC_R_START;
    uint32_t epoch=g_nef.motion_epoch;
    guest_call_motion(c,RVA_SET_MOTION,actor,start,4.0f,0.0f);
    if(epoch==g_nef.motion_epoch || read16(actor+0x4b4u)!=start) return;
    /* Standalone P2 entry supplies the already-raised source precondition,
     * only after native acceptance, as #10. Bind its real unload channel. */
    if(g_nef.phase==NEF_PHASE_AWAKENED) {
        if(g_move05.owner!=actor) move05_forget(c);
        g_move05.owner=actor;g_move05.channel=read32(actor+0xb624u);
        g_nef.move05_raised=true;g_nef.move05_raise_step=0u;sync_nef_vis_mask(actor);
    }
    memset(&g_act,0,sizeof(g_act));g_act.active=true;g_act.actor=actor;
    g_act.kind=kind;g_act.serial=serial;g_act.cat=cat;g_act.act=act;
    g_act.owned_motion=start;g_act.combat_frame=0.0f;
    g_act.source_arc_channel=read32(actor+0xb624u);
    write8(rec+0x1a1u,1u);
    guest_call4(c,RVA_SET_TARGET_MODE,actor,0,0,0);
    disarm_nef_hitboxes(c,actor);set_nef_motion_speed(c,actor,1.0f);
}
/* XR 1007F12D8(mode4,out) computes overlap / advanced motion frames,
 * including partial first/last updates. Source oracle covers both boundaries.
 * GU's real turn limiter multiplies dt itself; do not multiply it twice. */
static float move06_turn_fraction(float prev,float cur) {
    if(cur<=prev) return 0.0f;
    float span=fmaxf(0.0f,fminf(cur,54.0f)-fmaxf(prev,40.0f));
    return span/(cur-prev);
}
/* Shared source 208/210 events; A02 and A03 retain distinct routing. */
static void move06_run_events(Cpu *c,uint32_t actor,bool left) {
    float f=readf32(actor+0x500u);
    /* XR 100E65794 copies 29C -> 2A0 then advances 29C. GU 60951A80
     * likewise copies 4FC -> 500 then advances 4FC. Its frame predicates
     * and XR 1007F12D8 consume this pair, not the prior callback sample. */
    float fraction=move06_turn_fraction(f,readf32(actor+0x4fcu));
    if(fraction>0.0f) {
        /* XR 1007F0BE4 writes rec+BD8=1 before motion playback. Its global
         * 1.1/1.2 state multiplier is a separate clock input (1007F0B78),
         * whereas GU rec+398 already contains that multiplier. */
        float rate=1.0f;
        uint32_t limit=(uint16_t)(int32_t)(rate*6.0f*fraction*65536.0f/360.0f+0.5f);
        guest_call4(c,RVA_TURN_TO_TARGET,actor,limit,0,0);
    }
    g_act.combat_frame=f;
    if(!(g_act.flags&1u) && move05_cross(c,actor,35.0f)) {
        g_act.flags|=1u;
        if(g_nef.move05_raised) move07_play_root_se(c,actor,10086u);
        uint32_t req=actor+0xb640u;
        guest_call4(c,RVA_CEFFECTREQ_INIT,req,0,0,0);
        write8(req+0xcu,read8(actor+0x1054u));
        uint32_t h=guest_call4(c,RVA_POST_PEL_EFFECT,actor,2u,(left?2315u:2310u)+g_nef.move05_raised,req);
        if(h>=0x10000u) g_diag.pel_post_cnt++;
    }
    if(!(g_act.flags&2u) && move05_cross(c,actor,46.0f)) {
        g_act.flags|=2u;
        spawn_nef_shell00(c,actor,(left?10u:7u)+g_nef.move05_raised,
            readf32(actor+0x40u),readf32(actor+0x44u),readf32(actor+0x48u),0,0,0,1.0f,0.0f);
    }
}
static void tick_move06(Cpu *c,uint32_t actor) {
    bool left=g_act.kind==NEF_CUST_ARC_CHARGE_L;
    uint32_t run=left?NEF_MOT_ARC_L_RUN:NEF_MOT_ARC_R_RUN;
    float f=readf32(actor+0x500u);
    if(g_act.stage==0u) {
        /* mode1 is >=65, so a rejected native transition can be retried. */
        if(readf32(actor+0x4fcu)>=65.0f) {
            uint32_t epoch=g_nef.motion_epoch;
            guest_call_motion(c,RVA_SET_MOTION,actor,run,4.0f,0.0f);
            if(epoch!=g_nef.motion_epoch && read16(actor+0x4b4u)==run) {
                g_act.stage=1;g_act.owned_motion=run;g_act.combat_frame=0.0f;
                guest_call4(c,RVA_SET_TARGET_MODE,actor,0,0,0);set_nef_motion_speed(c,actor,1.0f);
                diag_log_stage(actor,1u,run,f,1.0f,0u);
            }
        }
        return;
    }
    move06_run_events(c,actor,left);
    if(f>=15.0f && guest_call4(c,RVA_IS_MOTION_END,actor,0,0,0)==1u)
        end_nef_custom_action(c,actor);
}
