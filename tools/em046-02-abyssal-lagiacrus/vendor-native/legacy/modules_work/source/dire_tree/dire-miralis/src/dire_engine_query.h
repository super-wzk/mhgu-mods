/* Source25A6178 -> 2135C44 -> 2135330. The scene traversal supplies RAW
 * attributes, before GU1815A4 packs/reinterprets them. GU secondary ground
 * is not source170: that value comes from its own upward segment. */
#ifndef DIRE_ENGINE_QUERY_H
#define DIRE_ENGINE_QUERY_H
#include <string.h>
#include "dire_engine_height.h"
#include "dire_engine_inputs.h"

enum { DIRE_QUERY_HITS=16 };
typedef struct {
    uint32_t attribute[4],resource;
    float y,normal[3];
    bool valid;
} DireQueryHit;
typedef bool (*DireQueryCollect)(void *,const float *,uint8_t,unsigned,unsigned,DireQueryHit *);
typedef bool (*DireQueryUpper)(void *,const float *,const float *,uint8_t,unsigned,DireQueryHit *);
typedef struct {
    void *context;
    DireQueryCollect collect;
    DireQueryUpper upper;
} DireQueryScene;
typedef struct {
    uint8_t primary[32]; /* Source150, padding is preserved. */
    float other;        /* Source138, class2000; not water or ceiling. */
    uint8_t upper_kind; /* Source171, byte2 of raw attribute1. */
    bool ready;
} DireQueryState;

static inline void dire_query_primary_reset(uint8_t *p) {
    const uint16_t zero=0;
    const float normal[3]={0,1,0};
    memcpy(p,&zero,2);memcpy(p+4,&zero,2);
    p[2]=p[3]=p[6]=p[7]=p[8]=0;
    memcpy(p+16,normal,12);
}
static inline void dire_query_primary_set(uint8_t *p,const DireQueryHit *h) {
    uint16_t category=(uint16_t)h->attribute[0],resource=(uint16_t)h->resource;
    const float zero=0;
    memcpy(p,&category,2);memcpy(p+4,&resource,2);
    p[2]=(uint8_t)(h->attribute[1]>>8);p[3]=(uint8_t)h->attribute[1];
    p[6]=(uint8_t)(h->attribute[2]>>16);
    p[7]=(uint8_t)h->attribute[2];p[8]=(uint8_t)(h->attribute[2]>>8);
    memcpy(p+16,h->normal,12);memcpy(p+28,&zero,4);
}
/* Both scene calls must supply raw hits, including water/2000/10. Filtering
 * them through the preview floor-only collector would lose source outputs.
 * The callback distinguishes transport failure from a successful empty ray. */
static inline bool dire_engine_query_step(DireQueryState *q,DireHeightSource *height,
        const DireQueryScene *scene,const float position[3],uint8_t mode,uint8_t area) {
    if(!q->ready || !scene->collect || !scene->upper)return dmcap_false(__FILE__,__func__,__LINE__);
    DireQueryHit hits[DIRE_QUERY_HITS]={0},upper={0};
    /* Source first ray uses maskFFFF|2014 and exclude4. The scene manager
     * owns its vertical extent, not a guessed actor-relative search range. */
    if(!scene->collect(scene->context,position,area,0xffff,4,hits))return dmcap_false(__FILE__,__func__,__LINE__);
    const float start[3]={position[0],position[1]-50.f,position[2]};
    const float end[3]={position[0],position[1]-(-5000.f),position[2]};
    if(!scene->upper(scene->context,start,end,area,0x10,&upper))return dmcap_false(__FILE__,__func__,__LINE__);
    dire_query_primary_reset(q->primary);
    if(mode==0)height->water=position[1];
    height->ceiling_hit=0;height->ceiling=0;q->upper_kind=0;
    for(unsigned i=0;i<DIRE_QUERY_HITS;i++) {
        if(!hits[i].valid)continue;
        /* Source attributes category0 is replaced with20 before selection. */
        if(!hits[i].attribute[0])hits[i].attribute[0]=0x20;
    }
    for(unsigned i=0;i<DIRE_QUERY_HITS;i++)if(hits[i].valid && (hits[i].attribute[0]&4)) {
        height->water=hits[i].y;break;
    }
    for(unsigned i=0;i<DIRE_QUERY_HITS;i++)if(hits[i].valid && (hits[i].attribute[0]&0x2000)) {
        q->other=hits[i].y;break;
    }
    if(upper.valid) {
        height->ceiling_hit=1;height->ceiling=upper.y;
        q->upper_kind=(uint8_t)(upper.attribute[1]>>8);
    }
    const float threshold=position[1]+50.f;
    float floor=0;unsigned accepted=0;
    /* Exclude4/2000/10 only after their independent outputs are consumed. */
    for(unsigned i=0;i<DIRE_QUERY_HITS;i++) {
        const DireQueryHit *h=hits+i;
        if(!h->valid || !(h->attribute[0]&0xdfeb))continue;
        if(accepted) {
            /* PPC bge/ble are !LT/!GT, including unordered comparisons. */
            if(!(!(h->y>threshold) && (threshold<floor || floor<h->y))) {
                accepted++;continue;
            }
        }
        floor=h->y;dire_query_primary_set(q->primary,h);accepted++;
    }
    height->floor_hit=accepted?1:0;
    if(accepted) {
        /* Source normalizes negative zero only in the selected floor output. */
        height->floor=floor==0.f?0.f:floor;
    } else {
        const float zero=0;
        memcpy(q->primary+28,&zero,4);
        /*25A6178 never copies the query's temporary currentY on a miss. */
    }
    height->ready=true;return true;
}

/* D005-r2 verified actual static SBC getters, reused BEFORE GU category
 * packing and material filtering. The caller supplies the geometric Y and
 * normal from its scene intersection. No native field is guessed for them.
 * Dynamic hits need their own verified decoder, never static reinterpretation. */
static inline bool dire_engine_query_static_hit(const DireCombatNative *native,
        DireEngineRead read,void *context,unsigned hit,
        float y,const float normal[3],DireQueryHit *out) {
    unsigned args[2]={hit,0},result,kind,dynamic,custom;
    /* Same type-dispatch precedence as21304B8/21305FC and GU1815A4.
     * C1BF24 alone only checks the SBC resource, not these other hit kinds. */
    if(!read(context,hit+0x1c,&kind,4) || !read(context,hit+0x34,&custom,4) ||
       !read(context,hit+0x18,&dynamic,4) || kind!=~0u || custom || dynamic)return dmcap_false(__FILE__,__func__,__LINE__);
    if(!native->call(native->context,0xc1bf24,args,1,NULL,0,&result) || result!=1)return dmcap_false(__FILE__,__func__,__LINE__);
    DireQueryHit h={.valid=true,.y=y};memcpy(h.normal,normal,12);
    for(unsigned i=0;i<4;i++) {
        args[1]=i;
        if(!native->call(native->context,0xc1c26c,args,2,NULL,0,h.attribute+i))return dmcap_false(__FILE__,__func__,__LINE__);
    }
    if(!native->call(native->context,0xc1c214,args,1,NULL,0,&h.resource))return dmcap_false(__FILE__,__func__,__LINE__);
    *out=h;return true;
}
#endif
