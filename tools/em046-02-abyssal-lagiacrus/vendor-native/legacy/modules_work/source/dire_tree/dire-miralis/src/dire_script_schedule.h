/* Source25C56C4..25C57A8 root-token prelude. This replaces only that
 * scheduling boundary, not the complete25C5484 entry/token dispatcher. */
#ifndef DIRE_SCRIPT_SCHEDULE_H
#define DIRE_SCRIPT_SCHEDULE_H
#include "dire_script_root.h"

typedef struct {
    DireScriptRoot *root;
    unsigned random; /* original r16, full32 bits, signed only in its consumer */
    bool root_done;  /* original r24, per interpreter invocation */
} DireScriptSchedule;

static inline bool dire_script_schedule_draw(DireScriptSchedule *h) {
    DireCombatOwner *owner=h->root->execution->script->owner->actor;
    DireBattleHost services={&owner->actions,dire_action_owner_call,dire_action_owner_flags};
    unsigned next=0;float fp=0;
    /* Initial25C55A8 and redraw25BFE6C both use211ACF4(1).
     * Do not substitute GU49694/496F0 or burst211AD48. */
    if(!dire_battle_call(&services,0x211acf4,1,0,0,0,0,0,&next,&fp))return dmcap_false(__FILE__,__func__,__LINE__);
    h->random=next;return true;
}

static inline bool dire_script_schedule_begin(DireScriptSchedule *h,unsigned actor,bool *handled) {
    DireScriptExecution *e=h->root->execution;
    *handled=false;
    if(!e->active || actor!=e->script->native->actor)return true;
    *handled=true;h->root_done=false;
    if(!dire_script_schedule_draw(h)){e->callback_failed=true;return dmcap_false(__FILE__,__func__,__LINE__);}
    return true;
}

/* Source opcode2 selector0 uses signed full32 r16 %100 at25C084C.
 * GU85814..44 instead truncates to16 bits and uses unsigned arithmetic.
 * Supply this operand to the real native8E144(kind1) scanner at85848. */
static inline bool dire_script_schedule_percent(DireScriptSchedule *h,unsigned actor,
        int *result,bool *handled) {
    DireScriptExecution *e=h->root->execution;
    *handled=false;
    if(!e->active || actor!=e->script->native->actor)return true;
    *handled=true;*result=(int32_t)h->random%100;return true;
}

/* Opcode2 redraw is AFTER its scanner has published the new cursor,
 * BEFORE native8585C stores the random. Other RNG consumers are separate
 * call sites; this is not a global replacement for GU496F0. */
static inline bool dire_script_schedule_redraw(DireScriptSchedule *h,unsigned actor,
        unsigned *result,bool *handled) {
    DireScriptExecution *e=h->root->execution;
    *handled=false;
    if(!e->active || actor!=e->script->native->actor)return true;
    *handled=true;
    if(!dire_script_schedule_draw(h)){e->callback_failed=true;return dmcap_false(__FILE__,__func__,__LINE__);}
    *result=h->random;return true;
}

static inline bool dire_script_schedule_root(DireScriptSchedule *h) {
    DireCombatScriptOwner *s=h->root->execution->script->owner;
    unsigned table,first,selected;
    /* Source compares cursor addresses, irrespective of current group ID. */
    if(!s->read(s->context,s->state.root,&table,4) ||
       !s->read(s->context,table,&first,4))return dmcap_false(__FILE__,__func__,__LINE__);
    if(s->state.cursor!=first)return true;
    if(s->actor->tail.field_a94>0) {
        if(!dire_script_select(s,8,0,&selected))return dmcap_false(__FILE__,__func__,__LINE__);
        if(selected)return true; /* no root_done or RNG change */
    }
    if(s->actor->common.status==3) {
        if(!dire_script_select(s,9,0,&selected))return dmcap_false(__FILE__,__func__,__LINE__);
        if(selected)return true;
    }
    if(!h->root_done) {
        if(!dire_script_root_gate(h->root,h->random) || !dire_script_schedule_draw(h))return dmcap_false(__FILE__,__func__,__LINE__);
        h->root_done=true;
    }
    return true;
}

/* Attach at actual GU836A8, before B7C0/73F4/group20/native16-bit gates.
 * On success jump83770, the real token fetch. Native scanners and request
 * continuations remain live. Do not also run the old B88F8 root adapter. */
static inline bool dire_script_schedule_native(DireScriptSchedule *h,unsigned actor,
        unsigned *resume,bool *handled) {
    DireScriptExecution *e=h->root->execution;
    *handled=false;*resume=0;
    if(!e->active || actor!=e->script->native->actor)return true;
    *handled=true;
    if(!dire_script_native_capture(e->script) || !dire_script_schedule_root(h) ||
       !dire_script_native_publish(e->script)) {e->callback_failed=true;return dmcap_false(__FILE__,__func__,__LINE__);}
    uint8_t active=e->script->owner->actor->update.flow.script_active;
    DireCombatNative *n=e->script->native;
    if(!n->write(n->context,n->actor+0x73f3,&active,1)) {e->callback_failed=true;return dmcap_false(__FILE__,__func__,__LINE__);}
    *resume=0x83770;return true;
}
#endif
