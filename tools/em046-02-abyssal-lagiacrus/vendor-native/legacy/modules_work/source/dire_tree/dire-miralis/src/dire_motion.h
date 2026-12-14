/* Original motion semantics. Source clock samples are supplied by the owner;
 * no action anchor, private timer or alternate root-motion consumer exists. */
#ifndef DIRE_MOTION_H
#define DIRE_MOTION_H
#include <stdbool.h>
#include <math.h>
#include <stdlib.h>
#include "dire_motion_data.h"

typedef struct {float previous,current,end,loop,rate,dt;} DireMotionClock;
typedef struct {uint16_t yaw,target;uint8_t flags,small;} DireTurnState;
typedef struct {uint16_t clip;int32_t start;float primary,secondary;} DirePairedMotion;

typedef bool (*DireMotionPlay)(void *,const DireMotionRecipe *);
typedef bool (*DireMotionSample)(void *,DireMotionClock *);
typedef bool (*DireMotionDone)(void *,bool *);
typedef struct {void *context;DireMotionPlay play;DireMotionSample sample;DireMotionDone done;} DireTurnServices;

/* Source25BE954: small_angle==0 disables recipe0, including delta==0. */
static inline const DireMotionRecipe *dire_turn_select(const DireTurnTable *t,int16_t delta,uint8_t *small) {
    *small=t->small_angle && abs((int)delta)<=t->small_angle;
    return t->recipes+(*small?0:delta<0?2:1);
}
/* Reuse water's corrected25BBE48/25BC05C/25BC454 formulas. GU77478 drops
 * playback rate and77568 uses the next interval rather than the completed one. */
static inline uint16_t dire_turn_base(float begin,float end,unsigned angle,float rate) {
    return (uint16_t)(uint32_t)ceilf((float)angle/((end-begin)/(rate+rate)));
}
static inline float dire_turn_fraction(float begin,float end,const DireMotionClock *c) {
    float elapsed=c->current>=c->previous?c->current-c->previous:
        (c->end-c->previous)+(c->current-c->loop);
    if(elapsed==0)return 0;
    /* Source25B9420 first asks2278B5C mode8 about the current cursor.
     * A wrapped/newly installed cursor before begin does not turn merely
     * because the retained previous cursor was near that window. */
    if(c->current<begin || c->current>end+elapsed)return 0;
    float relative=c->previous-begin;
    float fraction=relative<0?1+relative/elapsed:
        1-((c->previous+(elapsed+elapsed))-(end+elapsed))/elapsed;
    return fmaxf(0,fminf(fraction,1));
}
static inline unsigned dire_turn_rate_fraction(const DireTurnTable *t,const DireTurnState *s,const DireMotionClock *c,bool capped,float fraction) {
    float begin=s->small?0:t->begin,end=s->small?t->small_end:t->end;
    bool window=s->small?end>0:(begin!=0 || end!=0);
    if(!window)end=c->end;
    unsigned base=dire_turn_base(begin,end,s->small?t->small_angle:t->angle,c->rate);
    if(!capped)return base;
    if(!window)fraction=1;
    unsigned speed=(uint16_t)(uint32_t)((float)base*fraction);
    if(s->flags&1) {
        int16_t delta=(int16_t)(s->target-s->yaw);
        float remaining=s->flags&2?(float)(uint16_t)delta:
            s->flags&4?(float)(65536-(uint16_t)delta):fabsf((float)delta);
        unsigned limit=(uint16_t)(uint32_t)(end>c->previous?
            ceilf(remaining/((end-c->previous)/(c->rate+c->rate))):remaining);
        if(limit<speed)speed=limit;
    }
    return speed;
}
static inline unsigned dire_turn_rate(const DireTurnTable *t,const DireTurnState *s,const DireMotionClock *c,bool capped) {
    return dire_turn_rate_fraction(t,s,c,capped,dire_turn_fraction(s->small?0:t->begin,s->small?t->small_end:t->end,c));
}
static inline void dire_turn_apply(DireTurnState *s,const DireMotionClock *c,unsigned speed) {
    unsigned step=(uint32_t)((float)speed*(c->dt*0.5f));
    int16_t delta=(int16_t)(s->target-s->yaw);
    if((unsigned)abs((int)delta)<step)s->yaw=s->target;
    else s->yaw=(uint16_t)(s->yaw+((s->flags&2)?(int)step:
        (s->flags&4) || delta<0?-(int)step:(int)step));
}
static inline void dire_turn_step(const DireTurnTable *t,DireTurnState *s,const DireMotionClock *c) {
    dire_turn_apply(s,c,dire_turn_rate(t,s,c,true));
}
static inline bool dire_turn_complete(const DireTurnTable *t,const DireTurnState *s,const DireMotionClock *c,bool motion_done) {
    return motion_done && ((s->flags&0x40) ||
        (unsigned)abs((int)(int16_t)(s->target-s->yaw))<=dire_turn_rate(t,s,c,false));
}
/* em075's four source tables all disable the small recipe. Target is the
 * source25BC54C direction/mode/offset result, supplied by the target owner.
 * The chosen heading is yaw or pitch according to source flag20. Sampling
 * AFTER play retains the installed clip's native clock/rate and blend. */
