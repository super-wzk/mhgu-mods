/* Mapped common-reset stores from JPv96 25A64B4. This is deliberately not
 * an initializer for the unimplemented common status/manager services.
 * Placement is an input from the completed native SET loader, never this
 * record's constructor zeros. Species initialization and spawn follow. */
#ifndef DIRE_SOURCE_COMMON_RESET_H
#define DIRE_SOURCE_COMMON_RESET_H
#include "dire_engine_resident.h"
static inline void dire_source_common_reset_pre(DireEngineResident *s,
        const DireActionRateParameters *parameters,uint8_t stage) {
    DireCombatOwner *a=&s->actor;DireBattleFlow *f=&a->update.flow;
    DireBattleState *b=&f->battle;
    s->action.state_11=0;s->action.exit_17=0;s->action.timer_18=0;
    s->action.field_dc=s->action.field_e0=0;
    s->action.field_a8=s->action.field_ac=1;
    s->action.flag_1=1;
    if(b->record_flags&1)b->record_flags|=8;
    a->common.parameters=parameters;
    a->common.rage=0;a->tail.rage_count=0;a->tail.rage_elapsed=0;
    b->phase.mode=0;b->phase.flag_ee=0;
    a->change.movement_multiplier=1;
    a->common.attack_rate=parameters->attack;
    a->common.defense_rate=parameters->defense;a->common.movement_rate=1;
    a->admission.field_33a=3;a->admission.field_106=0;
    a->admission.action_flags=0;b->target_kind=0;
    f->script_handoff=f->pending=0;
    f->pending_category=f->pending_action=0;
    b->slot=stage; /* source25A6670: real source stage manager115 */
    s->common_frame.field_103=0;
}
/* Mapped stores AFTER virtual184 and the common forced admission, BEFORE
 * virtual18C. Never clear102 here:25A66CC has already set rethink1. */
static inline void dire_source_common_reset_post(DireEngineResident *s,float base_scale,
        float size_rate) {
    DireCombatOwner *a=&s->actor;DireBattleFlow *f=&a->update.flow;
    DireBattleState *b=&f->battle;DireEngineOwner *h=s->engine;
    a->common.script_area=255;a->common.script_state=0;
    a->common.script_limit=900;a->common.script_elapsed=0;
    a->tail.status_base=a->admission.status_count=1000;
    dire_action_tail_status(&a->tail,0);a->tail.status_elapsed=0;
    a->tail.status_flags&=(uint8_t)~0xf7u;
    a->tail.field_33c=a->tail.field_33d=a->tail.field_33e=a->tail.field_33f=0;
    a->tail.field_948=a->tail.field_af0=a->tail.field_af4=0;
    a->tail.field_94c=0;a->tail.field_a94=0;
    a->tail.status_duration=a->tail.repeat_duration=0;
    a->tail.repeat_count0=a->tail.repeat_count1=0;
    a->tail.field_bb8=a->tail.field_bba=0;a->tail.field_bb9=255;
    b->idle_kind=0;a->tail.idle_timer=0;
    s->selection_hold=0;
    s->suppress_reaction=s->slope_hold=0;s->slope_timer=0;
    s->action.field_950=s->action.field_a34=0;
    s->common_frame.field_104=0;
    s->common_frame.field_bab=255;
    for(unsigned i=0;i<3;i++) {
        s->common_frame.objects[i]=UINT32_MAX;s->common_frame.timers[i]=0;
    }
    s->common_frame.timer_cf0=0;
    h->common_pose.base_scale=base_scale;h->common_pose.scale_rate=size_rate;
    h->playback.source.state_3f7=0;
    dire_query_primary_reset(h->query.primary);
}
#endif
