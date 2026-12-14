/* Source25A7410/25A599C/25A58B4 and25A0DB0. Complete the common state
 * changes used by em075's accepted-action callback. Source parameter/area
 * lookups are resolved by the owning actor, not guessed GU offsets. */
#ifndef DIRE_ACTION_COMMON_H
#define DIRE_ACTION_COMMON_H
#include "dire_action_change.h"

typedef struct {float attack,defense,movement;} DireActionModifier;
typedef struct {
    /*259E794(kind1)->+4 and259E794(kind2)->+8 respectively. These may
     * come from DIFFERENT selected32-byte records; do not share an index. */
    float attack,defense;
    const DireActionModifier *rage,*fatigue; /* optional status30/status34 */
} DireActionRateParameters;
typedef struct {
    int16_t first,second,limit; /* actual25A58E4 result+2/+4/+6 */
} DireActionAreaRule;
typedef struct {
    DireActionChange *change;
    const DireActionRateParameters *parameters;
    const DireActionAreaRule *area_rule; /* resolved for CURRENT actor/area */
    uint8_t rage,status; /* sourceA14, A01; rage means EXACTLY1 */
    uint8_t script_area,script_state; /* BAC,108 */
    int16_t qualifier_first,qualifier_second; /*42C/42E */
    uint16_t qualifier_seed; /*FC, separate from actionF6 and burst220C */
    float qualifier_limit,qualifier_elapsed; /*424/428 */
    float script_limit,script_elapsed; /*110/10C */
    float attack_rate,defense_rate,movement_rate; /*8CC/8D0/8D4 */
} DireActionCommon;

static inline bool dire_action_common_rates(DireActionCommon *s) {
    if(!s->parameters)return dmcap_false(__FILE__,__func__,__LINE__); /* no fabricated source parameter row */
    s->attack_rate=s->parameters->attack;
    s->defense_rate=s->parameters->defense;
    s->movement_rate=s->change->movement_multiplier;
    const DireActionModifier *m=NULL;
    if(s->rage==1)m=s->parameters->rage;
    else if(s->status==2 || s->status==3)m=s->parameters->fatigue;
    /* An absent rage table skips all modifiers, including fatigue. */
    if(m) {
        s->attack_rate*=m->attack;s->defense_rate*=m->defense;
        s->movement_rate*=m->movement;
    }
    return true;
}
static inline bool dire_action_common_environment(DireActionCommon *s,DireBattleHost *h) {
    if(s->area_rule) {
        s->qualifier_first=s->area_rule->first;
        s->qualifier_second=s->area_rule->second;
        s->qualifier_limit=(float)s->area_rule->limit;
    } else {
        s->qualifier_first=s->qualifier_second=0;
        s->qualifier_limit=9000.0f; /* actual1004D8AC, not script's900 */
    }
    s->qualifier_elapsed=0;
    unsigned seed=0;float f=0;
    /*211ACF4 is the common action/script RNG service, not burst211AD48.
     * Its owner observes the qualifier reset before the original RNG call. */
    if(!dire_battle_call(h,0x211acf4,1,0,0,0,0,0,&seed,&f))return dmcap_false(__FILE__,__func__,__LINE__);
    s->qualifier_seed=(uint16_t)seed;
    DireBattleFlow *flow=s->change->flow;
    if(s->script_area==255 || s->script_area==flow->battle.area) {
        flow->script_active=0;flow->script_kind=0;flow->script_index=255;
    }
    s->script_limit=900.0f; /* actual1004D86C */
    s->script_elapsed=0;s->script_state=0;
    return true;
}
typedef struct {DireActionCommon *state;DireBattleHost other;} DireActionCommonHost;
static inline bool dire_action_common_call(void *context,DireBattleCommand *q) {
    DireActionCommonHost *h=context;
    if(q->api==0x25a7410) {
        if(!dire_action_common_environment(h->state,&h->other))return dmcap_false(__FILE__,__func__,__LINE__);
        q->result=0;return true;
    }
    if(q->api==0x25a0db0) {
        if(!dire_action_common_rates(h->state))return dmcap_false(__FILE__,__func__,__LINE__);
        q->result=0;return true;
    }
    return h->other.call(h->other.context,q);
}
static inline bool dire_action_common_flags(void *context,unsigned object,unsigned flags) {
    DireActionCommonHost *h=context;
    return h->other.effect_flags(h->other.context,object,flags);
}
static inline bool dire_action_common_post(DireActionCommonHost *h,unsigned category,unsigned action) {
    DireBattleHost host={h,dire_action_common_call,dire_action_common_flags};
    return dire_action_change_post(h->state->change,category,action,&host);
}
#endif
