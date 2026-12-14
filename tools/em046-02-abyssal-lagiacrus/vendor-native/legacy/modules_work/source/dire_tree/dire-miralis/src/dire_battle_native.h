/* Battle-owned handler attacks share the existing real GU slot transport.
 * All other commands retain their typed owner boundary; source service IDs
 * must never be forwarded as GU function addresses. */
#ifndef DIRE_BATTLE_NATIVE_H
#define DIRE_BATTLE_NATIVE_H
#include "dire_battle_actions.h"
#include "dire_combat_native.h"
#include "dire_battle_request.h"
typedef struct {DireCombatNative *native;DireBattleHost other;} DireBattleNative;
static inline bool dire_battle_native_call(void *context,DireBattleCommand *q) {
    DireBattleNative *h=context;
    if(dire_battle_source_request(q))return true;
    if(q->api==DM_ATTACK || q->api==DM_ATTACK_EX)
        return dire_combat_native_service(h->native,DM_ATTACK,q->a[0],q->a[1],q->a[2],q->a[3],
            q->fp[0],q->fp[1],&q->result,&q->float_result);
    return h->other.call(h->other.context,q);
}
static inline bool dire_battle_native_flags(void *context,unsigned object,unsigned flags) {
    DireBattleNative *h=context;
    return h->other.effect_flags(h->other.context,object,flags);
}
static inline bool dire_battle_native_step(DireBattleNative *h,DireBattleState *s,unsigned category,unsigned action) {
    DireBattleHost host={h,dire_battle_native_call,dire_battle_native_flags};
    return dire_battle_step(s,category,action,&host);
}
#endif
