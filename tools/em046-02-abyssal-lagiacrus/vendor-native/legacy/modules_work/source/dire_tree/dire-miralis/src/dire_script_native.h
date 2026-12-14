/* Private EMC interpreter transport. Never call GU8282C: its extra
 * group13/14/19 routes and common resets are not original em075 semantics.
 * Reads/writes are plain guest memory IO, safe in scoped native callbacks;
 * no guest function is invoked. Unmapped source-only fields stay source-owned. */
#ifndef DIRE_SCRIPT_NATIVE_H
#define DIRE_SCRIPT_NATIVE_H
#include <stddef.h>
#include "dire_script_lifecycle.h"
#include "dire_combat_reaction_owner.h"

typedef struct {DireCombatScriptOwner *owner;DireCombatNative *native;} DireScriptNative;
typedef struct {
    DireScriptNative *script;
    bool ready,active,callback_failed;
} DireScriptExecution;

/* Actual corresponding operations:
 *25BF850 / GU script selection: B04/B08/B0C/B0D/B14 ->72F4/72F8/72FC/72FD/7304.
 *25BF994 / GU8282C interpreter reset: B16/B5C/B4D/E/F ->7307/734C/733D/E/F.
 *25BF8D0 / GU827FC selector clear: BAF/BB0/BB1/BB2/BB4 ->73D0/73D1/73D3/73D4/73D8.
 * B10 ->7300 (actual interpreter delay), BB3 ->73D5 (conditional retention).
 * Source3FA/B15/104 and common108 have no assumed native field here. */
typedef struct {unsigned offset,size,member;} DireScriptField;
#define DIRE_SCRIPT_FIELD(offset,size,member) {offset,size,(unsigned)offsetof(DireScriptLifecycle,member)}
static const DireScriptField dire_script_native_fields[]={
    DIRE_SCRIPT_FIELD(0x72f4,4,root),DIRE_SCRIPT_FIELD(0x72f8,4,cursor),
    DIRE_SCRIPT_FIELD(0x72fc,1,group),DIRE_SCRIPT_FIELD(0x72fd,1,slot),
    DIRE_SCRIPT_FIELD(0x7304,1,selected),DIRE_SCRIPT_FIELD(0x7300,4,timer),
    DIRE_SCRIPT_FIELD(0x7307,1,returns),DIRE_SCRIPT_FIELD(0x734c,1,depth),
    DIRE_SCRIPT_FIELD(0x733d,1,loop_count),DIRE_SCRIPT_FIELD(0x733e,1,loop_active),
    DIRE_SCRIPT_FIELD(0x733f,1,loop_exit),DIRE_SCRIPT_FIELD(0x73d8,4,selector),
    DIRE_SCRIPT_FIELD(0x73d0,1,selector_baf),DIRE_SCRIPT_FIELD(0x73d1,1,selector_bb0),
    DIRE_SCRIPT_FIELD(0x73d3,1,selector_bb1),DIRE_SCRIPT_FIELD(0x73d4,1,selector_bb2),
    DIRE_SCRIPT_FIELD(0x73d5,1,selector_bb3)
};
#undef DIRE_SCRIPT_FIELD
static inline bool dire_script_native_capture(DireScriptNative *h) {
    for(unsigned i=0;i<sizeof dire_script_native_fields/sizeof *dire_script_native_fields;i++) {
        const DireScriptField *f=dire_script_native_fields+i;
        if(!h->owner->read(h->owner->context,h->native->actor+f->offset,
            (unsigned char *)&h->owner->state+f->member,f->size))return dmcap_false(__FILE__,__func__,__LINE__);
    }
    return true;
}
static inline bool dire_script_native_publish(DireScriptNative *h) {
    for(unsigned i=0;i<sizeof dire_script_native_fields/sizeof *dire_script_native_fields;i++) {
        const DireScriptField *f=dire_script_native_fields+i;
        if(!h->native->write(h->native->context,h->native->actor+f->offset,
            (const unsigned char *)&h->owner->state+f->member,f->size))return dmcap_false(__FILE__,__func__,__LINE__);
    }
    return true;
}
static inline bool dire_script_native_initialize(DireScriptNative *h,unsigned root,bool ready) {
    return dire_script_native_capture(h) && dire_script_initialize(h->owner,root,ready) &&
        dire_script_native_publish(h);
}
static inline bool dire_script_native_restart(DireScriptNative *h,unsigned reason,bool ready) {
    return dire_script_native_capture(h) && dire_script_restart(h->owner,reason,ready) &&
        dire_script_native_publish(h);
}
static inline bool dire_script_native_select(DireScriptNative *h,unsigned group,unsigned slot,
        unsigned *selected) {
    return dire_script_native_capture(h) && dire_script_select(h->owner,group,slot,selected) &&
        dire_script_native_publish(h);
}
/* Only the em075 actor while its typed executor is active owns GU82D8C.
 * Original25CF350 unconditionally calls25BFB04(reason1); GU's BA44 guard
 * must not suppress it. Source ready is supplied at this actual call site.
 * Distinguish not-handled from transport failure in the hook return. */
