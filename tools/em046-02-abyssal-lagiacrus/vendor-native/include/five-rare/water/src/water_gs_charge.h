/* JP v96 288DAE0 scalar charge branch. Development, not installed.
 * The existing water adapter supplies source ticks and the original >=48
 * motion gate. No independent clock, input polling, playback or hit engine.
 * Caller supplies skill-adjusted source thresholds from 288B160 and retains
 * forced-state/animation ownership. Other GS charge variants are not covered.
 */
#ifndef WATER_GS_CHARGE_H
#define WATER_GS_CHARGE_H
#include <stdbool.h>
#include <stdint.h>

typedef struct {
    float threshold[5];
    uint8_t level[5];
} WaterGsChargeLevels;

typedef struct {
    float elapsed,previous,remaining;
    uint8_t level;
    bool released,level3_reached;
} WaterGsCharge;

typedef struct {
    bool hold_animation,request_release;
    uint8_t level;
} WaterGsChargeStep;

/* JP96 288B160: float32 multiply, then fctiwz; 9999 is a sentinel.
 * GU skill IDs differ (Focus98, SlowCharge99, composite Focus skills).
 * Resolve equipment once on charge entry, never in the five-row lookup. */
static inline unsigned water_gs_charge_time(unsigned value,bool focus,bool slow) {
    if(value>=9999)return 9999;
    return (unsigned)((float)value*(focus?.8f:slow?1.2f:1.f));
}
static inline WaterGsChargeLevels water_gs_charge_levels(bool strong,bool focus,bool slow) {
    WaterGsChargeLevels out={{25,50,70,85,9999},{0,1,2,3,strong?3:2}};
    for(unsigned i=0;i<5;i++)
        out.threshold[i]=(float)water_gs_charge_time((unsigned)out.threshold[i],focus,slow);
    return out;
}

static inline uint8_t water_gs_charge_level(float elapsed,const WaterGsChargeLevels *levels) {
    unsigned selected=0;
    for(int i=4;i>=0;i--)if(elapsed<levels->threshold[i])selected=(unsigned)i;
    return levels->level[selected];
}

static inline WaterGsChargeStep water_gs_charge_step(WaterGsCharge *s,
    const WaterGsChargeLevels *levels,bool past_motion_gate,bool held,bool token13,
    float source_tick) {
    WaterGsChargeStep out={0};
    if(!past_motion_gate || !(source_tick>0))return out;
    if(held && !token13 && !s->released) {
        out.hold_animation=true;s->previous=s->elapsed;s->elapsed+=source_tick;
        s->level=water_gs_charge_level(s->elapsed,levels);
        if(s->level==3)s->level3_reached=true;
        s->remaining-=source_tick;
        if(s->remaining>=1)return out; /* original fctiwz > 0 */
    }
    s->released=true;s->level=water_gs_charge_level(s->elapsed,levels);
    out.request_release=true;out.level=s->level;out.hold_animation=false;
    return out; /* caller queues group4/60 with flags0x184 exactly once */
}
#endif
