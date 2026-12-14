/* JP v96 2869E10 attack-chord core and 286A714 GS token projection.
 * Reads normalized game input supplied by the existing GU producer. No OS
 * polling, native input writes, animation clock, or land-action ownership.
 * Source ticks must be supplied by the existing water time adapter.
 */
#ifndef WATER_WEAPON_INPUT_H
#define WATER_WEAPON_INPUT_H
#include <stdint.h>
#include <stdbool.h>

typedef struct {
    uint8_t pending,latch;
    uint16_t remembered;
    float remaining,previous;
} WaterAttackChord;

static inline uint8_t water_attack_chord(WaterAttackChord *s,
    uint16_t fresh,uint16_t held,float source_tick) {
    if(!(source_tick>0))return 0;
    if(s->pending!=1) {
        if((fresh&0x120)==0x120) {s->latch|=8;return s->latch;}
        s->latch=0;
        if(fresh&0x320) {
            s->pending++;
            s->remaining=s->previous=2;
            s->remembered=fresh&0x320;
        } else s->remembered=0;
        return s->latch;
    }
    s->previous=s->remaining;s->remaining-=source_tick;
    if(s->remaining>0 && !(fresh&0x320) && (held&0x320))return s->latch;
    uint16_t resolved=(fresh&0x320)?fresh:s->remembered;
    if(resolved&0x200)s->latch|=4;
    if(resolved&0x100)s->latch|=1;
    if(resolved&0x20)s->latch|=2;
    if((fresh&0x320) && ((fresh|s->remembered)&0x120)==0x120)s->latch|=8;
    s->pending=0;return s->latch;
}

static inline uint32_t water_gs_tokens(uint8_t latch,uint16_t fresh,
    uint16_t held,bool moving,bool common8) {
    uint32_t out=0;
    if(latch&0xb)out|=1u<<4;
    if(latch&8)out|=(1u<<1)|(1u<<8);
    if(latch&1) {
        out|=(1u<<3)|(1u<<6)|(1u<<12);
        out|=moving?1u<<16:(1u<<18)|(1u<<19);
    }
    if(latch&2)out|=(1u<<2)|(1u<<9);
    if(held&0x100)out|=(1u<<5)|(1u<<17);
    if(common8 || ((held&0x80) && (latch&1)))out|=1u<<20;
    (void)fresh;return out;
}

/* GU +13F8 fresh / +13F4 held. Shoulder mask comes from GU 65F93C,
 * respecting its option. This projection supplies only the source attack
 * resolver's X/A/Y/shoulder fields; common actions stay GU-owned.
 */
static inline uint16_t water_attack_from_gu(uint16_t raw,uint16_t shoulder_mask) {
    return ((raw&0x20)?0x100:0) | ((raw&0x100)?0x20:0) |
           ((raw&0x10)?0x200:0) | ((raw&shoulder_mask)?0x80:0);
}
#endif