static inline bool dire_script_native_reaction_restart(DireScriptNative *h,
        DireCombatReactionOwner *reaction,unsigned actor,bool ready,bool *handled) {
    *handled=false;
    if(!reaction->reaction.active || actor!=reaction->reaction.native->actor)return true;
    *handled=true;
    return dire_script_native_restart(h,1,ready);
}
/* The engine owner scopes its GU8282C hook to this invocation. Real FF uses
 * reason0 (source25C5250); restart commands use reason1. Query/request hooks
 * continue to use the existing single actor adapters. */
static inline bool dire_script_execution_restart(DireScriptExecution *h,unsigned actor,
        unsigned reason,bool *handled) {
    *handled=false;
    if(!h->active || actor!=h->script->native->actor)return true;
    *handled=true;
    bool ok=dire_script_native_restart(h->script,reason,h->ready);
    if(!ok)h->callback_failed=true;
    return ok;
}
static inline bool dire_script_execution_invoke(DireScriptExecution *h,unsigned *result) {
    DireCombatNative *n=h->script->native;
    unsigned args[]={n->actor};
    h->callback_failed=false;h->active=true;
    bool ok=n->call(n->context,0x82ddc,args,1,NULL,0,result);
    h->active=false;
    return ok && !h->callback_failed && dire_script_native_capture(h->script);
}
/*25C5484 entry: a missing cursor returns before delay processing. A positive
 * delay always consumes this update, even when subtraction crosses zero;
 * preserve negative overshoot and source single-rounding FNMSUBS.
 * source_dt is source actor+1C, not GU animation speed or record30. */
static inline bool dire_script_execution_step(DireScriptExecution *h,float source_dt,unsigned *result) {
    DireScriptNative *n=h->script;
    if(!dire_script_native_capture(n))return dmcap_false(__FILE__,__func__,__LINE__);
    if(!n->owner->state.cursor){*result=0;return true;}
    if(n->owner->state.timer>0.0f) {
        n->owner->state.timer=-fmaf(source_dt,0.5f,-n->owner->state.timer);
        *result=0;
        return n->native->write(n->native->context,n->native->actor+0x7300,
            &n->owner->state.timer,4);
    }
    return dire_script_execution_invoke(h,result);
}
/* Actual GU FF dispatch83BAC, BEFORE host-only flag mutation/dispatch.
 * Source25C69B4 sends group12 to25C6D44 unconditionally. GU83D8C instead
 * suppresses restart when its extra flags bit2 is set. Only this private
 * original group is intercepted; other FF paths remain explicit boundaries.
 * Resume855C4 continues the existing native token loop after source reset;
 * no guessed stack slots, no nested guest or invented scheduling limit. */
static inline bool dire_script_execution_terminal(DireScriptExecution *h,unsigned actor,
        unsigned *resume,bool *handled) {
    *handled=false;*resume=0;
    if(!h->active || actor!=h->script->native->actor)return true;
    if(!dire_script_native_capture(h->script)){h->callback_failed=true;return dmcap_false(__FILE__,__func__,__LINE__);}
    if(h->script->owner->state.group!=12)return true;
    *handled=true;
    if(!dire_script_native_restart(h->script,1,h->ready)) {
        h->callback_failed=true;return dmcap_false(__FILE__,__func__,__LINE__);
    }
    *resume=0x855c4;return true;
}
#endif
