/* Source request wrappers and outer dispatch for repeated water/land combat.
 * Native acceptance, pre-request action-table adjustment, target selection and actor physics stay
 * owner services. No teleport, synthetic phase delay or fixed attack rotation.
 */
#ifndef DIRE_BATTLE_FLOW_H
#define DIRE_BATTLE_FLOW_H
#include "dire_battle_actions.h"
#include "dire_source_query.h"

typedef struct {
    DireBattleState battle;
    uint8_t category,action; /* record+EF/F0 */
    uint8_t pending,pending_category,pending_action; /* record+F3/F4/F5 */
    uint8_t script_handoff; /* record+FE */
    int16_t state_9dc,state_9de; /* source258A18C initialization */
    uint8_t script_active,script_kind,script_index; /* record107/109/10A */
} DireBattleFlow;

/* Source25B5588 and25B5CB8/25B5C48. A successful callback means service
 * execution, not acceptance. Only the native action-start owner updates the
 * current category/action/phase; deferred requests must not reset animation.
 *25ACF44 scans an action->signed-adjustment table and calls25ACCCC. It does
 * not restore an EMC cursor; do not map it to a native script/task getter.
 */
static inline bool dire_flow_request_kind(DireBattleFlow *s,unsigned kind,
        unsigned category,unsigned action,DireBattleHost *h) {
    unsigned r=0;float f=0;
    if(s->category==11)return true;
    if(!dire_battle_call(h,0x25acf44,0,0,0,0,0,0,&r,&f))return dmcap_false(__FILE__,__func__,__LINE__);
    if(kind==5) {
        if(!dire_battle_call(h,DM_READY,0,0,0,0,0,0,&r,&f))return dmcap_false(__FILE__,__func__,__LINE__);
        if(!r) {
            s->pending=1;s->pending_category=(uint8_t)category;
            s->pending_action=(uint8_t)action;return true;
        }
    }
    if(!dire_battle_call(h,0x25a53e8,category,action,kind,0,0,0,&r,&f))return dmcap_false(__FILE__,__func__,__LINE__);
    if(kind==5)s->script_handoff=1;
    return true;
}
static inline bool dire_flow_request(DireBattleFlow *s,bool deferred,
        unsigned category,unsigned action,DireBattleHost *h) {
    return dire_flow_request_kind(s,deferred?5:2,category,action,h);
}

/* Source258A18C, including special reset reasons. Normal entry starts mode2
 * and forced request0/4. Placement/heading comes from the source spawn owner,
 * not a preview shore anchor or a guessed player-target helper.
 */
static inline bool dire_flow_spawn(DireBattleFlow *s,unsigned reason,unsigned slot,DireBattleHost *h) {
    unsigned r=0;float f=0;s->battle.phase.flag_ee=0;
    if(reason!=1 && reason!=2 && reason!=4) {
        if(!dire_battle_call(h,0x218cf68,slot,0,0,0,0,0,&r,&f) ||
           !dire_battle_call(h,DM_MODE,2,0,0,0,0,0,&r,&f) ||
           !dire_flow_request_kind(s,1,0,4,h))return dmcap_false(__FILE__,__func__,__LINE__);
    }
    s->state_9dc=s->state_9de=50; /* source signedH at1004C1E4 */
    return true;
}

typedef struct {DireBattleFlow *state;DireBattleHost *host;} DireFlowDispatch;
static inline bool dire_flow_service(void *context,DireBattleCommand *q) {
    DireFlowDispatch *p=context;
    if(q->api==0x25b5588 || q->api==DM_REQUEST)
        return dire_flow_request(p->state,q->api==DM_REQUEST,q->a[0],q->a[1],p->host);
    return p->host->call(p->host->context,q);
}
static inline bool dire_flow_effect_flags(void *context,unsigned object,unsigned flags) {
    DireFlowDispatch *p=context;return p->host->effect_flags(p->host->context,object,flags);
}

/* Source2592874 tail reads the UPDATED mode/EE after the selected handler.
 * It does not execute a second handler merely because a successor was asked
 * for. In particular the dive handoff must expose mode2 in this same call.
 */
