/* JP v96 em075 virtual1A4/1AC:2592A78,2592D04 and2592C3C.
 * These are action admission callbacks, not dispatch handlers. The generic
 * owner calls pre until IDs stop changing, and post ONLY after acceptance.
 * Source bone IDs in sound requests retain their original meaning. */
#ifndef DIRE_ACTION_CHANGE_H
#define DIRE_ACTION_CHANGE_H
#include "dire_battle_flow.h"

typedef struct {
    DireBattleFlow *flow;
    uint32_t reaction_count; /* self215C; source uint32 wrap before clamp */
    float movement_multiplier; /* record8E0, consumed by25A0DB0 */
} DireActionChange;

static inline bool dire_action_change_pre(DireActionChange *s,uint8_t *category,
        uint8_t *action,DireBattleHost *h) {
    DireBattleState *b=&s->flow->battle;unsigned r=0;float f=0;
    if(*category==7) {
        if(*action==0 || *action==1) {
            unsigned part=*action==0?3:2;
            if(!dire_battle_call(h,0x25c7874,part,0,0,0,0,0,&r,&f))return dmcap_false(__FILE__,__func__,__LINE__);
            if(r>=2)*action=*action==0?26:27;
        } else if(*action==4 && (b->paired_flags&1))*action=5;
    } else if(*category==10 && s->flow->category==7 &&
              s->flow->action>=16 && s->flow->action<=22) {
        b->phase_meter-=50.0f;b->charge_state=0;
        if(!dire_battle_sound(h,98,198,72) ||
           !dire_battle_sound(h,97,197,62) ||
           !dire_battle_sound(h,100,200,141))return dmcap_false(__FILE__,__func__,__LINE__);
    }
    return true;
}

static inline bool dire_action_change_speed(DireActionChange *s,DireBattleHost *h) {
    DireBattleFlow *flow=s->flow;DireBattleState *b=&flow->battle;
    unsigned quest=0;float f=0;
    if(!dire_battle_call(h,0x21119b8,0,0,0,0,0,0,&quest,&f))return dmcap_false(__FILE__,__func__,__LINE__);
    if(quest==692)s->movement_multiplier=1.0f;
    else {
        s->movement_multiplier=b->phase.mode==2?0.8999999761581421f:1.0f;
        /* Source258A2AC is paired_flags bit0, not rage's recordA14.
         * Source25A08B4 suppresses death11, special14 and12/FF. */
        bool suppressed=flow->category==11 || flow->category==14 ||
                        (flow->category==12 && flow->action==255);
        if((b->paired_flags&1) && !suppressed)
            s->movement_multiplier*=1.0499999523162842f;
    }
    /* Typed owner reads movement_multiplier (source8E0) BEFORE this common
     * rate recomputation.25A0DB0 itself has no float argument. Do not pass
     * this value to GU B0870 or replace the animation playback rate. */
    unsigned r=0;
    return dire_battle_call(h,0x25a0db0,0,0,0,0,0,0,&r,&f);
}

static inline bool dire_action_change_post(DireActionChange *s,unsigned category,
        unsigned action,DireBattleHost *h) {
    DireBattleFlow *flow=s->flow;DireBattleState *b=&flow->battle;
    unsigned r=0;float f=0;
    if(category==5 || category==10) {
        if(category==5) {
            if(action==3)b->phase_meter=0;
            if(action==1 || action==3) {
                b->phase.flag_ee&=(uint8_t)~3u;
                if(!dire_battle_call(h,0x25a7410,0,0,0,0,0,0,&r,&f))return dmcap_false(__FILE__,__func__,__LINE__);
            }
        }
        if(action==249 || action==253) {
            static const int16_t values[]={50,100,150,150};
            s->reaction_count++;
            if(s->reaction_count>=4)s->reaction_count=3;
            flow->state_9dc=flow->state_9de=values[s->reaction_count];
        }
    }
    return dire_action_change_speed(s,h);
}
#endif
