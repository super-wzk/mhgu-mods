/* One actor-owned state graph for admission, source dispatch/species update
 * and GU body attacks. The engine fills constructor/quest/native inputs;
 * binding only links owners and never resets clocks, roots or attack slots. */
#ifndef DIRE_COMBAT_OWNER_H
#define DIRE_COMBAT_OWNER_H
#include "dire_action_owner.h"
#include "dire_battle_native.h"
typedef struct {
    DireBattleUpdate update;
    DireActionChange change;
    DireActionCommon common;
    DireActionAdmission admission;
    DireActionTail tail;
    DireActionOwner actions;
    DireBattleNative body;
} DireCombatOwner;
static inline void dire_combat_owner_bind(DireCombatOwner *s,const DireActionTailHost *services,
        DireCombatNative *native) {
    s->change.flow=&s->update.flow;s->common.change=&s->change;
    s->admission.common=&s->common;s->tail.admission=&s->admission;
    s->body=(DireBattleNative){native,services->other};
    s->actions.tail=*services;s->actions.tail.state=&s->tail;
    s->actions.tail.other=(DireBattleHost){&s->body,dire_battle_native_call,dire_battle_native_flags};
    s->actions.clear_body_slots=native?dire_combat_native_clear_body_slots:NULL;
    s->actions.body_context=native;
}
static inline bool dire_combat_owner_request(DireCombatOwner *s,unsigned category,unsigned action,
        unsigned kind,unsigned *disposition) {
    return dire_action_owner_request(&s->actions,category,action,kind,disposition);
}
/* Source script wrappers retain death guard, adjustment lookup, readiness,
 * pending handoff and original kind2/5. GU opcode0's kind0 is not this ABI. */
static inline bool dire_combat_owner_script(DireCombatOwner *s,bool deferred,
        unsigned category,unsigned action) {
    return dire_action_owner_flow_request(&s->actions,deferred,category,action);
}
static inline bool dire_combat_owner_dispatch(DireCombatOwner *s) {
    return dire_action_owner_flow_step(&s->actions);
}
static inline bool dire_combat_owner_species(DireCombatOwner *s,float dt) {
    return dire_action_owner_species(&s->actions,&s->update,dt);
}
static inline bool dire_combat_owner_spawn(DireCombatOwner *s,unsigned reason,unsigned slot) {
    DireActionTailHost tail=dire_action_owner_tail(&s->actions);
    DireBattleHost post={&tail,dire_action_tail_call,dire_action_tail_flags};
    DireActionAdmissionHost admission={&s->admission,post};
    DireBattleHost host={&admission,dire_admission_call,dire_admission_flags};
    return dire_flow_spawn(&s->update.flow,reason,slot,&host);
}
#endif