static inline bool dire_flow_step(DireBattleFlow *s,DireBattleHost *h) {
    DireFlowDispatch p={s,h};DireBattleHost wrapped={&p,dire_flow_service,dire_flow_effect_flags};
    if(!dire_battle_step(&s->battle,s->category,s->action,&wrapped))return dmcap_false(__FILE__,__func__,__LINE__);
    unsigned r=0;float f=0;
    if(s->battle.phase.mode==1) {
        if(!dire_battle_call(h,DM_SUPPRESS_REACTION,0,0,0,0,0,0,&r,&f) ||
           !dire_battle_call(h,DM_SLOPE_HOLD,0,0,0,0,0,0,&r,&f))return dmcap_false(__FILE__,__func__,__LINE__);
    }
    unsigned ee=s->battle.phase.flag_ee;
    if(ee&3) {
        if(!dire_battle_call(h,DM_SUPPRESS_REACTION,0,0,0,0,0,0,&r,&f) ||
           !dire_battle_call(h,DM_SLOPE_HOLD,0,0,0,0,0,0,&r,&f))return dmcap_false(__FILE__,__func__,__LINE__);
        if((ee&1) && !dire_battle_call(h,DM_HOLD_TRANSLATION,0,0,0,0,0,0,&r,&f))return dmcap_false(__FILE__,__func__,__LINE__);
    }
    return true;
}

/* Additional real EMC predicates2598560/2598D14. Query4/5 depend on live
 * bone/world matrices and remain unsupported, rather than returning false as
 * if they were implemented. Query6 uses timer<=0 OR unordered, not equality.
 */
static inline bool dire_flow_query(const DireBattleFlow *s,unsigned query,
        unsigned area,const float xyz[3],unsigned *result) {
    if(query<=2)*result=dire_source_query(query,s->battle.phase.flag_ee,area,xyz);
    else if(query==3)*result=s->battle.burst.flags==0;
    else if(query==6)*result=!(s->battle.phase.timer>0);
    else if(query>6)*result=0; /* Original default */
    else return dmcap_false(__FILE__,__func__,__LINE__);
    return true;
}

/* Source258B2F4..258B308, reached only on the non-suppressed species update.
 * Timer belongs to the actor and survives action changes. No clamp, animation
 * rate multiplier or host wall clock; keep the original fused subtract.
 */
static inline void dire_flow_timer(DireBattleFlow *s,float dt) {
    if(s->battle.phase.timer>0)s->battle.phase.timer=fmaf(-dt,0.5f,s->battle.phase.timer);
}
/* Source2598E88/2598EF8: source script command qualifiers, not a newly
 * designed attack chooser. The part counters use their original service. */
static inline bool dire_flow_qualify(const DireBattleFlow *s,unsigned kind,
        unsigned argument,DireBattleHost *h,unsigned *result) {
    bool special=!!(s->battle.phase.flag_ee&4);unsigned r=0;float f=0;
    if(kind==0) {
        *result=special?(argument==0 || argument==2 || argument==3 || argument==5 || argument==6):argument==6;
    } else if(kind==1) {
        if(special)*result=argument<=1 || argument==4 || argument==7;
        else if(argument==2 || argument==3) {
            if(!dire_battle_call(h,0x25c7874,argument,0,0,0,0,0,&r,&f))return dmcap_false(__FILE__,__func__,__LINE__);
            *result=r==2;
        } else *result=argument<=1 || argument==4 || argument==5 || argument==7;
    } else return dmcap_false(__FILE__,__func__,__LINE__);
    return true;
}
/* Source2598FB4: original phase-interruption eligibility. Positive water
 * meter threshold600, negative land meter, signed argument%100<60, and
 * record107/EE gates all precede the script handoff. No fixed-period cycle. */
static inline bool dire_flow_phase_gate(DireBattleFlow *s,int argument,
        DireBattleHost *h,unsigned *result) {
    unsigned r=0;float f=0;*result=0;
    if(!dire_battle_call(h,0x218cf68,s->battle.slot,0,0,0,0,0,&r,&f))return dmcap_false(__FILE__,__func__,__LINE__);
    if(r!=14)return true;
    if(s->script_active){*result=1;return true;}
    unsigned ee=s->battle.phase.flag_ee;
    if(!(ee&3)) {
        if(argument%100>=60)return true;
        if(s->battle.phase.mode==2) {
            if(s->battle.phase_meter<600.0f)return true;
            s->battle.phase.flag_ee|=1;
        } else if(s->battle.phase.mode==0) {
            if(!(s->battle.phase_meter<0))return true;
            s->battle.phase.flag_ee|=2;
        } else return true;
    }
    s->script_kind=0;s->script_active=1;s->script_index=255;*result=1;
    return true;
}
#endif
