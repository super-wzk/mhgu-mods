/* A12 / old15: XR Cat7 42/52/74/75 ->1002E0658 ->216/217.
 * Preview objects and stationary130/131 attacks retain separate lifecycles. */
#include "nef_move15_layout.h"
#define NEF_MOVE15_CHARGE 0x023au
#define NEF_MOVE15_RELEASE 0x023bu
static unsigned g_move15_selection; /* 0..3 ordinary,4..7 raised; manual entry only */
typedef struct {uint32_t handle; float x,y,z; uint8_t loops; bool posted,released;} NefMove15Preview;
typedef struct {uint32_t owner,channel; unsigned layout; bool raised,release_pending; NefMove15Preview preview[28];} NefMove15;
static NefMove15 g_move15;

static bool move15_handle_live(uint32_t h) {
    if (g_move15.channel<0x10000u) return false;
    uint32_t slot=read32(MAIN+0x18394b0u),mgr=slot?read32(slot):0u;
    uint32_t id=read32(g_move15.channel+4u);
    uint32_t table=mgr?read32(mgr+96u):0u;
    uint32_t pel=table && id<read32(mgr+92u)?read32(table+id*4u):0u;
    return h>=0x10000u && read32(h)==MAIN+0x1731578u && read8(h+48u)!=2u &&
        pel && read32(h+52u)==pel && read32(h+64u)==2u && read32(h+436u)==2319u+g_move15.raised;
}
static void move15_release(Cpu *c,uint32_t actor) {
    if(g_move15.owner!=actor) return;
    for(unsigned i=0;i<28;i++) {
        if(move15_handle_live(g_move15.preview[i].handle))
            guest_call4(c,RVA_EFX_STOP,g_move15.preview[i].handle,0u,0u,0u);
        g_move15.preview[i].handle=0u;
    }
}

/* Same native ground query as A01; XR1002E0E1C also samples four rim points,
 * rejects >=500cm cliffs, and selects the highest accepted surface. */
