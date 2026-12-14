/* JPv96 common target32C..334. Keep the selector separate from target XYZ:
 * 6 freezes the last point, FF recomputes forward1000, and5/8 reads the
 * current area's original map point. Unbound actor/route selectors fail;
 * they must never silently take the reset FF branch. */
#ifndef DIRE_ENGINE_TARGET_H
#define DIRE_ENGINE_TARGET_H
#include "dire_engine_wall.h"
#include "dire_points.h"

typedef struct {
    uint8_t selector,group,offset_flags;
    uint16_t seed;
    float radius;
    uint32_t field_3d8;
} DireEngineTarget;

static inline bool dire_engine_target_point(unsigned stage,unsigned id,float out[4]) {
    unsigned area=(id>>8)&255,index=id&255;
    if(stage!=14 || area!=1) {memset(out,0,16);return true;}
    /* The original trusts its resource indices. All shipped em075 point
     * consumers are in0..12; don't turn a missing adapter into an OOB read. */
    if(index>=13)return dmcap_false(__FILE__,__func__,__LINE__);
    memcpy(out,dire_points[index],16);out[3]=0;return true;
}
static inline void dire_engine_target_construct(DireEngineTarget *s) {
    *s=(DireEngineTarget){0}; /* source259E370 record clear, not reset */
}
static inline void dire_engine_target_reset(DireEngineTarget *s,DireBattleState *b) {
    s->selector=255;s->group=0;b->target_kind=0;s->field_3d8=0;
    s->offset_flags=0; /*25A663C, after25A3B14(FF,0,0) */
}
/*205E58C/62C, reached through25A2B24. Random state is produced once by
 *211ACF4(1) when32F is1, then retained until a new target selection. */
static inline bool dire_engine_target_offset(DireEngineTarget *s,float target[3],
        DireBattleHost *services,bool fixed_radius) {
    unsigned kind=s->offset_flags&127;
    if(kind==1) {
        unsigned r=0;float fp=0;
        s->offset_flags=(s->offset_flags&128)|2;
        if(!dire_battle_call(services,0x211acf4,1,0,0,0,0,0,&r,&fp))return dmcap_false(__FILE__,__func__,__LINE__);
        s->seed=(uint16_t)r;kind=2;
    }
    if(kind!=2)return true;
    float fraction=fixed_radius?1.f:(float)(s->seed&255)/255.0f;
    float v[3]={0,0,s->radius*fraction};
    unsigned angle=fixed_radius?s->seed:s->seed&0xff00;
    if(s->offset_flags&128) {
        /*25A2BA4 passes the SAME high nibble as pitch and yaw. */
        angle=fixed_radius?(s->seed<<8)&0xff00:s->seed&0xf000;
        unsigned pitch=fixed_radius?s->seed&0xff00:angle;
        float radians=((float)pitch*6.2831854820251465f)*0.0000152587890625f;
        float sn=sinf(radians),cs=cosf(radians),z=v[2];
        v[1]=fmaf(cs,0,-sn*z);v[2]=fmaf(sn,0,cs*z);
    }
    dire_engine_wall_rotate(v,angle);
    for(unsigned i=0;i<3;i++)target[i]=target[i]+v[i];
    return true;
}
static inline bool dire_engine_target_step(DireEngineTarget *s,DireBattleState *b,
        DireBattleHost *services,const float *explicit_point) {
    float v[4]={0};bool fixed_radius=false;
    if(explicit_point)memcpy(b->target,explicit_point,12);
    else if(s->selector==6)return true; /* no offset processing at25A39FC */
    else if(s->selector==255) {
        v[2]=1000;dire_engine_wall_rotate(v,b->direction);
        for(unsigned i=0;i<3;i++)b->target[i]=b->position[i]+v[i];
    } else if(s->selector==5) {
        unsigned group=s->group,index=b->target_kind;
        if(group<=3) {
            static const unsigned angles[4]={0x4000,0xffffc000u,0,0x8000};
            v[2]=(float)index*100.f;dire_engine_wall_rotate(v,b->direction+angles[group]);
            for(unsigned i=0;i<3;i++)b->target[i]=b->position[i]+v[i];
        } else if(group==8) {
            /*25A24A8 uses the CURRENT stage manager115, not recordEA.
             * The point service owns that lookup, independently of slot. */
            DireBattleCommand q={.api=0x25a25dc,.a={(b->area<<8)|index}};
            if(!services->call(services->context,&q))return dmcap_false(__FILE__,__func__,__LINE__);
            memcpy(b->target,q.local,12);
        } else if(group==10 || group==11) {
            v[2]=500;dire_engine_wall_rotate(v,(index<<8)+(group==10?b->direction:0));
            for(unsigned i=0;i<3;i++)b->target[i]=b->position[i]+v[i];
        } else if(group==12 || group==13) {
            s->offset_flags=group==12?1:129;s->radius=(float)index*100.f;
            memcpy(b->target,b->position,12);fixed_radius=true;
        } else return dmcap_false(__FILE__,__func__,__LINE__); /* source80/route/landing owners not bound */
    } else return dmcap_false(__FILE__,__func__,__LINE__); /* actor/behavior/area-route owners not bound */
    return dire_engine_target_offset(s,b->target,services,fixed_radius);
}
/*25A3B14. In particular5/0..3 resolves ONCE then recursively selects6;
 * merely storing5 would make the point move with the turning actor. */
static inline bool dire_engine_target_select(DireEngineTarget *s,DireBattleState *b,
        unsigned selector,unsigned group,unsigned index,DireBattleHost *services) {
    s->selector=(uint8_t)selector;s->group=(uint8_t)group;b->target_kind=(uint8_t)index;
    if((s->offset_flags&127)==2)s->offset_flags=0;
    if(selector==5 && (group<=3 || (group>=10 && group<=13))) {
        if(!dire_engine_target_step(s,b,services,NULL))return dmcap_false(__FILE__,__func__,__LINE__);
        return dire_engine_target_select(s,b,6,255,0,services);
    }
    s->field_3d8=0;
    /* Other selector owners are explicit gaps, not an FF approximation. */
    return selector==6 || selector==255 ||
        (selector==5 && group==8);
}
#endif
