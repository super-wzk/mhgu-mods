/* Original001 lifecycle on an already native-constructed GU class231 object.
 * Bind its private root before this initializer. No donor init/update/retire.
 * Registration/contact/expiry remain native collision-manager operations. */
#ifndef DIRE_SHELL001_LIFECYCLE_H
#define DIRE_SHELL001_LIFECYCLE_H
#include "dire_shell001_native.h"

typedef bool (*DireShell001Read)(void *,unsigned,void *,unsigned);
typedef struct {
    DireCombatNative *native;DireShell001Read read;
    unsigned shell,request;DireShell001 source;
    DireShell005 projectile;
    DireShell054Launch meteor_launch;
    DireShell054Scene meteor_scene;
    DireShell054Active meteor_active;
    unsigned meteor_fx_flags[2]; /* Source054 attached/shadow210 mirrors. */
    unsigned family;
    float remaining,previous_remaining,impact_scale;
} DireShell001Runtime;

static inline bool dire_shell001_runtime_sync(DireShell001Runtime *h) {
    return h->native->write(h->native->context,h->shell+0x1378,&h->source.time,4) &&
           h->native->write(h->native->context,h->shell+0x137c,&h->source.previous_time,4);
}
static inline bool dire_shell001_runtime_call(void *context,DireShell001Operation op,
                                             const DireShell001Launch *launch,unsigned arg) {
    DireShell001Runtime *h=context;DireCombatNative *n=h->native;
    unsigned args[]={h->shell,0},result;
    switch(op) {
    case DS001_RESET:return dire_shell001_runtime_sync(h);
    /* Native43B4BC/4A24F8 and native construction already established the
     * owner request, area services and collision slots before source begin. */
    case DS001_OWNER:case DS001_CONTACT_INIT:case DS001_BASE:return true;
    case DS001_ARM:return dire_shell001_native_arm(n,h->shell,launch->kind,65535);
    case DS001_SERIAL: {
        uint16_t serial=(uint16_t)arg;
        return n->write(n->context,h->shell+0x13a8+0x34,&serial,2);
    }
    case DS001_CLEAR:return n->call(n->context,0x4a2a50,args,2,NULL,0,&result);
    case DS001_CONTACT_END:
        /* Real4A2360 enqueues the two native attack slots/third collider.
         * Publish source time first: GU default3FBB30 would use unhalved dt. */
        return dire_shell001_runtime_sync(h) && n->call(n->context,0x4a2360,args,1,NULL,0,&result);
    case DS001_REMOVE_EFFECT:
        /* Kinds104..107 never create an effect, source remove(FFFFFFFF) is
         * empty. No GU donor effect has been initialized on this path. */
        return arg==UINT32_MAX;
    case DS001_RETIRE:
        return n->call(n->context,0x4a247c,args,1,NULL,0,&result);
    }
    return dmcap_false(__FILE__,__func__,__LINE__);
}
static inline bool dire_shell001_runtime_begin(DireShell001Runtime *h,const DireShell001Launch *launch) {
    DireCombatNative *n=h->native;unsigned args[]={h->shell,h->request},result;
    /* Execute native common init with the correct64B request, NOT the donor
     * virtual13C that reads FUP behavior flags and starts donor attacks/FX. */
    if(!n->call(n->context,0x43b4bc,args,2,NULL,0,&result) || result!=1)return dmcap_false(__FILE__,__func__,__LINE__);
    uint8_t active=1,disabled=0;
    if(!n->write(n->context,h->shell+0x40,launch->position,12) ||
       !n->write(n->context,h->shell+0x1000,launch->position,12) ||
       !n->write(n->context,h->shell+4,&active,1) ||
       !n->write(n->context,h->shell+0x15ac,&disabled,1))return dmcap_false(__FILE__,__func__,__LINE__);
    args[1]=launch->area;
    if(!n->call(n->context,0x6bbf4,args,2,NULL,0,&result))return dmcap_false(__FILE__,__func__,__LINE__);
    float scale=1;
    if(!n->call(n->context,0x43b7e0,args,1,&scale,1,&result))return dmcap_false(__FILE__,__func__,__LINE__);
    unsigned resource=0,hitdata=0,hitsize=0;
    if(!h->read(n->context,h->shell+0x1384,&resource,4) || !resource ||
       !h->read(n->context,resource+0xbc,&hitdata,4) ||
       !h->read(n->context,resource+0xc0,&hitsize,4))return dmcap_false(__FILE__,__func__,__LINE__);
    if(h->family==5 || h->family==54) {
        h->source=(DireShell001){.launch=*launch,.effect=UINT32_MAX,.phase=1,.live=1};
        return dire_shell001_runtime_sync(h) &&
            (h->family==54 || !(hitdata && hitsize) ||
                dire_shell005_native_arm(n,h->shell,launch->kind,launch->serial));
    }
    if(h->family==3) {
        if(launch->kind!=22 && launch->kind!=18 && launch->kind!=21)return dmcap_false(__FILE__,__func__,__LINE__);
        h->source=(DireShell001){.launch=*launch,.effect=UINT32_MAX,.phase=1,.live=1};
        h->remaining=h->previous_remaining=100.f;
        if(!dire_shell001_runtime_sync(h))return dmcap_false(__FILE__,__func__,__LINE__);
        if(hitdata && hitsize) {
            unsigned row=launch->kind==22?15:launch->kind==18?16:17;
            unsigned arm[]={h->shell,0,row,UINT32_MAX,7,2,launch->serial&65535};float one=1;
            if(!n->call(n->context,0x4a2790,arm,7,&one,1,&result))return dmcap_false(__FILE__,__func__,__LINE__);
        }
        /* SourceCC is geometry scale, not HP/damage. Source25AD3CC is
         * owner A0*A4 / em075 metadata08=2; request scale is3.375.
         * Publish after arm, which restores the resource root's scale. */
        return n->call(n->context,0x43b7e0,args,1,&h->impact_scale,1,&result);
    }
    DireShell001Host host={h,dire_shell001_runtime_call,true,false,0};
    return dire_shell001_begin(&h->source,launch,hitdata!=0,hitsize!=0,&host);
}
static inline bool dire_shell003_runtime_step(DireShell001Runtime *h) {
    DireCombatNative *n=h->native;unsigned args[]={h->shell,0},result;
    if(h->source.phase==3) {
        h->source.live=0;
        return n->call(n->context,0x4a247c,args,1,NULL,0,&result);
    }
    if(h->source.phase==2) {
        h->source.phase=3;
        return n->call(n->context,0x4a2a50,args,2,NULL,0,&result);
    }
    float dt;uint8_t active;
    if(!h->read(n->context,h->shell+0x1c,&dt,4) ||
       !h->read(n->context,h->shell+0x13ad,&active,1))return dmcap_false(__FILE__,__func__,__LINE__);
    /*27B8994 keeps a descending100 clock, while native attack windows
     * consume elapsed time. Do not send the countdown to1378/137C. */
    if(active) {
        h->previous_remaining=h->remaining;h->remaining-=dt*.5f;
        h->source.previous_time=h->source.time;h->source.time+=dt*.5f;
        if((int)h->remaining<=0)h->source.phase=2;
    } else h->source.phase=2;
    return dire_shell001_runtime_sync(h) &&
        n->call(n->context,0x4a2360,args,1,NULL,0,&result);
}
static inline bool dire_shell001_runtime_step(DireShell001Runtime *h,bool source_owner_valid) {
    float dt=0;uint8_t active=0;DireCombatNative *n=h->native;
    if(!h->read(n->context,h->shell+0x1c,&dt,4) ||
       !h->read(n->context,h->shell+0x13ad,&active,1))return dmcap_false(__FILE__,__func__,__LINE__);
    /* source27ADDA8 produces dt*0.5 independently of animation rate. */
    DireShell001Host host={h,dire_shell001_runtime_call,source_owner_valid,active!=0,dt*.5f};
    return dire_shell001_step(&h->source,&host) && dire_shell001_runtime_sync(h);
}
#endif