static inline bool dire_turn_bind(const DireTurnTable *t,DireTurnState *s,DireTurnServices *h) {
    const DireMotionRecipe *r=dire_turn_select(t,(int16_t)(s->target-s->yaw),&s->small);
    return h->play(h->context,r);
}
static inline bool dire_turn_begin(const DireTurnTable *t,DireTurnState *s,uint16_t target,
                                    uint8_t flags,DireTurnServices *h) {
    DireMotionClock c;s->target=target;s->flags=flags;s->small=0;
    return dire_turn_bind(t,s,h) && h->sample(h->context,&c) && (dire_turn_step(t,s,&c),true);
}
/* Source25BC71C, em075 small_angle0 tables: wait through blend, apply
 * completed interval, then finish or rebind according to residual angle.
 * A rebind never resets world XYZ and receives no extra step this update. */
static inline bool dire_turn_update(const DireTurnTable *t,DireTurnState *s,float blend,
    bool blend_flag1,DireTurnServices *h,bool *complete) {
    DireMotionClock c;bool done=false;*complete=false;
    if(!h->sample(h->context,&c))return dmcap_false(__FILE__,__func__,__LINE__);
    if(blend>0 && !blend_flag1 && blend-c.dt>=0)return true;
    float fraction=dire_turn_fraction(t->begin,t->end,&c);
    /*25B9420 uses the final partial blend interval specially. Its range
     * predicate can also suppress that interval when rate<1. */
    if(blend>0 && !blend_flag1) {
        if(-fmaf(c.rate,c.dt,-blend)>0)fraction=0;
        else if(c.current>=t->begin && c.current<=t->end+(c.current>=c.previous?
            c.current-c.previous:(c.end-c.previous)+(c.current-c.loop)) && blend-c.dt<0)
            fraction=-fmaf(blend-c.dt,c.rate,-c.previous)/c.dt;
    }
    dire_turn_apply(s,&c,dire_turn_rate_fraction(t,s,&c,true,fraction));
    if(!h->done(h->context,&done))return dmcap_false(__FILE__,__func__,__LINE__);
    if(!done && !(s->flags&0x10))return true;
    if((unsigned)abs((int)(int16_t)(s->target-s->yaw))<=dire_turn_rate(t,s,&c,false)) {
        *complete=true;return true;
    }
    /* Source calls motion-done again before reselection. Preserve the
     * service order, including same-update continuation at the caller. */
    if(!h->done(h->context,&done))return dmcap_false(__FILE__,__func__,__LINE__);
    if(!done)return true;
    if(s->flags&0x40){*complete=true;return true;}
    return dire_turn_bind(t,s,h);
}
/* Original25B9354: source time factor0.5, fused increment and signed clamp. */
static inline float dire_paired_approach(float current,float target,float speed,float dt) {
    float step=dt*0.5f;
    if(target>current) {
        current=fmaf(speed,step,current);
        if(current>target)current=target;
    } else if(target<current) {
        current=-fmaf(speed,step,-current);
        if(current<target)current=target;
    }
    if(current>1)current=1;
    else if(current< -1)current=-1;
    return current;
}
/* Original25B924C/25B91CC: rebind layer1 at integer primary cursor, blend0;
 * it is an overlay on the continuing primary motion, not another main play. */
static inline DirePairedMotion dire_paired_select(unsigned positive,unsigned negative,float weight,float cursor) {
    float primary=weight<0?1+weight:1-weight;
    DirePairedMotion r={(uint16_t)(weight<0?negative:positive),(int32_t)cursor,primary,1-primary};
    return r;
}
typedef struct {float weight;uint32_t flags;} DireAimState;
typedef struct {
    float bone[16],local[3],position[3],target[3];
    float range,speed,deadzone,cursor,dt;
    uint16_t positive,negative,offset;
} DireAimInput;
typedef bool (*DireAimDirection)(void *,const float *,const float *,uint16_t *);
typedef bool (*DireAimApply)(void *,const DirePairedMotion *);
typedef struct {void *context;DireAimDirection direction;DireAimApply apply;} DireAimServices;
/* Complete258EC30 after the native owner supplies the selected bone matrix.
 *205DE04's fused rotation/translation precedes the original two direction
 *queries. Body-relative sign, deadzone and rebind timing are independent of
 *the bone-relative magnitude. The primary animation continues untouched. */
static inline bool dire_aim_step(DireAimState *s,const DireAimInput *i,DireAimServices *h) {
    float world[3];uint16_t bone_angle,body_angle;
    for(unsigned axis=0;axis<3;axis++)
        world[axis]=fmaf(i->bone[8+axis],i->local[2],
            fmaf(i->bone[axis],i->local[0],i->bone[4+axis]*i->local[1]))+i->bone[12+axis];
    if(!h->direction(h->context,world,i->target,&bone_angle) ||
       !h->direction(h->context,i->position,i->target,&body_angle))return dmcap_false(__FILE__,__func__,__LINE__);
    float degrees=((float)(int16_t)(bone_angle-i->offset)*360.0f)*0.0000152587890625f;
    degrees=(uint16_t)(body_angle-i->offset)>=0x8000?-fabsf(degrees):fabsf(degrees);
    if(fabsf(-fmaf(s->weight,i->range,-degrees))<=i->deadzone)return true;
    s->weight=dire_paired_approach(s->weight,degrees==0?0:degrees/i->range,i->speed,i->dt);
    DirePairedMotion pair=dire_paired_select(i->positive,i->negative,s->weight,i->cursor);
    if(!h->apply(h->context,&pair))return dmcap_false(__FILE__,__func__,__LINE__);
    s->flags|=1;return true;
}
#endif
