/* JP96 27F7A30, 27F8F00/14/74 and scalar portion of27F7DC0.
 * Parameters retain the source layout; clocks and speeds use source units.
 * World transforms, GU contacts and network ownership belong to the adapter.
 */
#ifndef WATER_BOW_PROJECTILE_RULES_H
#define WATER_BOW_PROJECTILE_RULES_H
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include "../build/weapon-bow/projectiles/water_bow_projectile_data.h"

static inline uint16_t water_bow_seed(uint16_t serial,uint16_t time,
                                     uint32_t multiplier,unsigned shift) {
    uint32_t value=(uint32_t)serial+(uint32_t)time*multiplier;
    /* PPC sraw: the generated shifts are1/2/4, with signed32 input. */
    return (uint16_t)((int32_t)value>>shift);
}
static inline float water_bow_random_unsigned(uint16_t value,unsigned bits) {
    unsigned shift=16-bits;
    return (float)(((uint32_t)value&((1u<<bits)-1))<<shift)*0.000015625000742147677f;
}
static inline float water_bow_random_signed(uint16_t value,unsigned bits) {
    unsigned shift=16-bits;
    uint16_t raw=(uint16_t)((((uint32_t)value&((1u<<bits)-1))<<shift)-32768u);
    int32_t v=raw<32768?raw:(int32_t)raw-65536;
    return (float)v*0.000015625000742147677f;
}

typedef struct {float speed,acceleration_y;} WaterBowLaunchScalar;
static inline WaterBowLaunchScalar water_bow_launch_scalar(unsigned type,unsigned level,
        uint16_t serial,unsigned slot,bool underwater,uint32_t source_flags) {
    const WaterBowArrowParam *p=&water_bow_arrow_params[type];
    const float *q=water_bow_charge_params[level];
    float variation=p->p8*q[1],gravity_variation=p->p10*q[3];
    if(source_flags&2)gravity_variation+=gravity_variation;
    else if(source_flags&4)gravity_variation*=0.5f;
    float speed;
    if(p->kind==3 || p->kind==4)speed=p->p4;
    else {
        speed=fmaf(variation,water_bow_random_unsigned(serial,16),p->p4+q[0]);
        if(p->kind==0)speed*=fmaf(-(float)slot,0.2f,1.f);
        if(underwater)speed*=0.8f;
    }
    float gravity=(p->kind==3 || p->kind==4)?-p->pc:
        fmaf(gravity_variation,water_bow_random_unsigned(serial>>1,15),-(p->pc+q[2]));
    return (WaterBowLaunchScalar){speed,gravity};
}

/* A source row is an ordered list of strict time thresholds. 27F8F74 may
 * cross several in one update. The signed-1 terminator disables contact.
 */
static inline bool water_bow_distance_step(int source_row,float elapsed,uint8_t *band) {
    static const int8_t times[7][6]={
        {6,11,13,25,30,-1},{5,9,12,20,25,-1},
        {8,16,22,26,28,-1},{8,16,22,26,28,-1},
        {8,16,22,26,28,-1},{8,20,26,30,32,-1},{8,23,29,33,35,-1}};
    if(source_row<0 || source_row>=7 || *band==255)return false;
    bool changed=false;
    while(*band<6 && elapsed>(float)times[source_row][*band]) {
        changed=true;
        if(times[source_row][*band]<0){*band=255;break;}
        ++*band;
    }
    return changed;
}
#endif
