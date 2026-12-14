/* Source258EC30 -> original geometry/aim and retained native overlay.
 * Resolve source IDs through the current native world matrices, retaining
 * original missing-ID semantics; IDs are never49-bone indices. */
#ifndef DIRE_ENGINE_AIM_H
#define DIRE_ENGINE_AIM_H
#include "dire_engine_playback.h"
#include "dire_motion_native.h"
#include "dire_source_bone_map.h"
typedef bool (*DireEngineAimBone)(void *,unsigned,float *);
typedef struct {
    void *context;
    DireEngineAimBone bone;
    bool ready;
} DireAimSource;
typedef struct {
    DireEnginePlayback *playback;
    DireAimSource source;
    DireBattleHost other;
    DireAimState *pending;
} DireEngineAim;
/* Original227AFCC/2277054/2A29B00 and retained GU C1628 have
 * the same ID-remap/live-world-matrix/root-fallback semantics. C1660 is
 * unsuitable: its absent-bone fallback selects bone0 rather than owner B0. */
static inline bool dire_engine_aim_native_bone(void *context,unsigned identifier,float *out) {
    DireEngineAim *h=context;DireEnginePlayback *p=h->playback;
    unsigned source_id=identifier&255u;
    /* Converted MOD absent slots are0; source absent slots areFF. C1628
     * takes signed -1 to return owner B0 before consulting the native map. */
    unsigned native_id=dire_source_bone_map[source_id]==255?UINT32_MAX:source_id;
    unsigned args[]={p->native->actor,native_id},matrix=0;
    if(!p->native->call(p->native->context,0xc1628,args,2,NULL,0,&matrix))return dmcap_false(__FILE__,__func__,__LINE__);
    return p->read(p->read_context,matrix,out,64);
}
static inline void dire_engine_aim_native_source(DireEngineAim *h) {
    h->source=(DireAimSource){h,dire_engine_aim_native_bone,true};
}
static inline bool dire_engine_aim_direction(void *context,const float *origin,
        const float *target,uint16_t *out) {
    DireEngineAim *h=context;unsigned direction;
    if(!dire_battle_direction(&h->other,origin,target,&direction))return dmcap_false(__FILE__,__func__,__LINE__);
    *out=(uint16_t)direction;return true;
}
static inline bool dire_engine_aim_apply(void *context,const DirePairedMotion *pair) {
    DireEngineAim *h=context;DireEnginePlayback *p=h->playback;
    /*258EC30 queries/truncates the primary cursor only after approach,
     * never on a deadzone skip. Preserve that service order. */
    float cursor;
    if(!p->read(p->read_context,p->native->actor+0x500,&cursor,4))return dmcap_false(__FILE__,__func__,__LINE__);
    DirePairedMotion selected=*pair;
    selected.start=INT32_MIN;
    if(cursor>=-2147483648.0f && cursor<2147483648.0f)selected.start=(int32_t)cursor;
    /*25B9124's record9C lock suppresses only the player.25B91CC still
     * sets BOTH weights, and258EC30 then sets D10 bit0 even when locked. */
    if(p->actor->update.flow.battle.record_flags&4)
        return dire_motion_native_weights(p->native,&selected);
    float rate;
    if(!dire_engine_playback_rate(p,&rate))return dmcap_false(__FILE__,__func__,__LINE__);
    h->pending->flags=0; /*2278A08 writes flags0 before the layer player. */
    p->frame->flags=0;
    if(p->prepare_root && !p->prepare_root(p->root_context))return dmcap_false(__FILE__,__func__,__LINE__);
    return dire_motion_native_pair(p->native,&selected,rate);
}
static inline bool dire_engine_aim_call(void *context,DireBattleCommand *q) {
    DireEngineAim *h=context;DireEnginePlayback *p=h->playback;
    if(q->api!=0x258ec30)return h->other.call(h->other.context,q);
    if(!h->source.ready || !h->source.bone || !p->frame->ready)return dmcap_false(__FILE__,__func__,__LINE__);
    DireBattleState *b=&p->actor->update.flow.battle;
    DireAimInput input={.range=q->fp[0],.speed=q->fp[1],.deadzone=q->fp[2],
        .dt=p->frame->dt,.positive=(uint16_t)q->a[0],.negative=(uint16_t)q->a[1],
        .offset=(uint16_t)q->a[2]};
    memcpy(input.position,b->position,sizeof input.position);
    memcpy(input.target,b->target,sizeof input.target);
    memcpy(input.local,q->local,sizeof input.local);
    if(!h->source.bone(h->source.context,q->a[3],input.bone))return dmcap_false(__FILE__,__func__,__LINE__);
    DireAimState state={b->lean,p->frame->flags};
    DireAimServices services={h,dire_engine_aim_direction,dire_engine_aim_apply};
    h->pending=&state;
    bool ok=dire_aim_step(&state,&input,&services);
    h->pending=NULL;
    /* Approach precedes native playback in the source, even on transport
     * failure. Never publish a successful helper result after failure. */
    b->lean=state.weight;p->frame->flags=state.flags;
    if(!ok)return dmcap_false(__FILE__,__func__,__LINE__);
    q->float_result=state.weight;return true;
}
static inline bool dire_engine_aim_flags(void *context,unsigned object,unsigned flags) {
    DireEngineAim *h=context;
    return h->other.effect_flags(h->other.context,object,flags);
}
#endif
