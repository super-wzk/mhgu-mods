/* Source map7 k00 objects exist at rest before the SDL starts. 218F6A0
 * skips creation for an already-open wall; 218D148 restarts its scheduler.
 * Reuse A031's converted MOD/MRL and the established GU uModel carrier. */
#include "ceadeus_wall_debris.h"
#include "ceadeus_wall_fx_data.h"
typedef struct {
    uint32_t resource[3],model[3];
    CeWallDebris rule[3];
    float frame[3];
    bool playing;
    unsigned effect_posted;
} CeWallVisual;
static CeWallVisual wall_visual[CE_WALL_COUNT];
static uint32_t wall_effect_resource;
static bool ce_wall_model_live(uint32_t model) {
    return model && read32(model)==MAIN+0x176bbe0 &&
        ((read32(model+12)&7u)-1u)<2u;
}
static void ce_wall_visual_release_one(unsigned w) {
    CeWallVisual *v=&wall_visual[w];uint32_t r=0;
    for(unsigned i=0;i<3;i++) {
        if(ce_wall_model_live(v->model[i]))shell16_virtual(v->model[i],64,0,0,0,&r);
        if(v->resource[i])invoke(0x887660,v->resource[i],0,0,0,&r);
    }
    memset(v,0,sizeof *v);
}
static void ce_wall_visual_release(void) {
    for(unsigned w=0;w<CE_WALL_COUNT;w++)ce_wall_visual_release_one(w);
    uint32_t r=0;
    if(wall_effect_resource)invoke(0x887660,wall_effect_resource,0,0,0,&r);
    wall_effect_resource=0;
}
static bool ce_wall_fx_resources(void) {
    uint32_t manager=read32(MAIN+0x2126a64),r=0;
    if(!manager || !shell16_scratch)return false;
    if(!wall_effect_resource) {
        static const char name[]="ceadeus\\wall\\bank";
        memcpy((void *)(GB+shell16_scratch+256),name,strlen(name)+1);
        if(!shell16_virtual(manager,48,MAIN+0x1889fdc,shell16_scratch+256,1,&r) || !r)return false;
        wall_effect_resource=r;
    }
    return (read32(wall_effect_resource+80)&17u)==1;
}
static bool ce_wall_fx_post(unsigned event) {
    /* Reuse the ownerless water scene effect carrier. The PEL retains the
     * original nonuniform scale, EFL retains the original polygon/emitter,
     * and the static source237D4A0 tint is baked into its two colour keys.
     * No actor owner, bone, current monster area or monster scale applies. */
    uint32_t manager=read32(MAIN+0x188a0d4),handle=0,r=0,unit=0;
    if(!manager || !read32(MAIN+0x2126f48) || !ce_wall_fx_resources())return false;
    if(!invoke(0x3268d8,manager,wall_effect_resource,0,0,&handle) || !handle)return false;
    bool posted=false;uint32_t id=read32(handle+4);
    if(id!=UINT32_MAX && invoke(0x3288c4,416,16,0,0,&unit) && unit) {
        invoke(0x328900,unit,0,0,0,&r);
        uint32_t proof=unit+128;
        put32(proof+4,0xa);put32(proof+12,1);*(uint8_t *)(GB+proof+70)=3;
        memcpy((void *)(GB+proof+176),ce_wall_fx_events[event].position,12);
        uint32_t args[]={manager,unit,id,1,ce_wall_fx_events[event].selector,0};
        posted=guest_call(NULL,0x3267d0,args,6,NULL,0,&r) && r;
        if(!posted)shell16_virtual(unit,4,0,0,0,&r);
    }
    invoke(0x326c78,manager,handle,0,0,&r);
    return posted;
}
static void ce_wall_model_pose(unsigned w,unsigned i) {
    CeWallVisual *v=&wall_visual[w];
    uint32_t model=v->model[i];float q[4];
    ce_wall_debris_quaternion(v->rule[i].rotation,q);
    memcpy((void *)(GB+model+64),v->rule[i].position,12);put32(model+76,0);
    memcpy((void *)(GB+model+80),q,16);
    const float scale[4]={1,1,1,0};memcpy((void *)(GB+model+96),scale,16);
}
static bool ce_wall_visual_resources(unsigned w) {
    CeWallVisual *v=&wall_visual[w];
    uint32_t manager=read32(MAIN+0x2126a64),r=0;
    if(!manager || !shell16_scratch)return false;
    bool ready=true;
    for(unsigned i=0;i<3;i++) {
        if(!v->resource[i]) {
            const char *name=ce_wall_model_names[w*3+i];
            memcpy((void *)(GB+shell16_scratch+256),name,strlen(name)+1);
            if(!shell16_virtual(manager,48,MAIN+0x21251c8,shell16_scratch+256,1,&r) || !r){ready=false;continue;}
            v->resource[i]=r;
        }
        if((read32(v->resource[i]+80)&17u)!=1)ready=false;
    }
    return ready;
}
static void ce_wall_visual_update(unsigned current) {
    for(unsigned w=0;w<CE_WALL_COUNT;w++) {
        unsigned area=ce_wall_desc[w].area,bit=1u<<ce_wall_desc[w].slot;
        CeWallVisual *v=&wall_visual[w];
        bool pending=(ce.wall_pending[area]&bit)!=0,opened=(ce.wall_bits[area]&bit)!=0;
        if(current!=area || (opened && !pending && !v->playing)) {
            ce_wall_visual_release_one(w);
            if(current!=area)ce.wall_pending[area]&=(uint8_t)~bit;
            continue;
        }
        if(!ce_wall_visual_resources(w))continue;
        ce_wall_fx_resources();
        bool ready=true;
        for(unsigned i=0;i<3;i++)if(!v->model[i]) {
            if(!ce_visual_model_create_in_area(v->resource[i],area,&v->model[i])) {
                ce_wall_visual_release_one(w);ready=false;break;
            }
            memset(&v->rule[i],0,sizeof v->rule[i]);v->frame[i]=0;
            memcpy(v->rule[i].position,ce_wall_debris_config[w*3+i].position,12);
            memcpy(v->rule[i].rotation,ce_wall_debris_config[w*3+i].rotation,12);
            ce_wall_model_pose(w,i);
        }
        if(ready && pending && !v->playing) {
            v->playing=true;ce.wall_pending[area]&=(uint8_t)~bit;
        }
    }
}
static bool ce_wall_model_tick(Cpu *c) {
    unsigned w=0,i=0;
    for(;w<CE_WALL_COUNT;w++) {
        for(i=0;i<3;i++)if(wall_visual[w].model[i] && wall_visual[w].model[i]==c->r[0])break;
        if(i<3)break;
    }
    if(w==CE_WALL_COUNT)return false;
    CeWallVisual *v=&wall_visual[w];
    Cpu *old=active_cpu;active_cpu=c;
    uint32_t model=v->model[i],stage=read32(MAIN+0x188ca48);
    if(!ce_wall_model_live(model)) {v->model[i]=0;active_cpu=old;return true;}
    if(!ce.ready || !private_actor(ce.actor) || !stage || read8(stage+0x49)!=ce_wall_desc[w].area) {
        ce_wall_visual_release_one(w);active_cpu=old;c->r[0]=0;return true;
    }
    if(v->playing) {
        float frame=v->frame[i];uint32_t rng[28];
        /* Keep each original SDL event time, including both slot0 effects.
         * Static visibility and Koware's initial break motion start at frame0;
         * the delayed StageEffect is the later impact, not wall visibility. */
        if(i==0)for(unsigned e=0;e<sizeof ce_wall_fx_events/sizeof ce_wall_fx_events[0];e++) {
            if(ce_wall_fx_events[e].wall==w && !(v->effect_posted&(1u<<e)) && frame>=ce_wall_fx_events[e].frame) {
                if(ce_wall_fx_post(e))v->effect_posted|=1u<<e;
            }
        }
        if(ce_wall_debris_needs_init(&v->rule[i],frame))
            for(unsigned k=0;k<28;k++)if(!invoke(0x496f0,0,0,0,0,&rng[k])) {
                ce_visual_model_refresh(model);
                active_cpu=old;forward_shared(c,CE_HOST_SHELL13_TICK,shell13_tick_previous);return true;
            }
        ce_wall_debris_step(&v->rule[i],&ce_wall_debris_config[w*3+i],frame,rng);
        ce_wall_model_pose(w,i);
        /* SDL2A4EC28 uses full base+1C delta, unlike shell's half-speed
         * active clock. Koware itself halves mFrame in27A9374/27A94C8. */
        v->frame[i]=fminf(frame+readf(model+28),1800.f);
    }
    ce_visual_model_refresh(model);
    active_cpu=old;forward_shared(c,CE_HOST_SHELL13_TICK,shell13_tick_previous);return true;
}
