/* JP96 287E908/E9A8/EA10; caller supplies original 30Hz source ticks. */
#ifndef WATER_HM_RULES_H
#define WATER_HM_RULES_H
#include <stdint.h>
#include <stdbool.h>
typedef struct {float elapsed,previous;unsigned threshold;uint8_t level;} WaterHmCharge;
static inline uint16_t water_hm_relative_angle(uint16_t stick,bool projected,uint16_t target,uint16_t camera) {
    return (uint16_t)(stick-(projected?(uint16_t)(target-camera):0));
}
static inline int water_hm_spin_direction(uint16_t angle,unsigned magnitude) {
    if(magnitude<50)return 0;
    return (uint16_t)(angle-0x6000)<=0x4000?1:(uint16_t)(angle-0xe000)<=0x4000?-1:0;
}
static inline unsigned water_hm_threshold(bool focus,bool slow) {
    /* Source truncates the selected float to signed short BEFORE division. */
    return focus?24:slow?36:30;
}
static inline void water_hm_charge_advance(WaterHmCharge *s,float dt) {
    if(!(dt>0))return;
    if(s->elapsed>=999)s->previous=s->elapsed=999;
    else {s->previous=s->elapsed;s->elapsed+=dt;}
    s->level=(uint8_t)(unsigned)(s->elapsed/(float)s->threshold);
}
static inline unsigned water_hm_release(uint8_t raw_level,bool moving) {
    static const unsigned requests[6]={48,49,51,52,53,54};
    return requests[(raw_level>=3?2:raw_level)*2+(moving?1:0)];
}
static inline unsigned water_hm_spin_cycles(uint8_t raw_level) {
    unsigned cycles=(uint8_t)(raw_level+2);return cycles<5?cycles:5;
}
static inline uint32_t water_hm_tokens(uint8_t latch,uint16_t held) {
    uint32_t out=held&0x80?0:1u<<5;
    if(latch&11)out|=(1u<<6)|(1u<<5);
    if(latch&9)out|=(1u<<0)|(1u<<2);
    if(latch&2)out|=(1u<<1)|(1u<<3);
    return out;
}
#endif