static bool move15_ground(Cpu *c,uint32_t actor,float x,float y,float z,float radius,float *height) {
    if(!move05_ground(c,actor,x,y,z,height)) return false;
    for(unsigned i=0;i<4;i++) {
        float a=(float)i*1.57079632679489661923f,h;
        if(move05_ground(c,actor,x+cosf(a)*radius,y,z+sinf(a)*radius,&h) && h>*height) *height=h;
    }
    return true;
}
static bool move15_gate(Cpu *c,uint32_t actor,float target,uint32_t mode) {
    bool hit=move05_frame_test(c,actor,target,mode?0x0b0a48u:0x0b0a30u);
    float cur=readf32(actor+0x500u),adv=readf32(actor+0x4fcu);
    return hit || (adv<cur && cur<target && target<=221.0f);
}
static bool move15_preview_gate(Cpu *c,uint32_t actor,unsigned target,uint8_t *loops) {
    if(target>221u) target=(target-221u)%109u+112u;
    if(*loops && move15_gate(c,actor,221.0f,0u)) --*loops;
    float cur=readf32(actor+0x500u),adv=readf32(actor+0x4fcu);
    if(adv>=cur && (adv<(float)target || cur>(float)target)) return false;
    return !*loops && move15_gate(c,actor,(float)target,0u);
}
static void start_move15(Cpu *c,uint32_t actor,uint32_t rec,uint16_t serial,uint8_t cat,uint8_t act) {
    uint32_t epoch=g_nef.motion_epoch;
    guest_call_motion(c,RVA_SET_MOTION,actor,NEF_MOVE15_CHARGE,4.0f,0.0f);
    if(epoch==g_nef.motion_epoch || read16(actor+0x4b4u)!=NEF_MOVE15_CHARGE) return;
    move15_release(c,actor);memset(&g_move15,0,sizeof(g_move15));
    g_move15.owner=actor;g_move15.channel=read32(actor+0xb624u);
    g_move15.layout=g_move15_selection%4u;
    g_move15.raised=g_nef.phase==NEF_PHASE_AWAKENED;
    if(g_move05.owner!=actor) move05_forget(c);
    g_move05.owner=actor;g_move05.channel=g_move15.channel;
    g_nef.move05_raised=g_move15.raised;g_nef.move05_raise_step=0u;sync_nef_vis_mask(actor);
    const NefMove15Layout *l=&NEF_MOVE15_LAYOUT[g_move15.layout][g_move15.raised];
    for(unsigned i=0;i<l->count;i++) if(l->points[i].gate>=222u)
        g_move15.preview[i].loops=(uint8_t)((l->points[i].gate-221u)/109u+1u);
    memset(&g_act,0,sizeof(g_act));g_act.active=true;g_act.source_move15=true;
    g_act.kind=NEF_CUST_RUINS_ERUPT;g_act.actor=actor;g_act.serial=serial;g_act.cat=cat;g_act.act=act;
    g_act.owned_motion=NEF_MOVE15_CHARGE;g_act.source_arc_channel=g_move15.channel;
    write8(rec+0x1a1u,1u);guest_call4(c,RVA_SET_TARGET_MODE,actor,0,0,0);
    disarm_nef_hitboxes(c,actor);set_nef_motion_speed(c,actor,1.0f);
}
static void tick_move15(Cpu *c,uint32_t actor) {
    const NefMove15Layout *l=&NEF_MOVE15_LAYOUT[g_move15.layout][g_move15.raised];
    uint32_t pid=2319u+g_move15.raised;
    for(unsigned i=0;i<l->count;i++) {
        NefMove15Preview *p=&g_move15.preview[i];const NefMove15Point *q=&l->points[i];
        if(p->handle && !move15_handle_live(p->handle)) p->handle=0u;
        if(g_act.stage==0u) {
            if(p->posted || !move15_preview_gate(c,actor,q->gate,&p->loops)) continue;
            p->posted=true;
            float yaw=(float)read16(actor+0xfecu)*(6.2831853071795864769f/65536.0f);
            float x=readf32(actor+0x40u)+cosf(yaw)*q->x+sinf(yaw)*q->z;
            float y=readf32(actor+0x44u),z=readf32(actor+0x48u)-sinf(yaw)*q->x+cosf(yaw)*q->z;
            float height,radius=l->scale*(g_move15.raised?500.0f:250.0f);
            if(!move15_ground(c,actor,x,y,z,radius,&height)) continue;
            uint32_t req=actor+0xb640u;init_world_effect_req(c,actor,req,x,height,z);
            write32(req+0x14u,read32(req+0x14u)|0x40000000u);
            for(unsigned j=0;j<3;j++) writef32(req+0x40u+4u*j,l->scale);
            uint32_t h=guest_call4(c,RVA_POST_PEL_EFFECT,actor,2u,pid,req);
            /* A pooled address can have belonged to a previous preview. */
            for(unsigned k=0;k<l->count;k++) if(g_move15.preview[k].handle==h) g_move15.preview[k].handle=0;
            p->handle=h;p->x=x;p->y=height;p->z=z;
            if(g_move15.raised) move07_play_world_se(c,actor,10088u,x,height,z);
        } else {
            if(p->released || !move05_cross(c,actor,(float)q->release)) continue;
            p->released=true;
            if(!p->handle) continue; /* Original skips expired/failed preview allocation. */
            /* XR reads the preview's world position through its effect-pose
             * accessor. This static world preview has no pose override after
             * posting, so its sampled, terrain-adjusted request is that pose.
             * GU core +0x70 is not a position field and remains zero here. */
            float x=p->x,y=p->y,z=p->z;
            guest_call4(c,RVA_EFX_STOP,p->handle,0u,0u,0u);p->handle=0;
            spawn_nef_shell00_angles(c,actor,g_move15.raised?15u:14u,x,y,z,0u,0u,l->scale,0.0f);
            move07_play_world_se(c,actor,g_move15.raised?10087u:10061u,x,y,z);
        }
    }
    if(g_act.stage==0u) {
        if(move15_gate(c,actor,221.0f,1u)) g_move15.release_pending=true;
        if(g_move15.release_pending) {
            uint32_t epoch=g_nef.motion_epoch;
            guest_call_motion(c,RVA_SET_MOTION,actor,NEF_MOVE15_RELEASE,4.0f,0.0f);
            if(epoch==g_nef.motion_epoch || read16(actor+0x4b4u)!=NEF_MOVE15_RELEASE) return;
            g_act.owned_motion=NEF_MOVE15_RELEASE;g_act.stage=1u;
        }
    } else if(readf32(actor+0x500u)>=15.0f && guest_call4(c,RVA_IS_MOTION_END,actor,0,0,0)==1u) {
        move15_release(c,actor);end_nef_custom_action(c,actor);
    }
}
