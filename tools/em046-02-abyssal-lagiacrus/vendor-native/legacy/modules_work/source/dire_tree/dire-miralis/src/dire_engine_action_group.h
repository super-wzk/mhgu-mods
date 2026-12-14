/* Shared source25AE680..720: common action, eligible selection and ONE
 * synchronous FE handoff. The full frame still owns its entry/exit gates. */
#ifndef DIRE_ENGINE_ACTION_GROUP_H
#define DIRE_ENGINE_ACTION_GROUP_H
#include "dire_engine_action.h"

/* Actual25AC770. For em075, land water-bit enters mode2; mode2 without
 * that bit returns to0. Other modes are preserved. Do not classify the sea
 * by arbitrary world Y, or import GU's reordered material categories. */
static inline bool dire_engine_action_environment(DireCombatOwner *actor,DireBattleHost *host) {
    unsigned id=actor->tail.instance_id,mode=actor->update.flow.battle.phase.mode;
    unsigned material=actor->update.flow.battle.material,next=mode,result=0;float fp=0;
    bool water_switch=(id>=15 && id<18) || (id>=66 && id<=68) || id==75;
    if(id==22) {
        if(mode==0 && (material&0x1000u))next=4;
        else if(mode==4 && !(material&0x1000u))next=0;
    } else if(water_switch || id==18) {
        if(water_switch && mode==0 && (material&1u))next=2;
        else if(mode==2 && !(material&1u))next=0;
    }
    return next==mode || dire_battle_call(host,DM_MODE,next,0,0,0,0,0,&result,&fp);
}

static inline bool dire_engine_action_group(DireCombatOwner *actor,DireCommonAction *state,
        uint8_t field_450,DireCommonActionHandler handler,void *context,bool *proceed) {
    if(!dire_engine_action_step(actor,state,handler,context,proceed))return dmcap_false(__FILE__,__func__,__LINE__);
    if(!*proceed)return true;
    DireBattleFlow *f=&actor->update.flow;
    DireActionTailHost tail=dire_action_owner_tail(&actor->actions);
    DireBattleHost host={&tail,dire_action_tail_call,dire_action_tail_flags};
    unsigned ready=0,result=0;float fp=0;
    bool suppressed=f->category==11 || f->category==14 ||
        (f->category==12 && f->action==255) || f->category==13;
    if(!suppressed) {
        /* Original25AB4B0 queries authority BEFORE reading102. */
        if(!dire_battle_call(&host,DM_READY,0,0,0,0,0,0,&ready,&fp))return dmcap_false(__FILE__,__func__,__LINE__);
        if(ready && actor->tail.rethink && !field_450) {
            if(!dire_engine_action_environment(actor,&host) ||
               !dire_battle_call(&host,0x25c5484,0,0,0,0,0,0,&result,&fp))return dmcap_false(__FILE__,__func__,__LINE__);
            if(result)f->script_handoff=1;
        }
    }
    if(f->script_handoff) {
        f->script_handoff=0; /* actual25A3DC8, BEFORE the second dispatch */
        if(!dire_engine_action_step(actor,state,handler,context,proceed))return dmcap_false(__FILE__,__func__,__LINE__);
    }
    return true;
}
#endif
