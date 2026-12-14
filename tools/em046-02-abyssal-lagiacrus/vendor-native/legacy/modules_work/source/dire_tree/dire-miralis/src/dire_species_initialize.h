/* JPv96 em075 virtual184 (258A098), after common state construction and
 * before spawn virtual18C. Only the original writes occur: especially no
 * memset of the burst, part payloads, current action or animation state. */
#ifndef DIRE_SPECIES_INITIALIZE_H
#define DIRE_SPECIES_INITIALIZE_H
#include "dire_combat_owner.h"

/* Original fields whose later consumers are not yet part of CombatOwner.
 * Keep their initialization without guessing a native field or purpose. */
typedef struct {
    float field_2130,field_2168;
    uint32_t field_2134;
} DireSpeciesAuxiliary;

static inline void dire_species_initialize(DireCombatOwner *s,DireSpeciesAuxiliary *aux) {
    DireBattleUpdate *u=&s->update;DireBattleState *b=&u->flow.battle;
    b->phase.timer=-1.0f;             /* 1004B664 */
    u->previous_rage=s->common.rage; /* raw A14 byte, not the rage==1 predicate */
    b->phase_meter=200.0f;           /* 1004C1F0, NOT the 600 eligibility limit */
    u->previous_part=(s->tail.status_flags&2u)!=0; /* real25A42C4(2) */
    b->paired_flags=0;aux->field_2130=0;
    b->attack_bone=0;b->weight=0;s->change.reaction_count=0;
    aux->field_2168=0;aux->field_2134=0;
    for(unsigned i=0;i<3;i++)b->death_effects[i]=UINT32_MAX;
    b->burst.flags=0;
    for(unsigned i=0;i<6;i++)b->effects[i]=UINT32_MAX;
    for(unsigned i=0;i<18;i++)u->parts.slots[i].active=0;
}
#endif
