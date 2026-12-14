/* XR Cat7:53 ->1002E1DF8. A short 200->202 route, without Cat7:67.
 * State entry forces raised=1, step=2; B45 step2 has the normal node mask.
 * Native mode1(100) is a threshold, so a refused 202 request can retry.
 * The shared BAB/CF4/E10/E12 consumer gap is recorded in the delivery. */
static void start_a10(Cpu *c,uint32_t actor,uint32_t rec,uint16_t serial,uint8_t cat,uint8_t act) {
    uint32_t epoch=g_nef.motion_epoch;
    guest_call_motion(c,RVA_SET_MOTION,actor,NEF_MOT_LUNGE_START,4.0f,0.0f);
    if(epoch==g_nef.motion_epoch || read16(actor+0x4b4u)!=NEF_MOT_LUNGE_START)return;
    move05_release(c,actor);
    if(g_move05.owner!=actor)move05_forget(c);
    g_move05.owner=actor;g_move05.channel=read32(actor+0xb624u);
    memset(&g_act,0,sizeof(g_act));g_act.active=true;g_act.source_a10=true;
    g_act.kind=NEF_CUST_NOVA_COMBO;g_act.actor=actor;g_act.serial=serial;g_act.cat=cat;g_act.act=act;
    g_act.owned_motion=NEF_MOT_LUNGE_START;g_act.source_arc_channel=read32(actor+0xb624u);
    g_nef.move05_raised=true;g_nef.move05_raise_step=2u;
    g_nef.hunt_raised_once=true;
    g_nef.crystal.remaining=g_nef.init_hp/20;g_nef.crystal.pending=false;
    g_nef.phase=NEF_PHASE_AWAKENED;g_nef.tail_crystal_attached=true;g_nef.pending_phase2_trans=false;
    write8(rec+0x1a1u,1u);guest_call4(c,RVA_SET_TARGET_MODE,actor,0u,0u,0u);
    disarm_nef_hitboxes(c,actor);sync_nef_vis_mask(actor);set_nef_motion_speed(c,actor,1.0f);
}
static void tick_a10(Cpu *c,uint32_t actor) {
    if(g_act.stage==0u) {
        if(!move05_frame_test(c,actor,100.0f,0x0b0a48u))return;
        uint32_t epoch=g_nef.motion_epoch;
        guest_call_motion(c,RVA_SET_MOTION,actor,NEF_MOT_NOVA_COMBO,4.0f,0.0f);
        if(epoch==g_nef.motion_epoch || read16(actor+0x4b4u)!=NEF_MOT_NOVA_COMBO)return;
        g_act.stage=1u;g_act.owned_motion=NEF_MOT_NOVA_COMBO;
        g_nef.move05_raise_step=1u;sync_nef_vis_mask(actor);
        set_nef_motion_speed(c,actor,1.0f);
        /* Source slot0=HTD37 roar, slot1=HTD36 burst. */
        arm_nef_hitbox(c,actor,54u,53u,0u,true);
        return;
    }
    if(g_nef.move05_raise_step && move05_cross(c,actor,180.0f)) {
        g_nef.move05_raise_step=0u;sync_nef_vis_mask(actor);
    }
    if(readf32(actor+0x500u)>=15.0f && guest_call4(c,RVA_IS_MOTION_END,actor,0u,0u,0u)==1u)
        end_nef_custom_action(c,actor);
}
