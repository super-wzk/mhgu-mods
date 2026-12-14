/* XR Cat7:44/63,1002E1188. Both entry parameters share states10..12.
 * Basic XR10/30 are private remapped clips, never Kushala's same IDs.
 * Height bridge/decay are the already verified XR -> GU aerial adapter. */
#define NEF_A15_BASE10 0x0245u
#define NEF_A15_BASE30 0x0246u
static uint8_t g_a15_selection; /* direct normal/raised; prelude normal/raised */
static bool a15_motion(Cpu *c,uint32_t actor,uint16_t mot,float blend,float start) {
    uint32_t epoch=g_nef.motion_epoch;
    guest_call_motion(c,RVA_SET_MOTION,actor,mot,blend,start);
    if(epoch==g_nef.motion_epoch || read16(actor+0x4b4u)!=mot) return false;
    g_act.owned_motion=mot;set_nef_motion_speed(c,actor,1.0f);return true;
}
static void a15_air(Cpu *c,uint32_t actor,uint32_t rec) {
    guest_call4(c,RVA_SET_TARGET_MODE,actor,3u,0,0);
    writef32(rec+460u,NEF_AERIAL_FLOAT_OFFSET);g_act.aerial_mode=true;
    float dx=readf32(rec+0x1d0u)-readf32(rec+0x40u);
    float dz=readf32(rec+0x1d8u)-readf32(rec+0x48u);
    float d=sqrtf(dx*dx+dz*dz),v=fminf(d/49.0f,40.0f);
    float inv=d<1.1920928955078125e-7f?1.0f:1.0f/d;
    g_act.aerial_vx=dx*inv*v;g_act.aerial_vz=dz*inv*v;g_act.stage=10;
}
static void start_a15(Cpu *c,uint32_t actor,uint32_t rec,uint16_t serial,uint8_t cat,uint8_t act) {
    bool prelude=g_a15_selection>=2;
    /* XR AB18E0 reads the current primary motion (not a layer count).
     * Standalone GU combat-idle2 carries XR idle1's entry role. */
    bool idle=read16(actor+0x4b4u)==2u;
    uint16_t mot=prelude?(idle?NEF_A15_BASE30:NEF_A15_BASE10):NEF_MOT_AERIAL_TAKEOFF;
    uint32_t epoch=g_nef.motion_epoch;
    guest_call_motion(c,RVA_SET_MOTION,actor,mot,4.0f,0.0f);
    if(epoch==g_nef.motion_epoch || read16(actor+0x4b4u)!=mot) return;
    g_nef.move05_raised=g_nef.phase==NEF_PHASE_AWAKENED;
    g_nef.tail_crystal_attached=g_nef.move05_raised;g_nef.pending_phase2_trans=false;
    if(g_move05.owner!=actor) move05_forget(c);
    g_move05.owner=actor;g_move05.channel=read32(actor+0xb624u);g_nef.move05_raise_step=0;
    sync_nef_vis_mask(actor);memset(&g_act,0,sizeof(g_act));g_act.active=true;g_act.source_a15=true;
    g_act.kind=NEF_CUST_AERIAL_DIVE;g_act.actor=actor;g_act.serial=serial;g_act.cat=cat;g_act.act=act;
    g_act.owned_motion=mot;g_act.source_arc_channel=read32(actor+0xb624u);
    write8(rec+0x1a1u,1);disarm_nef_hitboxes(c,actor);
    set_nef_motion_speed(c,actor,1.0f);
    if(prelude) {g_act.stage=idle?1:2;guest_call4(c,RVA_SET_TARGET_MODE,actor,0,0,0);}
    else a15_air(c,actor,rec);
}
static void tick_a15(Cpu *c,uint32_t actor) {
    uint32_t rec=read32(actor+0x1428u);float dt=get_unit_dt(actor);
    bool end=guest_call4(c,RVA_IS_MOTION_END,actor,0,0,0)==1u;
    if(g_act.stage==1) {
        if(end && a15_motion(c,actor,NEF_A15_BASE10,0.0f,0.0f))g_act.stage=2;
    } else if(g_act.stage==2) {
        float a=readf32(actor+0x4fcu);
        set_nef_motion_speed(c,actor,(a>=20.0f && a<=36.0f)?0.5f:1.0f);
        /* AB0FD0 converts blend argument2 into4; requested start is46.
         * Latch only the crossed request, retry until the native accepts. */
        if(move05_cross(c,actor,44.0f))g_act.flags|=2u;
        if((g_act.flags&2u) && a15_motion(c,actor,NEF_MOT_AERIAL_TAKEOFF,4.0f,46.0f))
            a15_air(c,actor,rec);
    } else if(g_act.stage==10) {
        write8(rec+1468u,1u);
        if(move05_frame_test(c,actor,50.0f,0x0b0a48u)) {
            /* XR 1007F6E80 adds stored velocity after threshold50;
             * the zero argument is rotation, not a request to clear velocity. */
            writef32(rec+0x40u,readf32(rec+0x40u)+g_act.aerial_vx*dt);
            writef32(rec+0x48u,readf32(rec+0x48u)+g_act.aerial_vz*dt);
        }
        if(end && a15_motion(c,actor,NEF_MOT_AERIAL_HOVER,4.0f,0.0f)) {
            g_act.stage=11;g_act.aerial_timer=4.0f;
        }
    } else if(g_act.stage==11) {
        guest_call_motion(c,RVA_SET_EXTRA_Y,actor,0,g_act.aerial_timer*0.25f*1196.71728515625f,0);
        g_act.aerial_timer=fmaxf(0.0f,g_act.aerial_timer-dt);
        if(g_act.aerial_timer<=0.0f && a15_motion(c,actor,NEF_MOT_AERIAL_DIVE,0.0f,0.0f)) {
            g_act.stage=12;guest_call4(c,RVA_SET_TARGET_MODE,actor,0,0,0);
            arm_nef_hitbox(c,actor,g_nef.move05_raised?66u:65u,0,0,true);
        }
    } else {
        if(!(g_act.flags&1u) && move05_cross(c,actor,2.0f)) {
            g_act.flags|=1u;emit_nef_source_impact_group(c,actor,false,g_nef.move05_raised);
            if(g_nef.move05_raised)move07_play_root_se(c,actor,10087u);
            guest_call4(c,RVA_CAM_SHAKE_JOINT,actor,0xffffffffu,5u,0u);
        }
        guest_call_motion(c,RVA_SET_EXTRA_Y,actor,0,nef_aerial_decay_y(readf32(rec+0x5cu),dt),0);
        if(end)end_nef_custom_action(c,actor);
    }
}
