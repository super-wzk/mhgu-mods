/* Compose the verified native reaction interpreter with the SAME actor's
 * full source admission/cleanup/tail. Completion is handled after the native
 * invocation returns, in this dispatch; no callback invokes guest code. */
#ifndef DIRE_COMBAT_REACTION_OWNER_H
#define DIRE_COMBAT_REACTION_OWNER_H
#include "dire_combat_owner.h"
#include "dire_reaction_native.h"

typedef struct {
    DireCombatOwner *actor;
    DireReactionNative reaction;
    DireBattleHost services;
} DireCombatReactionOwner;

static inline bool dire_combat_reaction_owner_service(void *context,DireBattleCommand *q) {
    DireCombatReactionOwner *h=context;
    if(q->api==0x25a53e8) {
        unsigned disposition;
        if(!dire_combat_owner_request(h->actor,q->a[0],q->a[1],q->a[2],&disposition))return dmcap_false(__FILE__,__func__,__LINE__);
        /*25A53E8's caller does not interpret its ABI return as acceptance.
         * The actual installed action and pending state remain authoritative. */
        q->result=0;return true;
    }
    if(q->api==0x25a0d88) {
        unsigned status=h->actor->common.status;
        q->result=status==2 || status==3;return true;
    }
    if(q->api==0x25a3f18) {
        h->actor->tail.rethink=1;q->result=0;return true;
    }
    return h->services.call(h->services.context,q);
}
static inline bool dire_combat_reaction_owner_flags(void *context,unsigned object,unsigned flags) {
    DireCombatReactionOwner *h=context;
    return h->services.effect_flags(h->services.context,object,flags);
}

/* Bind after dire_combat_owner_bind, once for this actor. Keep the actual
 * source constructor state, loaded reaction data, clocks and native slots.
 * The caller supplies the verified scale/step/read/query/native services. */
static inline void dire_combat_reaction_owner_bind(DireCombatReactionOwner *h,
        DireCombatOwner *actor,const DireReactionNative *configuration) {
    h->actor=actor;h->reaction=*configuration;h->services=actor->body.other;
    h->reaction.state=&actor->update.flow;
    h->reaction.other=(DireBattleHost){h,dire_combat_reaction_owner_service,dire_combat_reaction_owner_flags};
    actor->body.other=(DireBattleHost){&h->reaction,dire_reaction_native_call,dire_reaction_native_flags};
}
#endif
