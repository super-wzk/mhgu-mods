/* JP96 27F7278 effective contact calculation. Equipment, food,
 * affinity and random-state producers are explicit inputs, not guessed GU
 * fields. This precedes the independent 27F7AE0 distance update. */
#ifndef WATER_BOW_DAMAGE_H
#define WATER_BOW_DAMAGE_H
#include <stdbool.h>
#include <stdint.h>
#include <math.h>
typedef struct {
    float power,element;
    uint32_t element_flags;
    uint16_t kind;
    uint8_t status;
    uint16_t attack_flags;
    uint8_t exhaust;
} WaterBowDamageContact;
typedef struct {
    float arrow_power;
    uint32_t flags,equipment_flags,produced_element_flags;
    float produced_element;
    unsigned charge,coating,shot_index;
    int affinity;
    uint16_t random;
    bool special_mode,food30,excluded,equipment_present;
} WaterBowDamageInput;
static inline float water_bow_damage_clamp(float x) {
    return x<1?1:x>255?255:x;
}
static inline int16_t water_bow_damage_s16(float x) {
    uint16_t v=(uint16_t)(int32_t)x;
    return v<32768?(int16_t)v:(int16_t)((int32_t)v-65536);
}
/* 215B8C8 with r7=0, exactly as called by 27F7278. The r7=1 melee
 * conversion is a different consumer and must not be applied to arrows.
 * Source flags at contact+4E are distinct from the hit-kind at +5A. */
static inline void water_bow_damage_coating(WaterBowDamageContact *c,unsigned coating) {
    c->element_flags=0;c->element=0;
    switch(coating) {
        case 2:c->element_flags=2;break;
        case 3:c->element_flags=4;break;
        case 4:c->element_flags=1;break;
        case 6:c->element_flags=0x2000;c->attack_flags|=0x100;break;
        case 7:
            c->status=(uint8_t)(c->status+4);c->exhaust=(uint8_t)(c->exhaust+8);
            c->element_flags=0x1000000;break;
        case 8:c->element_flags=0x20000;break;
        default:return;
    }
    c->kind=40;
}
static inline void water_bow_damage_effective(WaterBowDamageContact *c,const WaterBowDamageInput *in) {
    static const float charge_element[4]={.7f,.85f,1.f,1.125f};
    static const float charge_raw[5]={.4f,1.f,1.5f,1.7f,.5f};
    static const float status_charge[5][4]={
        {.5f,1.f,1.3f,1.3f},{.5f,1.f,1.3f,1.3f},
        {.5f,1.f,1.5f,1.5f},{.5f,1.f,1.3f,1.3f},
        {.5f,1.f,1.3f,1.3f}};
    static const uint8_t natural[15]={13,7,5,4,4,5,6,4,4,4,5,4,4,4,4};
    static const uint8_t coated[3]={13,4,4};
    if(in->excluded)return;
    uint32_t f=in->flags,e=c->element_flags;
    if(!e) {
        c->element_flags=in->produced_element_flags;c->element=in->produced_element;
        if(c->power>0) {
            float value=water_bow_damage_clamp(c->element*charge_element[in->charge]);
            c->kind=40;
            if(f&0x4000)value*=1.15f;
            else if(f&0x8000)value*=1.2f;
            c->element=value;
        }
    } else {
        if(!in->equipment_present)return;
        bool blast=(e&0x20000)!=0;
        unsigned table;uint32_t boost;
        if(e&4){table=0;boost=0x400;}
        else if(e&1){table=1;boost=0x800;}
        else if(e&2){table=2;boost=0x200;}
        else if(blast){table=4;boost=0x4000;}
        else {table=3;boost=0x1000;}
        float factor=status_charge[table][in->charge];
        if(in->equipment_flags&boost)factor*=1.5f;
        float multiplier=1,add=0;
        if(!blast) {
            if(f&1){multiplier=1.1f;add=1;}
            else if(f&0x100){multiplier=1.2f;add=1;}
            else if(f&0x200)multiplier=.9f;
        }
        if(blast) {
            if(f&0x800)multiplier*=1.2f;
            if(f&0x2000)multiplier*=1.1f;
        } else {
            if(f&0x10000)multiplier*=1.1f;
            if(f&0x20000)multiplier*=1.15f;
            if(f&0x40)multiplier*=1.125f;
        }
        float base=in->special_mode?coated[in->shot_index]:natural[in->shot_index];
        c->element=fminf(fmaf(base*factor,multiplier,add),255.f);
    }
    if(f&0x1000) {
        int signed_status=c->status<128?c->status:(int)c->status-256;
        unsigned value=(uint16_t)(int32_t)((float)signed_status*1.1f);
        c->status=(uint8_t)(value>255?255:value);
    }
    float power=in->arrow_power;
    if(in->food30)power*=1.05f;
    if(in->coating==1)power*=1.5f;
    if(c->power<=0)return;
    power*=charge_raw[in->charge];
    if(f&8)power*=1.1f;
    if(f&16)power*=1.1f;
    if(f&32)power*=1.3f;
    c->power=water_bow_damage_clamp(c->power*power);
    unsigned roll=in->random%100;
    if(in->affinity>0 && roll<(unsigned)in->affinity) {
        c->power=water_bow_damage_s16(c->power*1.25f);c->kind|=0x200;
    } else if(in->affinity<0 && roll<(unsigned)-in->affinity) {
        c->power=water_bow_damage_s16(c->power*.75f);
        if(!c->power)c->power=1;
        c->kind|=0x100;
    }
}
static inline void water_bow_damage(WaterBowDamageContact *c,const WaterBowDamageInput *in) {
    /* 27F7448 excludes type31 before either conversion. */
    if(in->excluded)return;
    water_bow_damage_coating(c,in->coating);
    water_bow_damage_effective(c,in);
}
#endif
