/* MH3G JP96: 2851224, 2863674 and 28545EC. Source tick is 30 Hz.
 * Source skill codes are kept explicit; GU skill lookup belongs to the adapter.
 */
#ifndef WATER_BOW_RULES_H
#define WATER_BOW_RULES_H
#include <stdint.h>
#include <stdbool.h>
#include <math.h>

typedef struct {float elapsed,previous;uint8_t level,previous_level;} WaterBowCharge;
typedef struct {uint32_t tokens,common,history;} WaterBowInput;
/* GU27D904..27DA30: raw D-pad1/2 feed vertical pair,4/8 horizontal.
 * Keep this separate from water_attack_from_gu, whose contract is attacks. */
static inline uint16_t water_bow_dpad_from_gu(uint16_t raw) {
    return ((raw&1)?0x2000:0)|((raw&2)?0x1000:0)|
           ((raw&4)?0x800:0)|((raw&8)?0x400:0);
}

static inline uint8_t water_bow_level(float elapsed,uint8_t record7,
                                     bool skill_c1,bool skill_c2,bool unlock) {
    /* JP96 truncates a float32 product to signed16 before dividing by30.
     * C1 wins when both skills are present. C1=1.25, C2=0.833333313465.
     */
    if(skill_c1 || skill_c2) {
        float product=elapsed*(skill_c1?1.25f:0.833333313465118408203125f);
        int32_t integer=(int32_t)product;
        int32_t signed16=(int32_t)((uint32_t)integer&65535u);
        if(signed16>=32768)signed16-=65536;
        elapsed=(float)signed16;
    }
    unsigned level=(uint8_t)(int32_t)(elapsed/30.f);
    unsigned cap=record7==4?3:record7==2?(unlock?2:1):(unlock?3:2);
    return (uint8_t)(level>cap?cap:level);
}

static inline void water_bow_charge_advance(WaterBowCharge *c,float tick,
                                           uint8_t record7,bool c1,bool c2,bool unlock) {
    /* 2863674 compares BEFORE adding, then clamps on the following update. */
    if(c->elapsed>=1000.f)c->previous=c->elapsed=1000.f;
    else {c->previous=c->elapsed;c->elapsed+=tick;}
    c->previous_level=c->level;
    c->level=water_bow_level(c->elapsed,record7,c1,c2,unlock);
}

static inline WaterBowInput water_bow_tokens(uint8_t latch,uint16_t held,uint16_t fresh,
        float stamina,unsigned level,uint32_t history,uint32_t existing,
        bool token13,bool token28,bool token29) {
    WaterBowInput out={existing,0,history};
    if(latch&8)out.tokens|=1u<<3;
    if(!(history&0x02000000u)) {
        if(latch&1){out.history|=0x02000000u;out.tokens|=1u;}
    } else if(held&0x100)out.tokens|=1u;
    else out.history&=~0x02000000u;
    if(!(held&0x100) || stamina<=0)out.tokens|=1u<<(level?4:5);
    if((held&0x100) && (latch&2) && level>=2)out.tokens|=1u<<14;
    if(latch&2)out.tokens|=1u<<1;
    if(token13 && (held&0x100))out.tokens|=1u<<12;
    if(!token28)out.tokens|=1u<<6;
    if(fresh&0x80)out.tokens|=1u<<11;
    if(token29) {
        if(held&0x2000)out.tokens|=1u<<7;
        else if(held&0x1000)out.tokens|=1u<<8;
        else if(held&0x800)out.tokens|=1u<<9;
        else if(held&0x400)out.tokens|=1u<<10;
    }
    if((held&0x80) && (latch&8))out.common=(1u<<12)|(1u<<24);
    return out;
}
#endif
