/* Source25BB8E8/25BBA04, actual em075 calls use flags0. Distance counts
 * source460 and current40-previous50 projected on the source heading. It
 * never replaces position with the target. Nonzero flag variants remain gaps. */
#ifndef DIRE_ENGINE_TRAVEL_H
#define DIRE_ENGINE_TRAVEL_H
#include "dire_engine_turn.h"
#include "dire_engine_common_motion.h"
typedef struct {
    DireEnginePlayback *playback;
    DireCommonPoseSource *pose;
    DireWallSource *wall;
    DireCommonMotion *motion;
    DireBattleHost other;
    uint16_t flags; /* source474 */
} DireEngineTravel;
static inline bool dire_engine_travel_begin(DireEngineTravel *h,unsigned flags,float offset) {
    if(flags || !h->pose->ready)return dmcap_false(__FILE__,__func__,__LINE__);
    DireBattleState *b=&h->playback->actor->update.flow.battle;
    /*25AD3CC: source A0*A4 divided by actual em075 metadata+8=2. */
    float scale=h->pose->base_scale*h->pose->scale_rate;
    float factor=scale/2.0f;float extra=offset*factor;
    float dx=b->target[0]-b->position[0],dz=b->target[2]-b->position[2];
    float length2=fmaf(dx,dx,dz*dz);
    float length=length2<=0?0:dire_common_motion_length(length2);
    b->target_distance=length+extra;
    if(b->target_distance<0){b->target_distance=0;b->source_d18=1;}
    h->flags=0;
    for(unsigned i=0;i<3;i++)h->motion->displacement[i]=0; /* W survives205B9A0 */
    return true;
}
static inline bool dire_engine_travel_update(DireEngineTravel *h,unsigned offset,
        unsigned speed,unsigned *out) {
    if(h->flags || !h->playback->frame->ready || !h->wall->ready || !h->motion->ready)return dmcap_false(__FILE__,__func__,__LINE__);
    DireBattleState *b=&h->playback->actor->update.flow.battle;
    float v[3]={0,0,1};dire_engine_wall_rotate(v,offset+b->direction);
    float dy=b->position[1]-h->wall->previous[1];
    float dx=b->position[0]-h->wall->previous[0];
    float dz=b->position[2]-h->wall->previous[2];
    float travelled=fmaf(h->motion->displacement[2],v[2],
        fmaf(h->motion->displacement[0],v[0],h->motion->displacement[1]*v[1]));
    float current=fmaf(dz,v[2],fmaf(dx,v[0],dy*v[1]));
    b->target_distance=b->target_distance-travelled;
    float remaining=b->target_distance-current;
    if(!(remaining>0)){b->target_distance=0;*out=1;return true;}
    unsigned desired=dire_engine_wall_direction(b->position,b->target);
    desired=(uint16_t)(desired-offset);
    b->direction=dire_turn_approach(desired,(uint16_t)b->direction,speed,h->playback->frame->dt);
    *out=0;return true;
}
static inline bool dire_engine_travel_call(void *context,DireBattleCommand *q) {
    DireEngineTravel *h=context;
    if(q->api==0x25a5f7c || q->api==0x25ad3cc) {
        if(!h->pose->ready)return dmcap_false(__FILE__,__func__,__LINE__);
        float scale=h->pose->base_scale*h->pose->scale_rate;
        q->float_result=q->api==0x25ad3cc?scale/2.0f:scale;return true;
    }
    if(q->api==0x25bb8e8)return dire_engine_travel_begin(h,q->a[0],q->fp[0]);
    if(q->api==0x25bba04)return dire_engine_travel_update(h,q->a[0],q->a[1],&q->result);
    return h->other.call(h->other.context,q);
}
static inline bool dire_engine_travel_flags(void *context,unsigned object,unsigned flags) {
    DireEngineTravel *h=context;return h->other.effect_flags(h->other.context,object,flags);
}
#endif
