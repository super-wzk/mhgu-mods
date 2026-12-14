/* XR 54/55 ->72/73 ->66/65, or direct 72/73 and 65/66.
 * 1007E7268 produces sync permission=1 in the local scene profile.
 * NEF-P1 is local; no guessed GU network byte is read or overwritten.
 * GU motion acceptance owns every transition, including retry on rejection.
 * 65/66 use PRIMARY motion208/210, blend16, start30 (1007F0BE4).
 */
static uint8_t g_a03_selection;
static const uint8_t kA03Entries[6]={54u,55u,72u,73u,65u,66u};

static bool a03_motion(Cpu *c,uint32_t actor,bool left,uint8_t stage) {
    uint16_t mot=(uint16_t)(stage==0u?(left?NEF_MOT_ARC_L_START:NEF_MOT_ARC_R_START):
        (left?NEF_MOT_ARC_L_RUN:NEF_MOT_ARC_R_RUN));
    uint32_t epoch=g_nef.motion_epoch;
    guest_call_motion(c,RVA_SET_MOTION,actor,mot,stage==2u?16.0f:4.0f,stage==2u?30.0f:0.0f);
    if(epoch==g_nef.motion_epoch || read16(actor+0x4b4u)!=mot)return false;
    g_act.owned_motion=mot;g_act.stage=stage;g_act.flags=0u;
    guest_call4(c,RVA_SET_TARGET_MODE,actor,0u,0u,0u);
    set_nef_motion_speed(c,actor,1.0f);
    return true;
}
static void start_a03(Cpu *c,uint32_t actor,uint32_t rec,uint16_t serial,uint8_t cat,uint8_t act) {
    uint8_t entry=kA03Entries[g_a03_selection/2u];
    bool left=entry==55u || entry==73u || entry==66u;
    uint8_t stage=entry<56u?0u:entry>=72u?1u:2u;
    /* The pending request must not mutate control/state on native rejection. */
    uint16_t mot=(uint16_t)(stage==0u?(left?NEF_MOT_ARC_L_START:NEF_MOT_ARC_R_START):
        (left?NEF_MOT_ARC_L_RUN:NEF_MOT_ARC_R_RUN));
    uint32_t epoch=g_nef.motion_epoch;
    guest_call_motion(c,RVA_SET_MOTION,actor,mot,stage==2u?16.0f:4.0f,stage==2u?30.0f:0.0f);
    if(epoch==g_nef.motion_epoch || read16(actor+0x4b4u)!=mot)return;
    bool raised=(g_a03_selection&1u)!=0;
    move05_release(c,actor);
    if(!raised || g_move05.owner!=actor)move05_forget(c);
    g_move05.owner=actor;g_move05.channel=read32(actor+0xb624u);
    memset(&g_act,0,sizeof(g_act));g_act.active=true;g_act.source_a03=true;
    g_act.source_a03_entry=entry;g_act.kind=NEF_CUST_SOURCE_A03;
    g_act.actor=actor;g_act.serial=serial;g_act.cat=cat;g_act.act=act;
    g_act.stage=stage;g_act.owned_motion=mot;g_act.source_arc_channel=read32(actor+0xb624u);
    g_nef.move05_raised=raised;g_nef.move05_raise_step=0u;
    g_nef.phase=raised?NEF_PHASE_AWAKENED:NEF_PHASE_NORMAL;
    g_nef.tail_crystal_attached=raised;g_nef.pending_phase2_trans=false;
    write8(rec+0x1a1u,1u);guest_call4(c,RVA_SET_TARGET_MODE,actor,0u,0u,0u);
    disarm_nef_hitboxes(c,actor);sync_nef_vis_mask(actor);set_nef_motion_speed(c,actor,1.0f);
}
static void tick_a03(Cpu *c,uint32_t actor) {
    bool left=g_act.owned_motion==NEF_MOT_ARC_L_START || g_act.owned_motion==NEF_MOT_ARC_L_RUN;
    if(g_act.stage==0u) {
        if(move05_frame_test(c,actor,100.0f,0x0b0a48u))a03_motion(c,actor,left,1u);
        return;
    }
    move06_run_events(c,actor,left);
    if(g_act.stage==1u) {
        /* XR local permission is already produced. Bind the handoff to the
         * actual GU consumer; mode1 remains true while a request is refused. */
        if(move05_frame_test(c,actor,110.0f,0x0b0a48u))a03_motion(c,actor,!left,2u);
        return;
    }
    if(readf32(actor+0x500u)>=15.0f && guest_call4(c,RVA_IS_MOTION_END,actor,0u,0u,0u)==1u)
        nef_hunt_recover(c,actor);
}
