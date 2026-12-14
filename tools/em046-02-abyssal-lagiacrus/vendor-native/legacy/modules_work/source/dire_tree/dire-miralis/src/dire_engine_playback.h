/* Source25AC954/25ACA08/25B9058/25B90B4 -> retained GU model player.
 * Never call AFDA4: its lock, rate, transition and layer-reset policies are
 * Fatalis policies, not the source wrappers. Source-only inputs stay explicit. */
#ifndef DIRE_ENGINE_PLAYBACK_H
#define DIRE_ENGINE_PLAYBACK_H
#include "dire_engine_motion.h"

typedef struct {
    uint8_t state_3f7;
    bool factor_present,ready;
    float factor;                     /* optional status+38 value */
} DirePlaybackSource;
typedef struct {
    float factor_8e4,duration_d6c,previous_d1c;
    uint32_t field_d68;
    uint8_t result_d70;
} DirePlaybackState;

typedef bool (*DirePlaybackRootStage)(void *);
typedef struct {
    DireCombatOwner *actor;
    DireCombatNative *native;
    DireEngineRead read;
    void *read_context;
    DireFrameSource *frame;
    DirePresentationSource *presentation;
    DirePlaybackSource source;
    DirePlaybackState state;
    DireBattleHost other;
    void *root_context;
    DirePlaybackRootStage prepare_root,model_root;
} DireEnginePlayback;

static inline bool dire_engine_playback_weights(DireEnginePlayback *h) {
    float one=1,zero=0;
    /* Reuse the verified22789F8 -> native layer weights from
     * dire_motion_native_pair; no primary restart or world-root write. */
    if(!h->native->write(h->native->context,h->native->actor+0x4f8,&one,4) ||
       !h->native->write(h->native->context,h->native->actor+0x638,&zero,4))return dmcap_false(__FILE__,__func__,__LINE__);
    h->actor->update.flow.battle.lean=0;return true;
}
static inline float dire_engine_playback_duration(int32_t blend,unsigned *flags) {
    /*227873C negates in32 bits, converts tofloat32, adds the actual2.0
     * bias, fctiwz, then converts back. INT_MIN and invalid conversion are
     * kept; using abs(), ceil(), or a guessed half-frame changes behavior. */
    uint32_t magnitude=(uint32_t)blend;
    if(blend<0){*flags|=2;magnitude=0u-magnitude;}
    float value=(float)(int32_t)magnitude;
    if(value>0) {
        value=value+2.0f;
        int32_t integer=INT32_MIN;
        if(value>=-2147483648.0f && value<2147483648.0f)integer=(int32_t)value;
        value=(float)integer;
    }
    return value;
}
/*25AC844 is shared by primary and overlay wrappers. */
static inline bool dire_engine_playback_rate(DireEnginePlayback *h,float *rate) {
    if(!h->source.ready)return dmcap_false(__FILE__,__func__,__LINE__);
    float factor=1;
    unsigned category=h->actor->update.flow.category;
    if(h->source.state_3f7==2 && category!=10 && category!=11 && category!=14 &&
       category!=13 && h->source.factor_present)factor=h->source.factor;
    *rate=h->actor->common.movement_rate*factor;return true;
}
static inline bool dire_engine_playback_call(void *context,DireBattleCommand *q) {
    DireEnginePlayback *h=context;
    if(q->api==0x25ac8e4) {
        if(!dire_engine_playback_weights(h))return dmcap_false(__FILE__,__func__,__LINE__);
        q->result=0;return true;
    }
    bool conditional=q->api==0x25b9058 || q->api==0x25b90b4;
    if(q->api!=DM_PLAY && q->api!=DM_PLAY_DEFAULT && !conditional)
        return h->other.call(h->other.context,q);
    if(conditional) {
        uint16_t current;
        if(!h->read(h->read_context,h->native->actor+0x4b4,&current,2))return dmcap_false(__FILE__,__func__,__LINE__);
        /* The private merged bank uses source logical IDs directly. Do not
         * decode it as the source's packed bank-byte animation identifier. */
        if((unsigned)current==q->a[0]){q->result=0;return true;}
    }
    if((h->actor->update.flow.battle.record_flags&4) || !q->a[0]) {
        q->result=0;return true;
    }
    if(!h->source.ready || !h->frame->ready)return dmcap_false(__FILE__,__func__,__LINE__);
    unsigned channels;
    if(!h->read(h->read_context,h->native->actor+0x4a4,&channels,4))return dmcap_false(__FILE__,__func__,__LINE__);
    h->state.factor_8e4=1;
    float rate;
    if(!dire_engine_playback_rate(h,&rate))return dmcap_false(__FILE__,__func__,__LINE__);
    unsigned flags=(q->api==DM_PLAY_DEFAULT || q->api==0x25b90b4)?0:q->a[3];
    float duration=dire_engine_playback_duration((int32_t)q->a[1],&flags);
    h->frame->flags=flags;
    unsigned result=0;
    for(unsigned channel=1;channel<channels;channel++) {
        unsigned args[]={h->native->actor,channel,0xffff,0};float fp[]={0,0,1};
        /* Every source virtualEC, including overlay retirement, captures
         * the outgoing primary velocity BEFORE the model player runs. */
        if(h->prepare_root && !h->prepare_root(h->root_context))return dmcap_false(__FILE__,__func__,__LINE__);
        if(!h->native->call(h->native->context,0x954640,args,4,fp,3,&result))return dmcap_false(__FILE__,__func__,__LINE__);
    }
    float start=(float)(int32_t)q->a[2];
    if(start==0){h->frame->updates=0;h->state.field_d68=0;}
    h->state.duration_d6c=duration;
    if(rate!=0)duration=duration/rate;
    unsigned args[]={h->native->actor,0,q->a[0],0};float fp[]={duration,start,rate};
    /* Incoming source flags live inD10, not GU model4BC. Passing flag1
     * here would disable the original world-root consumer as in preview. */
    if(h->prepare_root && !h->prepare_root(h->root_context))return dmcap_false(__FILE__,__func__,__LINE__);
    if(!h->native->call(h->native->context,0x954640,args,4,fp,3,&result))return dmcap_false(__FILE__,__func__,__LINE__);
    if(!h->read(h->read_context,h->native->actor+0x500,&h->state.previous_d1c,4))return dmcap_false(__FILE__,__func__,__LINE__);
    if(h->presentation)*h->presentation=(DirePresentationSource){h->state.previous_d1c,true};
    h->state.result_d70=(uint8_t)result;
    if(!dire_engine_playback_weights(h))return dmcap_false(__FILE__,__func__,__LINE__);
    q->result=0;return true; /* native result0 is not bridge failure */
}
static inline bool dire_engine_playback_flags(void *context,unsigned object,unsigned flags) {
    DireEnginePlayback *h=context;
    return h->other.effect_flags(h->other.context,object,flags);
}
#endif
