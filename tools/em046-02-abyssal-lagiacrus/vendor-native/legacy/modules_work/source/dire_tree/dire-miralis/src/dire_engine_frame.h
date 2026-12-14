/* Source25ADDAC control flow with resident species/action/model/physics.
 * Leaf common status/timer/manager services remain source services. Missing
 * services fail transport; an absent provider never selects donor behavior.
 * Include after DireEngineResident is defined (dire_engine_resident.h). */
#ifndef DIRE_ENGINE_FRAME_H
#define DIRE_ENGINE_FRAME_H

static inline bool dire_engine_frame_global(DireEngineOwner *h,bool *value) {
    return h->common_pose.global && h->common_pose.global(h->common_pose.context,value);
}
static inline bool dire_engine_resident_frame_prefix(DireEngineResident *s,
        bool *proceed,unsigned *changed) {
    DireEngineOwner *h=s->engine;DireCommonFrame *c=&s->common_frame;
    DireCombatOwner *actor=&s->actor;DireBattleFlow *f=&actor->update.flow;
    DireActionTailHost tail=dire_action_owner_tail(&actor->actions);
    DireActionCommonHost common={&actor->common,tail.other};
    DireBattleHost host={&common,dire_action_common_call,dire_action_common_flags};
    unsigned r=0;float fp=0;bool global=false;*proceed=false;*changed=0;
    if(!c->ready || !h->motion.frame.ready)return dmcap_false(__FILE__,__func__,__LINE__);
    const float dt=h->motion.frame.dt;
#define FRAME_CALL(api,a) do {if(!dire_battle_call(&host,api,a,0,0,0,0,0,&r,&fp))return dmcap_false(__FILE__,__func__,__LINE__);}while(0)
    /*25ADE5C..25ADF68. Query the global for EACH slot, as the source does;
     * update the timer even when that slot's object handle isFFFFFFFF. */
    for(unsigned i=0;i<3;i++) {
        if(!dire_engine_frame_global(h,&global))return dmcap_false(__FILE__,__func__,__LINE__);
        if(!global && !s->selection_hold && c->timers[i]>0.f)
            c->timers[i]=-fmaf(dt,0.5f,-c->timers[i]); /* source FNMSUBS, including -0 */
        if(c->objects[i]==UINT32_MAX)continue;
        FRAME_CALL(0x25d0a50,c->objects[i]);
        if(!r) {
            FRAME_CALL(0x25d04c0,c->objects[i]);
            if((int32_t)r>0)c->field_a00++;
        } else {
            if(c->timers[i]>0.f)continue;
            FRAME_CALL(0x25d04c0,c->objects[i]);
            if((int32_t)r>0)c->field_a00++;
            FRAME_CALL(0x25d03e8,c->objects[i]);
        }
        c->objects[i]=UINT32_MAX;
    }
    FRAME_CALL(0x25a0934,0);
    /* This branch can move/reclassify the actor. It is neither an always
     * successful no-op nor a guessed shoreline movement controller. */
    if(c->field_104 && f->battle.area!=c->field_bab) {
        if(!c->area_transition || !c->area_transition(c->area_context))return dmcap_false(__FILE__,__func__,__LINE__);
    }
    if(f->battle.area!=c->current_area) {
        if(!(f->battle.record_flags&8u)){s->action.exit_17=5;return true;}
        if(!(f->battle.record_flags&1u)) {
            actor->tail.field_948=actor->tail.field_af0=0;
            actor->tail.field_af4=0;c->field_944=0;
            FRAME_CALL(0x25a5a7c,0);
        }
    }
    /*25A7748 precedes the mapped frame clears; CF0 is not guarded by450. */
    if(c->timer_cf0>0.f) {
        c->timer_cf0=-fmaf(dt,0.5f,-c->timer_cf0);
        if(!(c->timer_cf0>0.f))FRAME_CALL(0x25a76e8,0);
    }
    if(!dire_engine_resident_frame_begin(s))return dmcap_false(__FILE__,__func__,__LINE__);
    if(c->field_84d){memcpy(c->field_870,c->field_860,12);c->field_870[3]=0;}
    c->field_3fb=0;f->battle.aim_enabled=0; /* SAME source820 used by projectile actions */
    c->field_84d=1;c->field_830=0.029999999329447746f;
    if(!c->field_103) {
        FRAME_CALL(0x25a7794,0);
        if(r) {
            c->field_103=1;
            FRAME_CALL(0x25a0d50,0);FRAME_CALL(0x25a4d94,0);
            actor->tail.status_duration=0;actor->tail.status_flags&=(uint8_t)~0xf7u;
            actor->tail.repeat_duration=0;actor->tail.field_a94=0;
            /* em075 virtual22C=2589AA4 is an actual BLR. */
            FRAME_CALL(0x25bfb04,0);actor->tail.rethink=0;
        }
    }
    FRAME_CALL(0x25a9030,0);
    if(!dire_engine_frame_global(h,&global))return dmcap_false(__FILE__,__func__,__LINE__);
    if(!global && !s->selection_hold) {
        static const unsigned stages[]={0x25a913c,0x25a9238,0x25a936c,0x25a9af0,
            0x25aa0a4,0x25aadb4,0x25ab2dc,0x25abd3c};
        for(unsigned i=0;i<sizeof stages/sizeof stages[0];i++)FRAME_CALL(stages[i],0);
    }
    FRAME_CALL(0x25a0db0,0); /* same common rate owner as accepted actions */
    if(!dire_engine_frame_global(h,&global))return dmcap_false(__FILE__,__func__,__LINE__);
    if(!global && !s->selection_hold) {
        FRAME_CALL(0x25c8a58,0);FRAME_CALL(0x25cb6fc,0);*changed=r;c->field_9e2=0;
    }
    *proceed=true;return true;
#undef FRAME_CALL
}
/*25AE574..680, after the SAME actor's species update. */
static inline bool dire_engine_resident_frame_select(DireEngineResident *s,unsigned changed) {
    DireCombatOwner *actor=&s->actor;DireBattleFlow *f=&actor->update.flow;
    DireActionTailHost tail=dire_action_owner_tail(&actor->actions);
    DireActionCommonHost common={&actor->common,tail.other};
    DireBattleHost host={&common,dire_action_common_call,dire_action_common_flags};
    unsigned r=0;float fp=0;
#define FRAME_CALL(api,a) do {if(!dire_battle_call(&host,api,a,0,0,0,0,0,&r,&fp))return dmcap_false(__FILE__,__func__,__LINE__);}while(0)
    FRAME_CALL(0x25ac338,0);
    if(changed)actor->tail.rethink=0;
    else {
        /*25AB4B0 excludes25A08B4 states and category13 BEFORE authority.
         * DM_READY alone is only25A087C, not the full eligibility getter. */
        bool suppressed=f->category==11 || f->category==14 || f->category==13 ||
            (f->category==12 && f->action==255);
        r=0;
        if(!suppressed)FRAME_CALL(DM_READY,0);
        if(r && actor->tail.rethink && !s->selection_hold) {
            if(!dire_engine_action_environment(actor,&host))return dmcap_false(__FILE__,__func__,__LINE__);
            FRAME_CALL(0x25c5484,0); /* return ignored at this ORIGINAL site */
        } else if(!(f->battle.record_flags&8u))FRAME_CALL(0x25a2cbc,0);
    }
    if(f->category==8 || f->category==9)FRAME_CALL(0x25ac830,0);
    else if(f->category==11 || f->category==14) {
        if(!(f->battle.record_flags&1u))s->action.field_950=1.f;
        if(!(f->battle.record_flags&0x10000u))s->action.field_a34=1.f;
    }
    return true;
#undef FRAME_CALL
}
static inline bool dire_engine_resident_common_frame(DireEngineResident *s) {
    DireEngineOwner *h=s->engine;DireBattleFlow *f=&s->actor.update.flow;
    bool proceed=false;unsigned changed=0;
    if(!dire_engine_resident_frame_prefix(s,&proceed,&changed))return dmcap_false(__FILE__,__func__,__LINE__);
    if(!proceed)return true;
    /* Actual virtual194=258AE20. Never recapture/restore pre-action state. */
    if(!dire_combat_owner_species(&s->actor,h->motion.frame.dt) ||
       !dire_engine_resident_frame_select(s,changed))return dmcap_false(__FILE__,__func__,__LINE__);
    if(!dire_engine_resident_action_group(s,&proceed))return dmcap_false(__FILE__,__func__,__LINE__);
    if(!proceed)return true; /* ordinary source exit; no model/physics */
    if(!dire_engine_resident_pre_model(s))return dmcap_false(__FILE__,__func__,__LINE__);
    s->common_frame.draw_d21=(uint8_t)(!(f->category==12 && f->action==255) &&
        f->battle.area==s->common_frame.current_area && s->action.flag_1);
    if(!dire_engine_owner_model_step(h) || !dire_engine_owner_position_store(h))return dmcap_false(__FILE__,__func__,__LINE__);
    return dire_engine_owner_motion_finish(h);
#undef FRAME_CALL
}
#endif
