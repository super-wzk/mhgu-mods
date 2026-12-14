/* A13 / old16: original Cat7:40,1002DFFE4.214 ->215 only.
 * 1007F5E48/F5F28 are target-distance/turn gates, NOT a bespoke jump
 * integrator. Authored214 root movement remains owned by the native model. */
#define NEF_MOVE16_START 0x0238u
#define NEF_MOVE16_LAND 0x0239u
static bool g_move16_raised_selection;
static float g_move16_timer;

/* Same proven guest ABI, with the explicit target pointer needed by native
 * set-distance79330. No object is fabricated and no physics flag is forced. */
static uint32_t move16_native(Cpu *c,uint32_t rva,uint32_t actor,uint32_t a1,uint32_t a2,float f0,float f1) {
    GuestFn fn=lookup(MAIN+rva);if(!fn || g_in_guest_call || c->r[13]<0x11000u) return 0;
    Cpu saved=*c;uint32_t sp=(saved.r[13]-32u)&~15u;uint8_t old[32];
    memcpy(old,(void *)(GB+sp),32);memset((void *)(GB+sp),0,32);
    c->r[0]=actor;c->r[1]=a1;c->r[2]=a2;c->r[3]=0;c->r[13]=sp;
    memcpy(c->simd,&f0,4);memcpy(c->simd+4,&f1,4);c->pc=MAIN+rva;
    g_in_guest_call=true;fn(c);g_in_guest_call=false;uint32_t result=c->r[0];
    *c=saved;memcpy((void *)(GB+sp),old,32);return result;
}
static float move16_fraction(uint32_t actor,float lo,float hi) {
    float f=readf32(actor+0x500u),a=readf32(actor+0x4fcu);
    if(a<=f) return 0.0f;
    return fmaxf(0.0f,fminf(a,hi)-fmaxf(f,lo))/(a-f);
}
static void move16_rotate(uint32_t actor,float end) {
    float f=readf32(actor+0x500u),a=readf32(actor+0x4fcu);
    float span=fmaxf(0.0f,fminf(a,end)-fmaxf(f,0.0f));
    uint32_t rec=read32(actor+0x1428u);
    write32(rec+0x54u,read32(rec+0x54u)+(uint32_t)(int32_t)(32768.0f/end*span));
}
static void start_move16(Cpu *c,uint32_t actor,uint32_t rec,uint16_t serial,uint8_t cat,uint8_t act) {
    uint32_t epoch=g_nef.motion_epoch;
    guest_call_motion(c,RVA_SET_MOTION,actor,NEF_MOVE16_START,4.0f,0.0f);
    if(epoch==g_nef.motion_epoch || read16(actor+0x4b4u)!=NEF_MOVE16_START) return;
    if(g_move05.owner!=actor) move05_forget(c);
    g_move05.owner=actor;g_move05.channel=read32(actor+0xb624u);
    g_nef.move05_raised=g_nef.phase==NEF_PHASE_AWAKENED;g_nef.move05_raise_step=0;
    sync_nef_vis_mask(actor);
    memset(&g_act,0,sizeof(g_act));g_act.active=true;g_act.source_move16=true;
    g_act.kind=NEF_CUST_BACKHOP_RUINS;g_act.actor=actor;g_act.serial=serial;g_act.cat=cat;g_act.act=act;
    g_act.owned_motion=NEF_MOVE16_START;g_act.source_arc_channel=read32(actor+0xb624u);
    g_move16_timer=0;g_act.combat_frame=1.0f;
    write8(rec+0x1a1u,1u);guest_call4(c,RVA_SET_TARGET_MODE,actor,0,0,0);
    disarm_nef_hitboxes(c,actor);set_nef_motion_speed(c,actor,1.0f);
    /* XR EC988 flags3: normal timed attack plus motion-clock synchronization.
     * GU7DC2C corresponding native timed/motion flags are3 (verified decoder). */
    arm_nef_hitbox(c,actor,61u,0u,3u,true);
}
static void tick_move16(Cpu *c,uint32_t actor) {
    uint32_t rec=read32(actor+0x1428u);
    float f=readf32(actor+0x500u),a=readf32(actor+0x4fcu);
    if(g_act.stage==0u) {
        move16_rotate(actor,40.0f);
        float fraction=move16_fraction(actor,40.0f,74.0f);
        if(fraction>0.0f) {
            uint16_t limit=(uint16_t)(int32_t)(g_act.combat_frame*4.0f*fraction*65536.0f/360.0f+0.5f);
            guest_call4(c,RVA_TURN_TO_TARGET,actor,limit,0,0);
        }
        /* XR AB1270 mode3: advanced frame in[44,60], inclusive. */
        float rate=(a>=44.0f && a<=60.0f)?0.5f:1.0f;
        set_nef_motion_speed(c,actor,rate);g_act.combat_frame=rate;
        if(move05_cross(c,actor,76.0f)) {
            g_act.stage=1u;g_move16_timer=10.0f;
            move16_native(c,0x079330u,actor,0x10u,rec+0x1d0u,-300.0f,0.0f);
        }
        return;
    }
    if(g_act.stage==1u) {
        g_move16_timer=fmaxf(0.0f,g_move16_timer-move05_clock(actor));
        if(!(g_act.flags&1u) && move05_cross(c,actor,94.0f)) {
            g_act.flags|=1u;
            float yaw=(float)read16(actor+0xfecu)*(6.2831853071795864769f/65536.0f);
            spawn_nef_shell00_angles(c,actor,g_nef.move05_raised?17u:16u,
                readf32(actor+0x40u)+sinf(yaw)*400.0f,readf32(actor+0x44u)+5.0f,
                readf32(actor+0x48u)+cosf(yaw)*400.0f,0,0,1.0f,0.0f);
            if(g_nef.move05_raised) move07_play_root_se(c,actor,10087u);
            guest_call4(c,RVA_CAM_SHAKE_JOINT,actor,0xffffffffu,3u,0u);
        }
        bool reached=guest_call4(c,0x078f7cu,actor,0u,0x40u,0u)!=0;
        if(reached && g_move16_timer<=0.0f &&
           (move05_cross(c,actor,113.0f) || a<f)) g_act.flags|=2u;
        if(g_act.flags&2u) {
            uint32_t epoch=g_nef.motion_epoch;
            guest_call_motion(c,RVA_SET_MOTION,actor,NEF_MOVE16_LAND,0.0f,0.0f);
            if(epoch==g_nef.motion_epoch || read16(actor+0x4b4u)!=NEF_MOVE16_LAND) return;
            g_act.stage=2u;g_act.owned_motion=NEF_MOVE16_LAND;
        }
        return;
    }
    move16_rotate(actor,24.0f);
    if(!(g_act.flags&4u) && move05_cross(c,actor,40.0f)) {
        g_act.flags|=4u;guest_call4(c,RVA_ATTACK_FLAG,actor,0u,0u,0u);
    }
    if(f>=15.0f && guest_call4(c,RVA_IS_MOTION_END,actor,0,0,0)==1u) end_nef_custom_action(c,actor);
}
