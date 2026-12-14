/* Source25B6910 root prelude and em075 virtual224=2598FB4. Resource/area
 * eligibility and stage are typed source services; callbacks in the native
 * interpreter must use captured inputs or plain memory, never nested guest.
 * This does not replace GU's outer root-admission/scheduling conditions. */
#ifndef DIRE_SCRIPT_ROOT_H
#define DIRE_SCRIPT_ROOT_H
#include "dire_script_native.h"

typedef struct {
    DireScriptExecution *execution;
    uint8_t manager_mode; /* source manager49, explicit producer */
    uint8_t field_a1b;    /* source-owned; no guessed GU offset */
} DireScriptRoot;

static inline bool dire_script_root_gate(DireScriptRoot *h,unsigned argument) {
    DireCombatOwner *actor=h->execution->script->owner->actor;
    DireBattleFlow *flow=&actor->update.flow;
    DireActionTailHost *tail=&actor->actions.tail;
    DireBattleHost services={&actor->actions,dire_action_owner_call,dire_action_owner_flags};
    unsigned result=0,resource=0;float fp=0;
    bool evaluate=h->manager_mode!=2;
    if(evaluate && !(flow->battle.record_flags&0x200)) {
        if(!tail->resource(tail->resource_context,actor->tail.instance_id,
            actor->tail.resource_variant,&resource))return dmcap_false(__FILE__,__func__,__LINE__);
        if(!dire_battle_call(&services,0x25a2774,resource,0,0,0,0,0,&result,&fp))return dmcap_false(__FILE__,__func__,__LINE__);
        if(result) {
            /* The original resolves AGAIN and only then reads current area.
             * Do not cache a prior resource or area across these services. */
            if(!tail->resource(tail->resource_context,actor->tail.instance_id,
                actor->tail.resource_variant,&resource))return dmcap_false(__FILE__,__func__,__LINE__);
            if(!dire_battle_call(&services,0x25a2810,resource,flow->battle.area,0,0,0,0,
                &result,&fp))return dmcap_false(__FILE__,__func__,__LINE__);
            evaluate=result!=0;
        }
    }
    if(evaluate && !dire_flow_phase_gate(flow,(int32_t)argument,&services,&result))return dmcap_false(__FILE__,__func__,__LINE__);
    if(!evaluate || !result) {
        /*25A58B4 clears ONLY these three fields, not25A7410 environment,
         * qualifier RNG, common108, timer or current script cursor. */
        flow->script_active=0;flow->script_kind=0;flow->script_index=255;
    }
    h->field_a1b=0;return true;
}
/* Actual GU B88F8 call at8375C corresponds to source25B6910 at25C5790.
 * Scope by current invocation AND actor; GU's Fatalis-specific switch must
 * not consume this call. Publish active to the verified87BFC/3F consumer
 * (source25C2FA4 reads107), so root0/0 can enter the original phase branch.
 * Other script fields remain source-owned until their consumers are bound. */
static inline bool dire_script_root_native(DireScriptRoot *h,unsigned actor,unsigned argument,
        bool *handled) {
    DireScriptExecution *e=h->execution;
    *handled=false;
    if(!e->active || actor!=e->script->native->actor)return true;
    *handled=true;
    if(!dire_script_root_gate(h,argument)) {e->callback_failed=true;return dmcap_false(__FILE__,__func__,__LINE__);}
    uint8_t active=e->script->owner->actor->update.flow.script_active;
    DireCombatNative *n=e->script->native;
    bool ok=n->write(n->context,n->actor+0x73f3,&active,1);
    if(!ok)e->callback_failed=true;
    return ok;
}
/* Source2A selector0:25C21CC ->25C02D4(kind15) ->20F5378.
 * The latter compares218CF68(source slot) with the selected byte. Native
 * 2A uses kind17 and reaches49224 from8E95C. Reuse its actual scanners;
 * replace only this stage predicate, scoped to this private actor/invoke.
 * GU virtual9C's slot is NOT a source slot producer. Read the same flow EA
 * used by the root gate, not the native slot argument. */
static inline bool dire_script_root_stage(DireScriptRoot *h,unsigned actor,unsigned stage,
        unsigned *result,bool *handled) {
    DireScriptExecution *e=h->execution;
    *handled=false;
    if(!e->active || actor!=e->script->native->actor)return true;
    *handled=true;
    DireCombatOwner *owner=e->script->owner->actor;
    DireBattleHost services={&owner->actions,dire_action_owner_call,dire_action_owner_flags};
    unsigned current=0;float fp=0;
    if(!dire_battle_call(&services,0x218cf68,owner->update.flow.battle.slot,0,0,0,0,0,
            &current,&fp)) {e->callback_failed=true;return dmcap_false(__FILE__,__func__,__LINE__);}
    *result=current==(uint8_t)stage;
    return true;
}
#endif
