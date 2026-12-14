/* Current native primary-motion queries for source action services.
 * Sample on each call, including after a same-dispatch native play. No
 * cached completion, synthetic delay, frame-window approximation or guest
 * call inside a callback is needed for these scalar getters. */
#ifndef DIRE_ENGINE_MOTION_H
#define DIRE_ENGINE_MOTION_H
#include "dire_engine_inputs.h"
#include "dire_frame_window.h"

/* These are source-owned fields. No GU offset equivalence is assumed.
 * The source capture provider must supply them for this invocation. */
typedef struct {
    float dt,delay;
    uint32_t updates,flags;
    bool ready;
} DireFrameSource;
typedef struct {
    float previous;                   /* sourceD1C, independent of29C */
    bool ready;
} DirePresentationSource;

typedef struct {
    DireCombatNative *native;
    DireEngineRead read;
    void *read_context;
    DireBattleHost other;
    DireFrameSource frame;
    DirePresentationSource *presentation;
} DireEngineMotion;

static inline bool dire_engine_motion_window(DireEngineMotion *h,DireBattleCommand *q) {
    if(!h->frame.ready)return dmcap_false(__FILE__,__func__,__LINE__);
    if(q->api==DM_PRESENTATION_FRAME && (!h->presentation || !h->presentation->ready))return dmcap_false(__FILE__,__func__,__LINE__);
    /* Primary native294->4F4,29C->4FC,2A0->500,2A4->504,
     * 2A8->508,2AC->50C. The intervening4F8 weight is not imported. */
    float raw[7];
    if(!h->read(h->read_context,h->native->actor+0x4f4,raw,sizeof raw))return dmcap_false(__FILE__,__func__,__LINE__);
    DireFrameWindow c={raw[2],raw[3],raw[4],raw[5],raw[6],raw[0],
        h->frame.dt,h->frame.delay,h->frame.updates,h->frame.flags};
    if(q->api==DM_PRESENTATION_FRAME)
        q->result=dire_frame_presentation_gate(&c,h->presentation->previous,q->a[0],q->fp[0],q->fp[1]);
    else if(q->api==DM_FRAME)q->result=dire_frame_gate(&c,q->a[0],q->fp[0],q->fp[1]);
    else {
        float fraction;
        unsigned result=dire_frame_fraction(&c,q->a[0],q->fp[0],q->fp[1],&fraction);
        q->result=result;q->float_result=fraction;
    }
    return true;
}
static inline bool dire_engine_motion_call(void *context,DireBattleCommand *q) {
    DireEngineMotion *h=context;unsigned offset=0;
    switch(q->api) {
    case DM_FRAME:case 0x25b9420:case DM_PRESENTATION_FRAME:return dire_engine_motion_window(h,q);
    case 0x25b9408:
        if(!h->presentation || !h->presentation->ready)return dmcap_false(__FILE__,__func__,__LINE__);
        q->float_result=h->presentation->previous;return true;
    case DM_DONE: {
        /* Source25B9778 ->2A3BA44 tests primary model flags bit2.
         * GU B0A84 ->950BCC tests the same bit at actor4B6. */
        uint8_t flags;
        if(!h->read(h->read_context,h->native->actor+0x4b6,&flags,1))return dmcap_false(__FILE__,__func__,__LINE__);
        q->result=(flags>>2)&1u;return true;
    }
    case DM_RATE:case 0x25b93f8:offset=0x50c;break;
    case 0x25b9400:offset=0x500;break;
    case 0x25b9410:offset=0x504;break;
    default:return h->other.call(h->other.context,q);
    }
    /* GU B09BC/B09E4/B09F0 read rate/current/end. Source25B93EC
     * adds rate to itself; GU B09CC instead multiplies by actor dt and
     * is NOT its equivalent. Source time remains an explicit producer. */
    float value;
    if(!h->read(h->read_context,h->native->actor+offset,&value,4))return dmcap_false(__FILE__,__func__,__LINE__);
    q->float_result=q->api==DM_RATE?value+value:value;
    return true;
}
static inline bool dire_engine_motion_flags(void *context,unsigned object,unsigned flags) {
    DireEngineMotion *h=context;
    return h->other.effect_flags(h->other.context,object,flags);
}
#endif
