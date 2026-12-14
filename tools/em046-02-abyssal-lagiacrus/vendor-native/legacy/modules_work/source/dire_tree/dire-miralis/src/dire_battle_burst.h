/* Source258F9D0 initialization and258A944 persistent consumer. This state
 * survives action changes; it is NOT the18-slot delayed part queue. */
#ifndef DIRE_BATTLE_BURST_H
#define DIRE_BATTLE_BURST_H
#include "dire_burst_data.h"
/* Source211AD48 is a seeded integer transform, not the host/global RNG. */
static inline uint16_t dire_burst_random(uint16_t seed) {
    return (uint16_t)(((uint32_t)(seed?seed:1)*176u)%65363u);
}
static inline bool dire_burst_clear_effects(DireBattleState *s,DireBattleHost *h) {
    unsigned r=0;float f=0;
    for(unsigned j=0;j<6;j++) {
        unsigned i=j<5?j+1:0;
        if(!dire_battle_call(h,0x20d8a68,s->effects[i],0,0,0,0,0,&r,&f))return dmcap_false(__FILE__,__func__,__LINE__);
        s->effects[i]=UINT32_MAX;
    }
    return true;
}
static inline bool dire_burst_stop(DireBattleState *s,DireBattleHost *h) {
    if(!s->burst.flags)return true;
    s->burst.flags=0;return dire_burst_clear_effects(s,h);
}
static inline bool dire_burst_start(DireBattleState *s,unsigned kind,unsigned variant,DireBattleHost *h) {
    DireBurstState *b=&s->burst;unsigned r=0;float f=0;
    if(b->flags)return true;
    if(kind>=8)return dmcap_false(__FILE__,__func__,__LINE__); /* Only the source's eight real recipe tables. */
    bool hot=!!(s->paired_flags&1);
    b->kind=kind;b->variant=variant;b->flags=1;
    if(!dire_battle_call(h,0x25b5f68,0,0,0,0,0,0,&r,&f))return dmcap_false(__FILE__,__func__,__LINE__);
    s->tracked_clip=r;b->accumulator=b->total=b->cursor=0;b->clock=0;
    if(!dire_battle_call(h,0x20d8a68,s->effects[0],0,0,0,0,0,&r,&f))return dmcap_false(__FILE__,__func__,__LINE__);
    s->effects[0]=UINT32_MAX;b->seed=s->action_seed;
    for(unsigned i=0;i<5;i++) {
        if(!dire_battle_call(h,0x20d8a68,s->effects[i+1],0,0,0,0,0,&r,&f))return dmcap_false(__FILE__,__func__,__LINE__);
        s->effects[i+1]=UINT32_MAX;b->counts[i]=b->fired[i]=0;
    }
    if(variant!=1) {
        for(unsigned i=2;i<4;i++) {
            unsigned part=i==2?3:2;
            if(!dire_battle_call(h,0x25c7874,part,0,0,0,0,0,&r,&f))return dmcap_false(__FILE__,__func__,__LINE__);
            unsigned count=2;
            if((int32_t)r<2) {
                if(!dire_battle_call(h,0x25c7874,part,0,0,0,0,0,&r,&f))return dmcap_false(__FILE__,__func__,__LINE__);
                count=(int32_t)r>0?5:10;
            }
            b->counts[i]=count+(hot?3:0);b->total+=b->counts[i];
        }
        s->force=120;
    } else {
        for(unsigned i=0;i<5;i++) {
            const unsigned *c=dire_burst_conditions[i],*n=dire_burst_counts[i];unsigned index=0;
            if(!dire_battle_call(h,0x25c7874,c[0],0,0,0,0,0,&r,&f))return dmcap_false(__FILE__,__func__,__LINE__);
            if((int32_t)r<(int32_t)c[1]) {
                if(!dire_battle_call(h,0x25c7874,c[2],0,0,0,0,0,&r,&f))return dmcap_false(__FILE__,__func__,__LINE__);
                index=(int32_t)r>=(int32_t)c[3]?1:2;
            }
            b->counts[i]=n[index]+(hot?n[3]:0);b->total+=b->counts[i];
        }
        s->force=330;
    }
    for(unsigned i=0;i<50;i++)b->order[i]=(uint8_t)(kind<3?i%17:(kind==3 || kind==5)?i%23:kind==7?i%13:i);
    if(kind==3 || kind==5) {
        uint16_t seed=s->action_seed;
        for(unsigned i=0;i<50;i++) {
            seed=dire_burst_random(seed);unsigned base=(i/23)*23,index=seed%23+(i?base:0);
            if(index>=50)index=base+index%(50-base);
            uint8_t value=b->order[i];b->order[i]=b->order[index];b->order[index]=value;
        }
    } else if(kind==4 || kind==6) {
        uint16_t seed=s->action_seed;
        for(unsigned i=0;i<50;i++) {
            seed=dire_burst_random(seed);unsigned index=seed%50;
            uint8_t value=b->order[i];b->order[i]=b->order[index];b->order[index]=value;
        }
    } else if(kind==7){s->force=0;b->total=13;}
    return true;
}
/* Target services return presence in result, record-active in a[1], target
 * area in a[2], CURRENT SCENE area in a[3], and position in local. They must
 * read the real player/buddy records, not equate monster area with scene. */
