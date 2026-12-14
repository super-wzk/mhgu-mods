/* Source22777B8 control flow, including the AFTER-model root consumer.
 * Native951168 is the model-only counterpart of2A3A908. Never call71A40
 * here: it also runs GU clock policy/root/actor callbacks. Source22775CC
 * remains an explicit root service, including its C70 compensation branch. */
#ifndef DIRE_ENGINE_ANIMATION_H
#define DIRE_ENGINE_ANIMATION_H
#include "dire_engine_playback.h"

typedef bool (*DireAnimationRoot)(void *,float,float,bool);
typedef struct {
    void *context;
    DireAnimationRoot root;
    bool owned;
} DireEngineAnimation;

static inline bool dire_engine_animation_flags(DireEnginePlayback *p,unsigned set,unsigned clear) {
    uint32_t flags;
    if(!p->read(p->read_context,p->native->actor+0x4bc,&flags,4))return dmcap_false(__FILE__,__func__,__LINE__);
    flags=(flags&~clear)|set;
    return p->native->write(p->native->context,p->native->actor+0x4bc,&flags,4);
}
static inline bool dire_engine_animation_model(DireEnginePlayback *p) {
    unsigned args[]={p->native->actor},result;
    if(!p->native->call(p->native->context,0x951168,args,1,NULL,0,&result))return dmcap_false(__FILE__,__func__,__LINE__);
    return !p->model_root || p->model_root(p->root_context);
}
static inline bool dire_engine_animation_step(DireEngineAnimation *h,DireEnginePlayback *p) {
    if(!h->owned || !h->root || !p->frame->ready || !p->presentation)return dmcap_false(__FILE__,__func__,__LINE__);
    DireFrameSource *s=p->frame;
    float current;
    if(!p->read(p->read_context,p->native->actor+0x500,&current,4))return dmcap_false(__FILE__,__func__,__LINE__);
    *p->presentation=(DirePresentationSource){current,true}; /* D1C before ANY update */
    if(s->delay>0) { /* PPC ble is !GT, including unordered comparisons. */
        s->delay=s->delay-s->dt;
        return dire_engine_animation_flags(p,0x10,0) && dire_engine_animation_model(p);
    }
    if(!dire_engine_animation_flags(p,0,0x10))return dmcap_false(__FILE__,__func__,__LINE__);
    uint16_t mode;
    float before;
    if(!p->read(p->read_context,p->native->actor+0x4b6,&mode,2) ||
       !p->read(p->read_context,p->native->actor+0x4f4,&before,4))return dmcap_false(__FILE__,__func__,__LINE__);
    float remaining=0;
    bool blending=before>0;
    if(blending) {
        remaining=before-s->dt;
        if(remaining<0) {
            if(!(s->flags&1)) {
                float previous,rate;
                if(!p->read(p->read_context,p->native->actor+0x4fc,&previous,4) ||
                   !p->read(p->read_context,p->native->actor+0x50c,&rate,4))return dmcap_false(__FILE__,__func__,__LINE__);
                float advanced=fmaf(-remaining,rate,previous);
                if(!p->native->write(p->native->context,p->native->actor+0x500,&advanced,4) ||
                   !p->native->write(p->native->context,p->native->actor+0x4fc,&advanced,4))return dmcap_false(__FILE__,__func__,__LINE__);
            }
            remaining=0;
        }
    }
    if(!(s->flags&1) && remaining>0) {
        if(!dire_engine_animation_flags(p,0x10,0))return dmcap_false(__FILE__,__func__,__LINE__);
    } else {
        s->updates++; /* unsigned source D64, including overflow */
        if(!(s->flags&1) && !dire_engine_animation_flags(p,0,0x10))return dmcap_false(__FILE__,__func__,__LINE__);
    }
    float *hold=&p->actor->update.flow.battle.source_d18;
    bool held=*hold>0;
    if(held)*hold=*hold-s->dt; /* D18, NOT D14 or a native alias */
    if(((s->flags&3)==3 && before>0) || held)
        return dire_engine_animation_flags(p,1,0) && dire_engine_animation_model(p);
    if(!dire_engine_animation_flags(p,0,1) || !dire_engine_animation_model(p))return dmcap_false(__FILE__,__func__,__LINE__);
    if(!blending) {
        if(!(mode&2))return true;
        return h->root(h->context,0,1,false);
    }
    float weight,duration;
    if(!p->read(p->read_context,p->native->actor+0x510,&weight,4))return dmcap_false(__FILE__,__func__,__LINE__);
    if(s->dt==0)return true;
    if(!p->read(p->read_context,p->native->actor+0x4f0,&duration,4))return dmcap_false(__FILE__,__func__,__LINE__);
    float interval=s->dt;
    if(interval>duration)interval=duration;
    float complement=1-weight;
    if(s->flags&1) {
        float after;
        if(!p->read(p->read_context,p->native->actor+0x4f4,&after,4))return dmcap_false(__FILE__,__func__,__LINE__);
        if(!(after>0))return true;
        /* Root service must first subtract source C70/C74/C78 from source
         * unit40/44/48, THEN execute22775CC with these weights. */
        return h->root(h->context,weight,complement,true);
    }
    float ratio=before/interval;
    if(ratio<1){weight=weight*ratio;complement=complement*ratio;}
    return h->root(h->context,weight,complement,false);
}
#endif
