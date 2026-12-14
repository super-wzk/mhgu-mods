/* A14: XR Cat7:43 /1002E0FC4,218. A single tail attack, not a raise.
 * HTD32 at136..180; full070 at138 mask1/2; raised-only shake at130.
 * GU owns native motion-clock attack registration and anatomical capsules. */
#define NEF_A14_MOTION 0x023cu
#define NEF_A14_HDE 64u
static bool g_a14_raised_selection;
static void start_a14(Cpu *c,uint32_t actor,uint32_t rec,uint16_t serial,uint8_t cat,uint8_t act) {
    uint32_t epoch=g_nef.motion_epoch;
    guest_call_motion(c,RVA_SET_MOTION,actor,NEF_A14_MOTION,4.0f,0.0f);
    if(epoch==g_nef.motion_epoch || read16(actor+0x4b4u)!=NEF_A14_MOTION) return;
    g_nef.tail_crystal_attached=g_nef.phase==NEF_PHASE_AWAKENED;
    g_nef.pending_phase2_trans=false;
    if(g_move05.owner!=actor) move05_forget(c);
    g_move05.owner=actor;g_move05.channel=read32(actor+0xb624u);
    g_nef.move05_raised=g_nef.phase==NEF_PHASE_AWAKENED;g_nef.move05_raise_step=0;
    sync_nef_vis_mask(actor);
    memset(&g_act,0,sizeof(g_act));g_act.active=true;g_act.source_a14=true;
    g_act.kind=NEF_CUST_SOURCE_A14;g_act.actor=actor;g_act.serial=serial;g_act.cat=cat;g_act.act=act;
    g_act.owned_motion=NEF_A14_MOTION;g_act.source_arc_channel=read32(actor+0xb624u);
    write8(rec+0x1a1u,1u);guest_call4(c,RVA_SET_TARGET_MODE,actor,0,0,0);
    disarm_nef_hitboxes(c,actor);set_nef_motion_speed(c,actor,1.0f);
    arm_nef_hitbox(c,actor,NEF_A14_HDE,0u,0u,true);
}
static void tick_a14(Cpu *c,uint32_t actor) {
    if(!(g_act.flags&1u) && move05_cross(c,actor,138.0f)) {
        g_act.flags|=1u;uint32_t req=actor+0xb640u;
        guest_call4(c,RVA_CEFFECTREQ_INIT,req,0,0,0);
        write8(req+0xcu,read8(actor+0x1054u));
        guest_call4(c,RVA_POST_PEL_EFFECT,actor,2u,g_nef.move05_raised?2333u:2332u,req);
    }
    if(g_nef.move05_raised && !(g_act.flags&2u) && move05_cross(c,actor,130.0f)) {
        g_act.flags|=2u;
        /* Original world point is rec+190, Y+5. GU joint-root adapter;
         * exact cross-engine shake attenuation remains separately tracked. */
        guest_call4(c,RVA_CAM_SHAKE_JOINT,actor,0xffffffffu,5u,0u);
    }
    if(readf32(actor+0x500u)>=15.0f && guest_call4(c,RVA_IS_MOTION_END,actor,0,0,0)==1u)
        end_nef_custom_action(c,actor);
}
