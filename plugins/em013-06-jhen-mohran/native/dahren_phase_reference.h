/* MH4U v1.1 em046 source-side predicates. No GU memory writes or scene requests.
   Inputs: valid live encounter, max_hp > 0, ordinary map 6 route, owned actor.
   Use binary32, no fast-math. Never use a rounded UI percentage. */
#ifndef DAHREN_PHASE_REFERENCE_H
#define DAHREN_PHASE_REFERENCE_H
#include <stdbool.h>
#include <stdint.h>

/* 0x93BA30: lower bound for the normal signed-delta damage path only. */
static inline int32_t dahren_phase_floor(int32_t maximum) {
    return (int32_t)((float)maximum * 0.2f);
}
/* Call only at an EMC 0x5F case 30. A match executes the script branch. */
static inline bool dahren_emc_case30(int32_t hp, int32_t maximum) {
    const float ratio=(float)hp/(float)maximum;
    return (int32_t)(ratio*100.0f)<=30;
}
/* Slot 40, 0x82B89C. The caller handles the source P+15 edge.
   Never replace an accepted slay/ship failure with the result of this predicate. */
static inline bool dahren_repel_ratio(int32_t hp, int32_t maximum) {
    return (float)hp/(float)maximum<=0.3f;
}
/* Normal early actor transfer check only (0x927748). Radius + node index
   must come from the resolved route. This is NOT the group-end path,
   nor does it authorize moving the hunter or clearing the HP floor. */
typedef struct {
    uint8_t active_1ee, area_14c, destination_201, target_type_278;
    uint8_t authority_1d9, flags_b4e, announced_b4f, step_27c;
    bool route_present;
    float xz_distance, radius;
} DahrenEarlyTransfer;
static inline bool dahren_early_transfer(const DahrenEarlyTransfer *t) {
    return t->active_1ee==1 && t->area_14c==1 && t->destination_201==2 &&
           t->target_type_278==8 && t->authority_1d9==1 &&
           !(t->flags_b4e&1u) && t->announced_b4f==1 &&
           t->step_27c==0 && t->route_present && t->xz_distance<=t->radius;
}
/* Normal group 2 end, once 0x954058 was reached with type 8, a valid
   em046 1->2 link and step 0. Input is the actual incremented B4D byte. */
static inline bool dahren_group2_end_step0(uint8_t visits_after_increment,
                                           float xz_distance,float radius) {
    return visits_after_increment>=10 || xz_distance<=radius;
}
#endif
