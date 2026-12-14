/* XR Cat7:50 ->1002E1CBC(1): standalone201, not a damaging lunge.
 * Dispatcher preserves raised but clears the in-progress raising marker.
 * Authored XFS201 has two ground dust events; ESP201 supplies six requests.
 * No handler attack, shell, code FX or turn request exists in this branch. */
#define NEF_A09_MOTION 0x022bu
static bool g_a09_raised_selection;
static void start_a09(Cpu *c,uint32_t actor,uint32_t rec,uint16_t serial,uint8_t cat,uint8_t act) {
    uint32_t epoch=g_nef.motion_epoch;
    guest_call_motion(c,RVA_SET_MOTION,actor,NEF_A09_MOTION,4.0f,0.0f);
    if(epoch==g_nef.motion_epoch || read16(actor+0x4b4u)!=NEF_A09_MOTION)return;
    /* The standalone selector supplies the pre-existing raised condition.
     * It is committed only on actual native acceptance. */
    g_nef.phase=g_a09_raised_selection?NEF_PHASE_AWAKENED:NEF_PHASE_NORMAL;
    g_nef.move05_raised=g_a09_raised_selection;g_nef.move05_raise_step=0u;
    g_nef.tail_crystal_attached=g_a09_raised_selection;g_nef.pending_phase2_trans=false;
    if(g_move05.owner!=actor)move05_forget(c);
    g_move05.owner=actor;g_move05.channel=read32(actor+0xb624u);sync_nef_vis_mask(actor);
    memset(&g_act,0,sizeof(g_act));g_act.active=true;g_act.source_a09=true;
    g_act.kind=NEF_CUST_SOURCE_A09;g_act.actor=actor;g_act.serial=serial;g_act.cat=cat;g_act.act=act;
    g_act.owned_motion=NEF_A09_MOTION;g_act.source_arc_channel=read32(actor+0xb624u);
    write8(rec+0x1a1u,1u);guest_call4(c,RVA_SET_TARGET_MODE,actor,0u,0u,0u);
    /* No damage request: retire the preceding showcase's attack slots. */
    disarm_nef_hitboxes(c,actor);set_nef_motion_speed(c,actor,1.0f);
}
static void tick_a09(Cpu *c,uint32_t actor) {
    if(readf32(actor+0x500u)>=15.0f && guest_call4(c,RVA_IS_MOTION_END,actor,0u,0u,0u)==1u)
        end_nef_custom_action(c,actor);
}
