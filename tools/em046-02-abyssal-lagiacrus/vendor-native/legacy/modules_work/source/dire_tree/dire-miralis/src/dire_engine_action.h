/* Source25AD094/25AD050 and special action25ACA10. The descriptor's
 * source member function is resolved by the caller, never reinterpreted as
 * a GU virtual index. This is one common-action stage, not a whole frame. */
#ifndef DIRE_ENGINE_ACTION_H
#define DIRE_ENGINE_ACTION_H
#include "dire_combat_owner.h"

typedef struct {
    uint8_t state_11,exit_17,flag_f1,kind_0c,flag_1;
    float timer_18;
    float field_950,field_a34;
    float field_a8,field_ac,field_dc,field_e0;
} DireCommonAction;
typedef bool (*DireCommonActionHandler)(void *);

/* Actual25ACA10. Positive timer waits; unordered follows the zero path.
 * These source-private fields are retained by the common frame owner, not
 * imported from similarly numbered GU record fields. */
static inline bool dire_engine_action_special(DireCombatOwner *actor,
        DireCommonAction *s,DireBattleHost *host) {
    DirePhase *p=&actor->update.flow.battle.phase;
    s->field_950=s->field_a34=1.f; /*25A707C,25A7090 */
    if(p->phase==0) {
        p->phase=1;
        s->field_a8=s->field_ac=s->field_dc=s->field_e0=0.f; /*25A9320(0,0) */
        unsigned r=0;float fp=0;
        if(!dire_battle_call(host,0x25aca08,1,0,0,0,0,0,&r,&fp))return dmcap_false(__FILE__,__func__,__LINE__);
        s->flag_1=0;
    } else if(p->phase==1 && !(s->timer_18>0.f)) {
        unsigned ready=0;float fp=0;
        if(!dire_battle_call(host,DM_READY,0,0,0,0,0,0,&ready,&fp))return dmcap_false(__FILE__,__func__,__LINE__);
        if(ready)s->exit_17=s->flag_f1?2:s->kind_0c==3?4:1;
    }
    return true;
}

/* Return transport success separately from the source continuation result.
 * A source return0 is an ordinary early frame exit, not a failed adapter. */
static inline bool dire_engine_action_step(DireCombatOwner *actor,DireCommonAction *s,
        DireCommonActionHandler handler,void *context,bool *proceed) {
    DireBattleFlow *f=&actor->update.flow;
    DireActionTailHost tail=dire_action_owner_tail(&actor->actions);
    DireBattleHost host={&tail,dire_action_tail_call,dire_action_tail_flags};
    unsigned result=0;float fp=0;*proceed=true;
    if(f->pending) { /*25AD050: readiness rechecked; do not force kind1 */
        if(!dire_battle_call(&host,DM_READY,0,0,0,0,0,0,&result,&fp))return dmcap_false(__FILE__,__func__,__LINE__);
        if(result && !dire_action_tail_request(&tail,f->pending_category,
                f->pending_action,0,&result))return dmcap_false(__FILE__,__func__,__LINE__);
        return true;
    }
    if(f->category==12 && f->action==255) {
        if(!dire_engine_action_special(actor,s,&host))return dmcap_false(__FILE__,__func__,__LINE__);
    } else if(!handler || !handler(context))return dmcap_false(__FILE__,__func__,__LINE__);
    if(s->state_11==2) {
        if(!(f->battle.record_flags&8u)){*proceed=false;return true;}
        DireActionTail *t=&actor->tail;DireActionCommon *c=&actor->common;
        /* Same actual common reset used by the accepted death/special tail;
         * reuse its status owner, preserving the idle timer conditional. */
        if(f->battle.idle_kind){f->battle.idle_kind=0;t->idle_timer=0;}
        t->rage_count=0;c->rage=0;t->rage_elapsed=0;
        t->status_base=actor->admission.status_count=1000;
        dire_action_tail_status(t,0);t->status_elapsed=0;
        t->status_flags&=(uint8_t)~0xf7u;
        t->field_33c=t->field_33d=t->field_33e=t->field_33f=0;
        t->field_94c=0;t->field_af4=t->field_af0=t->field_948=t->field_a94=0;
        s->state_11=0;s->flag_f1=1;
        /*25ACB54 resolves signed resource60->+2 (or source fallback).
         * Keep that lookup explicit until the live resource owner supplies
         * it; do not substitute a guessed delay or native animation length. */
        if(!dire_battle_call(&host,0x25acb54,0,0,0,0,0,0,&result,&fp))return dmcap_false(__FILE__,__func__,__LINE__);
        s->timer_18=(float)(int32_t)result;
        /*25ACFF0 has NO death guard, unlike25B5588/25B5CB8. */
        if(!dire_battle_call(&host,0x25acf44,0,0,0,0,0,0,&result,&fp) ||
           !dire_action_tail_request(&tail,12,255,1,&result))return dmcap_false(__FILE__,__func__,__LINE__);
        f->script_handoff=1;
        t->rethink=0; /*25A3F28, AFTER forced admission and its tail */
        return true;
    }
    *proceed=s->exit_17!=3 && s->exit_17!=4;
    return true;
}
#endif
