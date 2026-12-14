/* Source22775CC, retaining its two source-selected root sample times and
 * 205DBA8 Z/X/Y order. GU72170 is not used as an equivalent integrator.
 * Source D80/D40/C70 and per-axis scale are explicit current inputs. */
#ifndef DIRE_ENGINE_ROOT_H
#define DIRE_ENGINE_ROOT_H
#include "dire_engine_animation.h"

typedef struct {
    float velocity[3],scale[3],compensation[3]; /* sourceD80/60/C70 */
    uint32_t angle[3];                        /* sourceD40, low16 per axis */
    bool ready;
} DireRootSource;
typedef bool (*DireRootSample)(void *,float,float *);
typedef struct {
    DireEnginePlayback *playback;
    DireRootSource source;
    void *sample_context;
    DireRootSample sample;
    unsigned scratch; /* provider-owned32B guest buffer, not an actor offset */
    bool history_owned; /* resident227ACC8 D80 and actual model C70 */
} DireEngineRoot;

/* Reuse shell054's established float32 radians and FMA rules, but apply
 * source205DBA8's Z/X/Y order rather than shell205DB54's X/Y/Z. */
static inline void dire_engine_root_rotate(float v[3],const uint32_t angle[3]) {
    static const unsigned order[]={2,0,1};
    for(unsigned k=0;k<3;k++) {
        unsigned axis=order[k];
        float radians=((float)(uint16_t)angle[axis]*6.2831854820251465f)*0.0000152587890625f;
        float s=sinf(radians),c=cosf(radians);
        unsigned i=axis==0?1:0,j=axis==2?1:2;
        float a=v[i],b=v[j];
        if(axis==1){v[i]=fmaf(c,a,s*b);v[j]=fmaf(c,b,-s*a);}
        else {v[i]=fmaf(c,a,-s*b);v[j]=fmaf(s,a,c*b);}
    }
}
static inline bool dire_engine_root_native_sample(void *context,float time,float out[3]) {
    DireEngineRoot *h=context;DireEnginePlayback *p=h->playback;
    if(!h->scratch)return dmcap_false(__FILE__,__func__,__LINE__);
    unsigned args[]={p->native->actor,h->scratch,h->scratch+16},result;
    if(!p->native->call(p->native->context,0x956fc8,args,3,&time,1,&result))return dmcap_false(__FILE__,__func__,__LINE__);
    return p->read(p->read_context,h->scratch,out,12);
}
/* Source227ACC8, before EACH virtualEC model play. This derivative uses
 * two fixed animation frames, not dt or current playback rate. Pending bit2
 * retains D80, while an absent model explicitly clears it. */
static inline bool dire_engine_root_prepare_play(void *context) {
    DireEngineRoot *h=context;DireEnginePlayback *p=h->playback;
    uint16_t flags;unsigned model;
    if(!p->read(p->read_context,p->native->actor+0x4b6,&flags,2))return dmcap_false(__FILE__,__func__,__LINE__);
    if(flags&2)return true;
    if(!p->read(p->read_context,p->native->actor+0xf0,&model,4))return dmcap_false(__FILE__,__func__,__LINE__);
    if(!model){memset(h->source.velocity,0,sizeof h->source.velocity);return true;}
    float current;
    if(!h->sample || !p->read(p->read_context,p->native->actor+0x500,&current,4))return dmcap_false(__FILE__,__func__,__LINE__);
    float from=current-2.f,to=current;
    if(from<0.f){from=0.f;to=2.f;} /* source BGE is !LT, including unordered */
    float previous[3],next[3];
    if(!h->sample(h->sample_context,from,previous) ||
       !h->sample(h->sample_context,to,next))return dmcap_false(__FILE__,__func__,__LINE__);
    for(unsigned i=0;i<3;i++)h->source.velocity[i]=(next[i]-previous[i])*0.5f;
    return true;
}
/* Source2A37EE4 publishes C70 at the same point as native954A68 publishes
 * EE0. The post-model22777B8 branch must subtract THIS update's result,
 * before22775CC, rather than a constructor zero or previous capture. */
static inline bool dire_engine_root_model_history(void *context) {
    DireEngineRoot *h=context;DireEnginePlayback *p=h->playback;
    return p->read(p->read_context,p->native->actor+0xee0,h->source.compensation,12);
}
static inline void dire_engine_root_history_bind(DireEngineRoot *h) {
    h->history_owned=true;
    h->playback->root_context=h;
    h->playback->prepare_root=dire_engine_root_prepare_play;
    h->playback->model_root=dire_engine_root_model_history;
}
static inline bool dire_engine_root_step(void *context,float velocity_weight,
        float track_weight,bool compensate) {
    DireEngineRoot *h=context;DireEnginePlayback *p=h->playback;
    if(!h->source.ready || !h->sample || !p->frame->ready)return dmcap_false(__FILE__,__func__,__LINE__);
    float position[3];
    if(!p->read(p->read_context,p->native->actor+0x40,position,12))return dmcap_false(__FILE__,__func__,__LINE__);
    if(compensate) {
        for(unsigned i=0;i<3;i++)position[i]=position[i]-h->source.compensation[i];
        if(!p->native->write(p->native->context,p->native->actor+0x40,position,12))return dmcap_false(__FILE__,__func__,__LINE__);
    }
    unsigned model;
    if(!p->read(p->read_context,p->native->actor+0xf0,&model,4))return dmcap_false(__FILE__,__func__,__LINE__);
    if(!model)return true; /* actual source F0 early return, after compensation */
    float rate,current;
    if(!p->read(p->read_context,p->native->actor+0x50c,&rate,4) ||
       !p->read(p->read_context,p->native->actor+0x500,&current,4))return dmcap_false(__FILE__,__func__,__LINE__);
    float step=rate*p->frame->dt,from=current-step,to;
    if(from<0) {from=0;to=step>=0?step:0;}
    else to=current>=0?current:0; /* original fsel maps unordered to zero */
    float previous[3],next[3];
    if(!h->sample(h->sample_context,from,previous) ||
       !h->sample(h->sample_context,to,next))return dmcap_false(__FILE__,__func__,__LINE__);
    float velocity_step=velocity_weight*step,delta[3];
    for(unsigned i=0;i<3;i++) {
        float displacement=next[i]-previous[i];
        float base=h->source.velocity[i]*velocity_step;
        /* OriginalY orders its FMA operands opposite to X/Z. */
        delta[i]=i==1?fmaf(h->source.velocity[i],velocity_step,displacement*track_weight):
            fmaf(displacement,track_weight,base);
        delta[i]=delta[i]*h->source.scale[i];
    }
    dire_engine_root_rotate(delta,h->source.angle);
    for(unsigned i=0;i<3;i++)position[i]=position[i]+delta[i];
    /* Source writes unit40 only. The separate source-frame position stage
     * publishes it before physics; never consume native root a second time. */
    return p->native->write(p->native->context,p->native->actor+0x40,position,12);
}
#endif