static inline bool dire_burst_step(DireBattleState *s,float dt,DireBattleHost *h) {
    DireBurstState *b=&s->burst;unsigned r=0;float f=0;
    if(!b->flags)return true;
    if(!dire_battle_call(h,0x25b5f68,0,0,0,0,0,0,&r,&f))return dmcap_false(__FILE__,__func__,__LINE__);
    if(r!=s->tracked_clip && !dire_burst_clear_effects(s,h))return dmcap_false(__FILE__,__func__,__LINE__);
    if(!(b->flags&2)) {
        if(!dire_battle_call(h,0x25b5f68,0,0,0,0,0,0,&r,&f))return dmcap_false(__FILE__,__func__,__LINE__);
        if(r!=s->tracked_clip && b->kind!=7)return dire_burst_stop(s,h);
        s->force=fmaf(-dt,0.5f,s->force);if(!(s->force>0))b->flags|=2;
    }
    if(!(b->flags&2))return true;
    float interval=b->variant==1?15.0f:20.0f;
    b->clock=fmaf(dt,0.5f,b->clock);
    if(b->clock<=interval)return true;
    b->clock-=interval; /* At most ONE shot per source update, even for large dt. */
    const DireBurstRecipe *row=dire_burst_tables[b->kind]+b->order[b->cursor];
    b->seed=dire_burst_random(b->seed);unsigned xseed=b->seed;
    b->seed=dire_burst_random(b->seed);unsigned zseed=b->seed;
    float point[3]={(float)(row->x+(int)(xseed%300)*(xseed&1?1:-1)),4500,
        (float)(row->z+(int)(zseed%300)*(zseed&1?1:-1))};
    bool submit=true;
    if(row->target==0) {
        DireBattleCommand q={.api=0x205d76c,.a={s->direction},.local={point[0],point[1],point[2],0}};
        if(!h->call(h->context,&q))return dmcap_false(__FILE__,__func__,__LINE__);
        point[0]=q.local[0]+s->position[0];point[1]=q.local[1]+q.local[1];point[2]=q.local[2]+s->position[2];
    } else if(row->target<=6) {
        bool buddy=row->target>=5;
        DireBattleCommand q={.api=buddy?0x20cd48c:0x215b5c8,.a={row->target-(buddy?5:1)}};
        if(!h->call(h->context,&q))return dmcap_false(__FILE__,__func__,__LINE__);
        submit=q.result && q.a[1] && q.a[2]==q.a[3];
        if(submit){point[0]=q.local[0];point[2]=q.local[2];}
    }
    if(submit) {
        DireBattleCommand q={.api=0x2189bf4,.a={2,0,255,0,0,0,65535},.local={point[0],point[1],point[2],0}};
        if(!h->call(h->context,&q))return dmcap_false(__FILE__,__func__,__LINE__);
    }
    b->cursor++;
    return (int32_t)b->cursor<(int32_t)b->total || dire_burst_stop(s,h);
}
#endif
