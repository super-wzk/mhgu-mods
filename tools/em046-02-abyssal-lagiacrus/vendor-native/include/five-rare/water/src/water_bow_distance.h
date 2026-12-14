/* JP96 27F7A8C/27F7AE0. These are SOURCE contact codes; the native adapter
 * must translate them before handing them to GU. Never copy numeric IDs. */
#ifndef WATER_BOW_DISTANCE_H
#define WATER_BOW_DISTANCE_H
#include <stdbool.h>
#include <stdint.h>
typedef struct {
    float power;
    uint16_t kind;
    uint8_t sound;
    uint32_t collision_mask;
} WaterBowDistanceContact;
static inline bool water_bow_distance_audible(int coating,unsigned slot) {
    if(coating>=7 && coating<=9)return slot!=1 && slot!=3;
    if(coating>=2 && coating<=4)return slot!=1;
    return true;
}
static inline float water_bow_distance_power(float base_power,unsigned band,uint32_t source_flags) {
    static const float multipliers[]={1.f,1.5f,1.f,.8f,.5f};
    float factor=band==1 && (source_flags&0x400)?1.7000000476837158f:multipliers[band];
    float power=base_power*factor;
    return power>255.f?255.f:(power<1.f?1.f:power);
}
static inline void water_bow_distance_contact(WaterBowDistanceContact *c,
        float base_power,unsigned band,int coating,unsigned slot,unsigned hits,
        uint32_t source_flags,uint32_t contact_flags) {
    static const uint8_t kinds[4][5]={
        {44,45,44,46,43},{48,49,48,50,47},
        {40,41,40,42,39},{52,53,52,54,51}};
    static const uint8_t sounds[]={2,3,2,4,5};
    unsigned old_kind=c->kind,kind=old_kind&255;
    if(c->power<=0 || band>=5 || kind<39 || kind>54)return;
    unsigned family=(kind<=42 || kind>=51)?2:0;
    c->kind=kinds[family+(coating!=0)][band];
    c->kind|=old_kind&0x200?0x200:(old_kind&0x100);
    c->sound=water_bow_distance_audible(coating,slot)?
        (hits?(hits&1?18:255):sounds[band]):255;
    if(!base_power)return;
    c->power=water_bow_distance_power(base_power,band,source_flags);
    c->collision_mask=(contact_flags&7)?0x1009:0x1019;
}
#endif
