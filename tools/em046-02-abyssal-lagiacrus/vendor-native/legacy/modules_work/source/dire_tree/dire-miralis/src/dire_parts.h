/* em0752592DD8/2592EC0 and258B238..258B2F4. Queue timing is independent of
 * animation rate: source elapsed is actor dt*0.5, including across motions.
 * This component produces typed part events; it does not fabricate a GU shell. */
#ifndef DIRE_PARTS_H
#define DIRE_PARTS_H
#include <stdbool.h>
#include <stddef.h>
#include <math.h>
#include "dire_part_data.h"
typedef struct {float remaining;uint32_t entry;uint8_t base,active,fired,pad;} DirePartSlot;
typedef struct {DirePartSlot slots[18];} DireParts;
typedef bool (*DirePartCounter)(void *,unsigned,unsigned *);
typedef bool (*DirePartFlare)(void *,int);
typedef bool (*DirePartFire)(void *,unsigned,int,unsigned);
typedef struct {void *context;DirePartCounter counter;DirePartFlare flare;DirePartFire fire;} DirePartServices;

static inline const DirePartEntry *dire_part_entry(uint32_t identity) {
    for(unsigned i=0;i<sizeof dire_part_entries/sizeof *dire_part_entries;i++)
        if(dire_part_entries[i].identity==identity)return dire_part_entries+i;
    return NULL;
}
static inline bool dire_part_eligible(const DirePartEntry *e,bool hot,
                                     DirePartServices *h,bool *eligible) {
    unsigned value=0;*eligible=false;
    if(e->condition==3){*eligible=hot;return true;}
    if(e->condition<0 || e->condition>2)return true;
    const DirePartCondition *c=dire_part_conditions+e->part;
    if(!h->counter(h->context,e->condition?c->counter1:c->counter0,&value))return dmcap_false(__FILE__,__func__,__LINE__);
    *eligible=e->condition==0?value<c->limit0:e->condition==1?value<c->limit1:value<=c->limit1;
    return true;
}
static inline bool dire_parts_enqueue(DireParts *s,uint32_t table,int base,bool hot,DirePartServices *h) {
    const DirePartTable *t=NULL;
    for(unsigned i=0;i<sizeof dire_part_tables/sizeof *dire_part_tables;i++)
        if(dire_part_tables[i].identity==table){t=dire_part_tables+i;break;}
    if(!t)return dmcap_false(__FILE__,__func__,__LINE__);
    unsigned slot=0,flared=0;
    for(unsigned i=0;i<t->count;i++) {
        const DirePartEntry *e=dire_part_entries+t->begin+i;bool eligible;
        if(!dire_part_eligible(e,hot,h,&eligible))return dmcap_false(__FILE__,__func__,__LINE__);
        if(!eligible || slot==18)continue;
        while(slot<18 && s->slots[slot].active)slot++;
        if(slot==18)continue;
        DirePartSlot *q=s->slots+slot++;
        q->remaining=(float)(base+e->delay);q->entry=e->identity;
        q->base=(uint8_t)base;q->active=1;q->fired=0;
        if(!e->delay) {
            unsigned bit=1u<<(unsigned)e->part;
            if(!(flared&bit)) {
                flared|=bit;
                if(!h->flare(h->context,e->part))return dmcap_false(__FILE__,__func__,__LINE__);
            }
            q->fired=1;
        }
    }
    return true;
}
static inline bool dire_parts_step(DireParts *s,float dt,bool suppressed,DirePartServices *h) {
    if(suppressed)return true; /* source25A08B4 skips this entire loop */
    for(unsigned i=0;i<18;i++) {
        DirePartSlot *q=s->slots+i;if(!q->active)continue;
        const DirePartEntry *e=dire_part_entry(q->entry);if(!e)return dmcap_false(__FILE__,__func__,__LINE__);
        /* PPC fnmsubs uses a fused single-precision result. */
        q->remaining=-fmaf(dt,0.5f,-q->remaining);
        if(!q->fired && q->remaining<=(float)q->base) {
            if(!h->flare(h->context,e->part))return dmcap_false(__FILE__,__func__,__LINE__);
            q->fired=1;
        }
        if(q->remaining<=0) {
            if(!h->fire(h->context,e->kind,e->part,e->payload))return dmcap_false(__FILE__,__func__,__LINE__);
            q->active=0;
        }
    }
    return true;
}
/* Source258A2B8's clip57 substitutions are source selectors, not EFL indices. */
static inline unsigned dire_part_flare_selector(int part,unsigned clip) {
    unsigned selector=dire_part_fx[part];
    return clip==57 && selector==0x106?0x506:clip==57 && selector==0x206?0x606:selector;
}
#endif
