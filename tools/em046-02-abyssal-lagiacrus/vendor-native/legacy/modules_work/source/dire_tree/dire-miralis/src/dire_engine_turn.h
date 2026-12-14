/* Original25BC54C/71C and em075 virtual27C=25BE954. Reuse the source
 * playback wrapper and exact frame predicates, not GU77370/795AC policies.
 * The four real em075 tables all use yaw (flags20 is not implemented). */
#ifndef DIRE_ENGINE_TURN_H
#define DIRE_ENGINE_TURN_H
#include "dire_engine_playback.h"
#include "dire_engine_common_pose.h"
#include "dire_engine_wall.h"

typedef struct {uint16_t clip;int32_t blend,start;uint32_t flags;} DireTurnRecipe;
typedef struct {
    uint32_t address;
    int32_t begin,end,cutoff;
    uint16_t large,small;
    DireTurnRecipe recipe[3];
} DireSourceTurnTable;
#include "dire_source_turn_data.h"
typedef struct {uint32_t target;uint8_t small,flags;} DireSourceTurnState; /*324/476/477*/
typedef struct {
    DireEnginePlayback *playback;
    DireEngineMotion *motion;
    DireBattleHost other;
    DireSourceTurnState state;
} DireEngineTurn;

static inline unsigned dire_turn_abs(int32_t v) {return v<0?0u-(uint32_t)v:(uint32_t)v;}
static inline uint32_t dire_turn_unsigned(float v) {
    if(!(v<2147483648.0f))return dire_common_pose_integer(v-2147483648.0f)+0x80000000u;
    return dire_common_pose_integer(v);
}
/*25AF794: comparison is strict; stepped results wrap, snapped results retain r4.*/
static inline uint32_t dire_turn_approach(uint32_t desired,uint32_t current,unsigned speed,float dt) {
    float time=dt*0.5f;float amount=(float)speed*time;
    uint32_t step=dire_turn_unsigned(amount);
    uint16_t delta=(uint16_t)(desired-current);
    if(dire_turn_abs((int16_t)delta)<step)return desired;
    return (uint16_t)(current+(delta<0x8000u?step:0u-step));
}
static inline void dire_engine_turn_apply(DireSourceTurnState *s,uint32_t *axis,int32_t delta,
        unsigned speed,float dt) {
    float time=dt*0.5f;float amount=(float)speed*time;
    uint32_t step=dire_turn_unsigned(amount);
    if(dire_turn_abs(delta)<step)*axis=s->target;
    else if(s->flags&2)*axis+=step;
    else if((s->flags&4) || delta<0)*axis-=step;
    else *axis+=step;
}
static inline bool dire_engine_turn_query(DireEngineTurn *h,unsigned api,unsigned mode,
        float begin,float end,unsigned *result,float *value) {
    DireBattleCommand q={.api=api,.a={mode},.fp={begin,end}};
    if(!dire_engine_motion_call(h->motion,&q))return dmcap_false(__FILE__,__func__,__LINE__);
    if(result)*result=q.result;
    if(value)*value=q.float_result;
    return true;
}
static inline bool dire_engine_turn_base(DireEngineTurn *h,const DireSourceTurnTable *t,unsigned *out) {
    float duration,rate;unsigned angle;
    if(h->state.small) {
        if(t->cutoff>0)duration=(float)t->cutoff;
        else if(!dire_engine_turn_query(h,0x25b9410,0,0,0,NULL,&duration))return dmcap_false(__FILE__,__func__,__LINE__);
        angle=t->small;
    } else {
        if(!t->begin && !t->end) {
            if(!dire_engine_turn_query(h,0x25b9410,0,0,0,NULL,&duration))return dmcap_false(__FILE__,__func__,__LINE__);
        } else duration=(float)t->end;
        duration=duration-(float)t->begin;angle=t->large;
    }
    if(!dire_engine_turn_query(h,DM_RATE,0,0,0,NULL,&rate))return dmcap_false(__FILE__,__func__,__LINE__);
    float frames=duration/rate;float value=(float)angle/frames;
    *out=(uint16_t)dire_common_pose_integer(ceilf(value));return true;
}
static inline bool dire_engine_turn_speed(DireEngineTurn *h,const DireSourceTurnTable *t,
        int32_t delta,unsigned flags,unsigned *out) {
    float end,fraction=1;unsigned gate,base;
    if(h->state.small && t->cutoff>0) {
        end=(float)t->cutoff;
        if(!dire_engine_turn_query(h,DM_FRAME,1,end,0,&gate,NULL))return dmcap_false(__FILE__,__func__,__LINE__);
        if(gate){*out=0;return true;}
    } else if(h->state.small || (!t->begin && !t->end)) {
        if(!dire_engine_turn_query(h,0x25b9410,0,0,0,NULL,&end))return dmcap_false(__FILE__,__func__,__LINE__);
    } else {
        if(!dire_engine_turn_query(h,0x25b9420,3,(float)t->begin,(float)t->end,&gate,&fraction))return dmcap_false(__FILE__,__func__,__LINE__);
        if(!gate){*out=0;return true;}
        end=(float)t->end;
    }
    if(!dire_engine_turn_base(h,t,&base))return dmcap_false(__FILE__,__func__,__LINE__);
    float scaled=(float)base*fraction;
    unsigned speed=(uint16_t)dire_common_pose_integer(scaled);
    if(flags&1) {
        float remaining=(flags&2)?(float)(uint16_t)delta:
            (flags&4)?(float)(65536u-(uint16_t)delta):(float)dire_turn_abs(delta);
        float cursor;
        if(!dire_engine_turn_query(h,0x25b9400,0,0,0,NULL,&cursor))return dmcap_false(__FILE__,__func__,__LINE__);
        float window=end-cursor,value=remaining;
        /* PPC ble only branches on LE; unordered follows the division. */
        if(!(window<=0)) {
            float rate;
            if(!dire_engine_turn_query(h,DM_RATE,0,0,0,NULL,&rate))return dmcap_false(__FILE__,__func__,__LINE__);
            float frames=window/rate;value=ceilf(remaining/frames);
        }
        unsigned cap=(uint16_t)dire_common_pose_integer(value);
        if(cap<speed)speed=cap;
    }
    *out=speed;return true;
}
static inline bool dire_engine_turn_select(DireEngineTurn *h,const DireSourceTurnTable *t,int32_t delta) {
    h->state.small=t->small && dire_turn_abs(delta)<=t->small;
    const DireTurnRecipe *r=&t->recipe[h->state.small?0:delta<0?2:1];
    DireBattleCommand q={.api=DM_PLAY,.a={r->clip,(uint32_t)r->blend,(uint32_t)r->start,r->flags}};
    return dire_engine_playback_call(h->playback,&q);
}
static inline bool dire_engine_turn_begin(DireEngineTurn *h,const DireSourceTurnTable *t,
        unsigned mode,unsigned flags,uint32_t offset) {
    if(flags&0x20)return dmcap_false(__FILE__,__func__,__LINE__); /* alternate axis/25BBDA0 is not used by em075 */
    DireBattleState *b=&h->playback->actor->update.flow.battle;
    h->state.small=0;h->state.flags=(uint8_t)flags;
    unsigned target;
    target=dire_engine_wall_direction(b->position,b->target);
    h->state.target=mode==2?offset:target+(mode==1?0x8000u:0)+offset;
    int32_t delta=(int16_t)(h->state.target-b->direction);
    if(!dire_engine_turn_select(h,t,delta))return dmcap_false(__FILE__,__func__,__LINE__);
    unsigned speed;
    if(!dire_engine_turn_speed(h,t,delta,h->state.flags,&speed))return dmcap_false(__FILE__,__func__,__LINE__);
    if(speed)dire_engine_turn_apply(&h->state,&b->direction,delta,speed,h->motion->frame.dt);
    if(h->state.small && !(h->state.flags&8))b->source_d18=1; /*25BA974*/
    return true;
}
static inline bool dire_engine_turn_update(DireEngineTurn *h,const DireSourceTurnTable *t,unsigned *out) {
    if(h->state.flags&0x20)return dmcap_false(__FILE__,__func__,__LINE__);
    DireBattleState *b=&h->playback->actor->update.flow.battle;
    float blend;
    if(!h->playback->read(h->playback->read_context,h->playback->native->actor+0x4f4,&blend,4))return dmcap_false(__FILE__,__func__,__LINE__);
    *out=0;
    /*22775B0 is blend>0; unordered blend is false. Inner blt is !LT. */
    if(blend>0 && !(h->motion->frame.flags&1)) {
        float remaining=blend-h->motion->frame.dt;
        if(!(remaining<0))return true;
    }
    int32_t delta=(int16_t)(h->state.target-b->direction);
    unsigned speed;
    if(!dire_engine_turn_speed(h,t,delta,h->state.flags,&speed))return dmcap_false(__FILE__,__func__,__LINE__);
    if(h->state.small || (!t->begin && !t->end) || speed)
        dire_engine_turn_apply(&h->state,&b->direction,delta,speed,h->motion->frame.dt);
    unsigned eligible=0,done;
    if(h->state.small && t->cutoff>0) {
        if(!dire_engine_turn_query(h,DM_FRAME,1,(float)t->cutoff,0,&eligible,NULL))return dmcap_false(__FILE__,__func__,__LINE__);
    } else eligible=(h->state.flags&0x10)!=0;
    if(!dire_engine_turn_query(h,DM_DONE,0,0,0,&done,NULL))return dmcap_false(__FILE__,__func__,__LINE__);
    if(done || eligible) {
        delta=(int16_t)(h->state.target-b->direction);
        unsigned base;
        if(!dire_engine_turn_base(h,t,&base))return dmcap_false(__FILE__,__func__,__LINE__);
        if(dire_turn_abs(delta)<=base)*out=1;
        else {
            if(!dire_engine_turn_query(h,DM_DONE,0,0,0,&done,NULL))return dmcap_false(__FILE__,__func__,__LINE__);
            if(done) {
                if(h->state.flags&0x40)*out=1;
                else if(!dire_engine_turn_select(h,t,delta))return dmcap_false(__FILE__,__func__,__LINE__);
            }
        }
    }
    if(h->state.small && !(h->state.flags&8))b->source_d18=1;
    return true;
}
static inline bool dire_engine_turn_call(void *context,DireBattleCommand *q) {
    DireEngineTurn *h=context;
    /* Shared205D138 producer also serves source bone aim. Reuse the already
     * checked wall direction quantizer; target refresh25A2CBC stays external. */
    if(q->api==0x205d138) {
        q->result=dire_engine_wall_direction(q->local,q->local+4);return true;
    }
    if(q->api!=0x25af794 && q->api!=0x25bb350 && q->api!=0x25bb568 &&
       q->api!=0x25bc54c && q->api!=0x25bc71c)return h->other.call(h->other.context,q);
    if(!h->motion->frame.ready)return dmcap_false(__FILE__,__func__,__LINE__);
    DireBattleState *b=&h->playback->actor->update.flow.battle;
    if(q->api==0x25af794) {
        q->result=dire_turn_approach(q->a[0],q->a[1],q->a[2],h->motion->frame.dt);return true;
    }
    if(q->api==0x25bb350) {
        unsigned desired;
        desired=dire_engine_wall_direction(b->position,b->target);
        b->direction=dire_turn_approach(desired,(uint16_t)b->direction,q->a[0],h->motion->frame.dt);
        q->result=(uint16_t)b->direction==desired;return true;
    }
    if(q->api==0x25bb568) {
        float rate,fraction;unsigned gate;
        if(!dire_engine_turn_query(h,DM_RATE,0,0,0,NULL,&rate))return dmcap_false(__FILE__,__func__,__LINE__);
        float time=h->motion->frame.dt*0.5f;float factor=rate*time;
        if(!dire_engine_turn_query(h,0x25b9420,4,q->fp[0],q->fp[1],&gate,&fraction))return dmcap_false(__FILE__,__func__,__LINE__);
        if(gate) {
            float duration=q->fp[1]-q->fp[0];float scaled=factor*fraction;
            float amount=(float)(int32_t)q->a[0]/duration;float value=amount*scaled;
            b->direction+=dire_common_pose_integer(value);
        }
        return true;
    }
    const DireSourceTurnTable *table=NULL;
    for(unsigned i=0;i<sizeof dire_source_turn_tables/sizeof *dire_source_turn_tables;i++)
        if(dire_source_turn_tables[i].address==q->a[0])table=&dire_source_turn_tables[i];
    if(!table)return dmcap_false(__FILE__,__func__,__LINE__);
    if(q->api==0x25bc54c)return dire_engine_turn_begin(h,table,q->a[1],q->a[2],q->a[3]);
    return dire_engine_turn_update(h,table,&q->result);
}
static inline bool dire_engine_turn_flags(void *context,unsigned object,unsigned flags) {
    DireEngineTurn *h=context;return h->other.effect_flags(h->other.context,object,flags);
}
#endif
