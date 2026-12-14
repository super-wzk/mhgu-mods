/* A05: XR Cat7:64 /1002E1F20. Independent shell103 variant5..9.
 * Timers, curves, launch and bounces follow100BCB998; GU owns collision
 * decoding/submission, effect construction/drawing and terrain intersection. */
#include "nef_a05_source.h"
#define NEF_A05_SUB_FIRST 18u
#define NEF_A05_SUB_LAST 22u
typedef struct {
    uint32_t sh,req,owner,channel,fx[4],pid[4];
    unsigned variant,phase; bool active,finishing;
    float base[3],p[3],v[3],acc[3],time,life;
    uint16_t yaw,roll; uint32_t spin;
} NefA05Stone;
static struct {uint32_t owner,channel,charge; NefA05Stone stone[32];} g_a05;
static bool g_a05_raised_selection;
static bool a05_sub(uint32_t s) {return s>=NEF_A05_SUB_FIRST && s<=NEF_A05_SUB_LAST;}
static float a05_curve(const NefA05Key *k,unsigned n,float f) {
    if(f<k[0].frame) return k[0].value;
    for(unsigned i=1;i<n;i++) if(f<k[i].frame)
        return k[i-1].value+(f-k[i-1].frame)/(k[i].frame-k[i-1].frame)*(k[i].value-k[i-1].value);
    return k[n-1].value;
}
static bool a05_live(uint32_t h,uint32_t pid,uint32_t channel) {
    uint32_t got=read32(MAIN+0x18394b0u),mgr=got?read32(got):0u;
    uint32_t id=channel?read32(channel+4u):0xffffffffu;
    uint32_t table=mgr?read32(mgr+96u):0u;
    uint32_t pel=table && id<read32(mgr+92u)?read32(table+id*4u):0u;
    return pel && h>=0x10000u && read32(h)==MAIN+0x1731578u && read8(h+48u)!=2u &&
        read32(h+52u)==pel && read32(h+64u)==2u && read32(h+436u)==pid;
}
static void a05_stop(Cpu *c,uint32_t *h,uint32_t pid,uint32_t channel) {
    if(a05_live(*h,pid,channel)) guest_call4(c,RVA_EFX_STOP,*h,0u,0u,0u);
    *h=0u;
}
static void a05_release(Cpu *c,uint32_t actor) {
    if(g_a05.owner==actor) a05_stop(c,&g_a05.charge,2325u,g_a05.channel);
    /* Original shell103 survives the owner's action change, until its own
     * lifetime or actual owner destruction. Do not kill the stones here. */
}
static void a05_pose_world(Cpu *c,uint32_t h,const float pos[3],const float deg[3]) {
    /* Same verified delayed-parent/child update as A01 suction dust; include
     * all three rotation axes for the authored long carved stone. */
    for(unsigned i=0;i<3;i++) {
        writef32(h+0x70u+4*i,pos[i]);writef32(h+0x130u+4*i,pos[i]);writef32(h+0xa0u+4*i,deg[i]);
    }
    write32(h+0x84u,read32(h+0x84u)|0x40000002u);
    for(unsigned j=0;j<2;j++) {
        uint32_t draw=read32(h+0x150u+4*j);if(!draw) continue;
        write16(draw+56u,4u); /* Match XR shell Euler order for the visible stone too. */
        for(unsigned i=0;i<3;i++) {
            writef32(draw+0x240u+4*i,pos[i]);
            if(read8(draw+0x370u)) {writef32(draw+0x330u+4*i,pos[i]);writef32(draw+0x340u+4*i,deg[i]*0.017453292519943295f);}
        }
    }
    Cpu saved=*c;uint32_t sp=(saved.r[13]-96u)&~15u;uint8_t old[96];
    memcpy(old,(void *)(GB+sp),96);memset((void *)(GB+sp),0,96);c->r[13]=sp;
    for(unsigned i=0;i<3;i++) {writef32(sp+32+4*i,pos[i]);writef32(sp+48+4*i,deg[i]);}
    guest_call4(c,0x32a4c4u,h,sp+48u,0,0);guest_call4(c,0x32a45cu,h,sp+32u,0,0);
    *c=saved;memcpy((void *)(GB+sp),old,96);
}
static void start_a05(Cpu *c,uint32_t actor,uint32_t rec,uint16_t serial,uint8_t cat,uint8_t act) {
    uint32_t epoch=g_nef.motion_epoch;guest_call_motion(c,RVA_SET_MOTION,actor,NEF_MOT_BURST_CHARGE,4.0f,0.0f);
    if(epoch==g_nef.motion_epoch || read16(actor+0x4b4u)!=NEF_MOT_BURST_CHARGE) return;
    a05_release(c,actor);
    if(g_move05.owner!=actor) move05_forget(c);
    g_move05.owner=actor;g_move05.channel=read32(actor+0xb624u);
    g_nef.move05_raised=g_nef.phase==NEF_PHASE_AWAKENED;g_nef.move05_raise_step=0;sync_nef_vis_mask(actor);
    g_a05.owner=actor;g_a05.channel=read32(actor+0xb624u);
    move05_seed(serial);
    memset(&g_act,0,sizeof(g_act));g_act.active=true;g_act.source_a05=true;g_act.kind=NEF_CUST_SOURCE_A05;
    g_act.actor=actor;g_act.serial=serial;g_act.cat=cat;g_act.act=act;
    g_act.owned_motion=NEF_MOT_BURST_CHARGE;g_act.source_arc_channel=g_a05.channel;
    write8(rec+0x1a1u,1u);guest_call4(c,RVA_SET_TARGET_MODE,actor,0,0,0);guest_call4(c,RVA_STOP_MOVE,actor,0,0,0);
    disarm_nef_hitboxes(c,actor);set_nef_motion_speed(c,actor,1.0f);arm_nef_hitbox(c,actor,62u,0u,0u,true);
}
static void tick_a05(Cpu *c,uint32_t actor) {
    if(g_act.stage==0u) {
        if(!(g_act.flags&1u) && move05_cross(c,actor,44.0f)) {
            g_act.flags|=1u;uint32_t req=actor+0xb640u;guest_call4(c,RVA_CEFFECTREQ_INIT,req,0,0,0);
            write8(req+0xcu,read8(actor+0x1054u));g_a05.charge=guest_call4(c,RVA_POST_PEL_EFFECT,actor,2u,2325u,req);

            for(unsigned i=0;i<5;i++) spawn_nef_shell00_angles(c,actor,18u+i,
                readf32(actor+0x40u)+sinf((float)(uint16_t)(read16(actor+0xfecu)+a05_origin_angle[i])*(6.2831853071795864769f/65536.0f))*a05_origin_radius[i],readf32(actor+0x44u),
                readf32(actor+0x48u)+cosf((float)(uint16_t)(read16(actor+0xfecu)+a05_origin_angle[i])*(6.2831853071795864769f/65536.0f))*a05_origin_radius[i],0u,(uint16_t)(read16(actor+0xfecu)+a05_requests[i].yaw),0.7f,0.0f);
            move07_play_root_se(c,actor,10091u);guest_call4(c,RVA_CAM_SHAKE_JOINT,actor,0xffffffffu,1u,0u);
        }
        if(!(g_act.flags&2u) && move05_frame_test(c,actor,259.0f,0x0b0a48u)) g_act.flags|=2u;
        if(g_act.flags&2u) {
            uint32_t epoch=g_nef.motion_epoch;guest_call_motion(c,RVA_SET_MOTION,actor,NEF_MOT_BURST_RELEASE,4.0f,0.0f);
            if(epoch!=g_nef.motion_epoch && read16(actor+0x4b4u)==NEF_MOT_BURST_RELEASE) {
                g_act.stage=1u;g_act.owned_motion=NEF_MOT_BURST_RELEASE;set_nef_motion_speed(c,actor,1.0f);arm_nef_hitbox(c,actor,63u,0u,0u,true);
            }
        }
        return;
    }
    if(!(g_act.flags&4u) && move05_cross(c,actor,136.0f)) {g_act.flags|=4u;a05_release(c,actor);guest_call4(c,RVA_CAM_SHAKE_JOINT,actor,0xffffffffu,5u,0u);}
    if(readf32(actor+0x500u)>=15.0f && guest_call4(c,RVA_IS_MOTION_END,actor,0,0,0)==1u) {a05_release(c,actor);end_nef_custom_action(c,actor);}
}
