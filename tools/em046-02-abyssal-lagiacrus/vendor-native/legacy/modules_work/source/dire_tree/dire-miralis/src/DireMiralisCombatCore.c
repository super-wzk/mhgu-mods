/* D006 source-backed components. This library is not an enabled engine module.
 * GU owns clock history, native animation blending, attack slots and FX objects.
 * No private anchor, positional reset, invented selection or damage application.
 */
#include "dire_presentation_hits.h"
#include "dire_source_esq.h"
#include "dire_combat_native.h"
#include "dire_parts.h"
#include "dire_motion.h"
#include "dire_motion_native.h"
#include "dire_shell054.h"
#include "dire_shell054_native.h"
#include "dire_shell054_scene.h"
#include "dire_shell054_active.h"
#include "dire_shell001.h"
#include "dire_shell001_native.h"
#include "dire_shell001_lifecycle.h"
#include "dire_actions_native.h"
#include "dire_battle_actions.h"
#include "dire_battle_native.h"
#include "dire_effect_selectors.h"
#include "dire_battle_flow.h"
#include "dire_battle_update.h"
#include "dire_reaction_native.h"
#include "dire_action_change.h"
#include "dire_action_common.h"
#include "dire_action_admission.h"
#include "dire_action_tail.h"
#include "dire_action_owner.h"
#include "dire_combat_owner.h"
#include "dire_combat_reaction_owner.h"
#include "dire_combat_queries.h"
#include "dire_script_lifecycle.h"
#include "dire_script_native.h"
#include "dire_script_root.h"
#include "dire_script_schedule.h"

#define EXPORT __declspec(dllexport)
EXPORT bool dire_combat_script_schedule_begin(DireScriptSchedule *host,unsigned actor,bool *handled) {
    return dire_script_schedule_begin(host,actor,handled);
}
EXPORT bool dire_combat_script_schedule_root(DireScriptSchedule *host) {
    return dire_script_schedule_root(host);
}
EXPORT bool dire_combat_script_schedule_percent(DireScriptSchedule *host,unsigned actor,
        int *result,bool *handled) {
    return dire_script_schedule_percent(host,actor,result,handled);
}
EXPORT bool dire_combat_script_schedule_redraw(DireScriptSchedule *host,unsigned actor,
        unsigned *result,bool *handled) {
    return dire_script_schedule_redraw(host,actor,result,handled);
}
EXPORT bool dire_combat_script_schedule_native(DireScriptSchedule *host,unsigned actor,
        unsigned *resume,bool *handled) {
    return dire_script_schedule_native(host,actor,resume,handled);
}
EXPORT bool dire_combat_script_root_gate(DireScriptRoot *host,unsigned argument) {
    return dire_script_root_gate(host,argument);
}
EXPORT bool dire_combat_script_root_native(DireScriptRoot *host,unsigned actor,unsigned argument,bool *handled) {
    return dire_script_root_native(host,actor,argument,handled);
}
EXPORT bool dire_combat_script_root_stage(DireScriptRoot *host,unsigned actor,unsigned stage,
        unsigned *result,bool *handled) {
    return dire_script_root_stage(host,actor,stage,result,handled);
}
/* Raw native transport retained for diagnostics/composition. Source owner
 * updates use script_step so GU's delay helper cannot replace source timing. */
EXPORT bool dire_combat_script_execute(DireScriptExecution *host,unsigned *result) {
    return dire_script_execution_invoke(host,result);
}
EXPORT bool dire_combat_script_step(DireScriptExecution *host,float source_dt,unsigned *result) {
    return dire_script_execution_step(host,source_dt,result);
}
EXPORT bool dire_combat_script_terminal(DireScriptExecution *host,unsigned actor,
        unsigned *resume,bool *handled) {
    return dire_script_execution_terminal(host,actor,resume,handled);
}
EXPORT bool dire_combat_script_execution_restart(DireScriptExecution *host,unsigned actor,
        unsigned reason,bool *handled) {
    return dire_script_execution_restart(host,actor,reason,handled);
}
EXPORT bool dire_combat_script_native_initialize(DireScriptNative *host,unsigned root,bool ready) {
    return dire_script_native_initialize(host,root,ready);
}
EXPORT bool dire_combat_script_native_restart(DireScriptNative *host,unsigned reason,bool ready) {
    return dire_script_native_restart(host,reason,ready);
}
EXPORT bool dire_combat_script_native_select(DireScriptNative *host,unsigned group,unsigned slot,unsigned *selected) {
    return dire_script_native_select(host,group,slot,selected);
}
EXPORT bool dire_combat_script_native_capture(DireScriptNative *host) {
    return dire_script_native_capture(host);
}
EXPORT bool dire_combat_script_native_publish(DireScriptNative *host) {
    return dire_script_native_publish(host);
}
EXPORT bool dire_combat_script_reaction_restart(DireScriptNative *host,
        DireCombatReactionOwner *reaction,unsigned actor,bool ready,bool *handled) {
    return dire_script_native_reaction_restart(host,reaction,actor,ready,handled);
}
EXPORT bool dire_combat_script_initialize(DireCombatScriptOwner *host,unsigned root,bool ready) {
    return dire_script_initialize(host,root,ready);
}
EXPORT bool dire_combat_script_restart(DireCombatScriptOwner *host,unsigned reason,bool ready) {
    return dire_script_restart(host,reason,ready);
}
EXPORT bool dire_combat_script_select(DireCombatScriptOwner *host,unsigned group,unsigned slot,unsigned *selected) {
    return dire_script_select(host,group,slot,selected);
}
EXPORT bool dire_combat_owner_query_capture(const DireCombatOwner *state,
        DireCombatQueryPose *pose,unsigned mask,const DireReactionScale *scale,
        unsigned yaw,DireReactionMatrix matrix,void *context) {
    return dire_combat_queries_capture(state,pose,mask,scale,yaw,matrix,context);
}
EXPORT bool dire_combat_owner_query(const DireCombatOwner *state,
        const DireCombatQueryPose *pose,unsigned query,unsigned *result) {
    return dire_combat_queries_read(state,pose,query,result);
}
EXPORT void dire_combat_owner_link(DireCombatOwner *state,const DireActionTailHost *services,DireCombatNative *native) {
    dire_combat_owner_bind(state,services,native);
}
EXPORT void dire_combat_reaction_owner_link(DireCombatReactionOwner *host,DireCombatOwner *actor,
        const DireReactionNative *configuration) {
    dire_combat_reaction_owner_bind(host,actor,configuration);
}
EXPORT bool dire_combat_owner_accept(DireCombatOwner *state,unsigned category,unsigned action,
        unsigned kind,unsigned *disposition) {
    return dire_combat_owner_request(state,category,action,kind,disposition);
}
EXPORT bool dire_combat_owner_script_request(DireCombatOwner *state,bool deferred,
        unsigned category,unsigned action) {
    return dire_combat_owner_script(state,deferred,category,action);
}
EXPORT bool dire_combat_owner_step(DireCombatOwner *state) {
    return dire_combat_owner_dispatch(state);
}
EXPORT bool dire_combat_owner_update(DireCombatOwner *state,float dt) {
    return dire_combat_owner_species(state,dt);
}
EXPORT bool dire_combat_owner_start(DireCombatOwner *state,unsigned reason,unsigned slot) {
    return dire_combat_owner_spawn(state,reason,slot);
}
EXPORT bool dire_combat_action_owner_call(DireActionOwner *host,DireBattleCommand *command) {
    return dire_action_owner_call(host,command);
}
EXPORT bool dire_combat_action_owner_request(DireActionOwner *host,unsigned category,
        unsigned action,unsigned kind,unsigned *disposition) {
    return dire_action_owner_request(host,category,action,kind,disposition);
}
EXPORT bool dire_combat_action_owner_flow_request(DireActionOwner *host,bool deferred,unsigned category,unsigned action) {
    return dire_action_owner_flow_request(host,deferred,category,action);
}
EXPORT bool dire_combat_action_owner_flow_step(DireActionOwner *host) {
    return dire_action_owner_flow_step(host);
}
EXPORT void dire_combat_action_owner_bind(DireActionOwner *host,DireBattleUpdate *update) {
    dire_action_owner_bind(host,update);
}
EXPORT bool dire_combat_action_owner_species(DireActionOwner *host,DireBattleUpdate *update,float dt) {
    return dire_action_owner_species(host,update,dt);
}
EXPORT bool dire_combat_action_tail_trigger(DireActionTailHost *host,unsigned api,unsigned kind) {
    return dire_action_tail_trigger(host,api,kind);
}
EXPORT bool dire_combat_action_tail(DireActionTailHost *host,unsigned category,unsigned action) {
    return dire_action_tail(host,category,action);
}
EXPORT bool dire_combat_action_tail_request(DireActionTailHost *host,unsigned category,
        unsigned action,unsigned kind,unsigned *disposition) {
    return dire_action_tail_request(host,category,action,kind,disposition);
}
EXPORT bool dire_combat_action_tail_flow_request(DireActionTailHost *host,bool deferred,
        unsigned category,unsigned action) {
    return dire_action_tail_flow_request(host,deferred,category,action);
}
EXPORT bool dire_combat_action_tail_flow_step(DireActionTailHost *host) {
    return dire_action_tail_flow_step(host);
}
EXPORT bool dire_combat_admission_request(DireActionAdmission *state,unsigned category,
        unsigned action,unsigned kind,DireBattleHost *host,unsigned *disposition) {
    return dire_admission_request(state,category,action,kind,host,disposition);
}
EXPORT bool dire_combat_admission_flow_request(DireActionAdmissionHost *host,bool deferred,
        unsigned category,unsigned action) {
    return dire_admission_flow_request(host,deferred,category,action);
}
EXPORT bool dire_combat_admission_flow_step(DireActionAdmissionHost *host) {
    return dire_admission_flow_step(host);
}
EXPORT bool dire_combat_action_common_rates(DireActionCommon *state) {
    return dire_action_common_rates(state);
}
EXPORT bool dire_combat_action_common_environment(DireActionCommon *state,DireBattleHost *host) {
    return dire_action_common_environment(state,host);
}
EXPORT bool dire_combat_action_common_post(DireActionCommonHost *host,unsigned category,unsigned action) {
    return dire_action_common_post(host,category,action);
}
EXPORT bool dire_combat_action_change_pre(DireActionChange *state,uint8_t *category,
        uint8_t *action,DireBattleHost *host) {
    return dire_action_change_pre(state,category,action,host);
}
EXPORT bool dire_combat_action_change_post(DireActionChange *state,unsigned category,
        unsigned action,DireBattleHost *host) {
    return dire_action_change_post(state,category,action,host);
}
EXPORT bool dire_combat_action_change_speed(DireActionChange *state,DireBattleHost *host) {
    return dire_action_change_speed(state,host);
}
EXPORT bool dire_combat_reaction_query4(unsigned ee,const DireReactionScale *scale,
        DireReactionMatrix matrix,void *context,unsigned *result) {
    return dire_reaction_query4(ee,scale,matrix,context,result);
}
EXPORT bool dire_combat_source_request(DireBattleCommand *command) {
    return dire_battle_source_request(command);
}
EXPORT bool dire_combat_reaction_native_upload(DireReactionNative *host,unsigned address) {
    return dire_reaction_native_upload(host,address);
}
EXPORT bool dire_combat_reaction_native_step(DireReactionNative *host) {
    return dire_reaction_native_step(host);
}
EXPORT bool dire_combat_reaction_native_event(DireReactionNative *host,unsigned actor,
        unsigned kind,unsigned argument,unsigned *result) {
    return dire_reaction_native_event(host,actor,kind,argument,result);
}
EXPORT bool dire_combat_reaction_native_timer(DireReactionNative *host,unsigned actor,
        unsigned flags,unsigned *result) {
    return dire_reaction_native_timer(host,actor,flags,result);
}
EXPORT bool dire_combat_species_prefix(DireBattleUpdate *state,float dt,DireBattleHost *host) {
    return dire_battle_update_prefix(state,dt,host);
}
EXPORT bool dire_combat_species_step(DireBattleUpdate *state,float dt,DireBattleHost *host) {
    return dire_battle_update(state,dt,host);
}
EXPORT bool dire_combat_flow_qualify(const DireBattleFlow *state,unsigned kind,
        unsigned argument,DireBattleHost *host,unsigned *result) {
    return dire_flow_qualify(state,kind,argument,host,result);
}
EXPORT bool dire_combat_flow_phase_gate(DireBattleFlow *state,int argument,
        DireBattleHost *host,unsigned *result) {
    return dire_flow_phase_gate(state,argument,host,result);
}
EXPORT bool dire_combat_flow_spawn(DireBattleFlow *state,unsigned reason,unsigned slot,DireBattleHost *host) {
    return dire_flow_spawn(state,reason,slot,host);
}
EXPORT bool dire_combat_flow_step(DireBattleFlow *state,DireBattleHost *host) {
    return dire_flow_step(state,host);
}
EXPORT bool dire_combat_flow_request(DireBattleFlow *state,bool deferred,
        unsigned category,unsigned action,DireBattleHost *host) {
    return dire_flow_request(state,deferred,category,action,host);
}
EXPORT bool dire_combat_flow_query(const DireBattleFlow *state,unsigned query,
        unsigned area,const float xyz[3],unsigned *result) {
    return dire_flow_query(state,query,area,xyz,result);
}
EXPORT void dire_combat_flow_timer(DireBattleFlow *state,float dt) {
    dire_flow_timer(state,dt);
}
EXPORT bool dire_combat_effect_selector(unsigned selector,DireEffectSelector *out) {
    const DireEffectSelector *entry=dire_effect_selector(selector);
    if(!entry)return false;
    *out=*entry;return true;
}
EXPORT bool dire_combat_battle_native_step(DireBattleNative *host,DireBattleState *state,unsigned category,unsigned action) {
    return dire_battle_native_step(host,state,category,action);
}
EXPORT bool dire_combat_battle_step(DireBattleState *state,unsigned category,unsigned action,DireBattleHost *host) {
    return dire_battle_step(state,category,action,host);
}
EXPORT bool dire_combat_battle_finish(DireBattleState *state,bool water,DireBattleHost *host) {
    return dire_battle_finish(state,water,host);
}
EXPORT void dire_combat_reaction_event(DireBattleState *state,unsigned event) {
    dire_battle_reaction_event(state,event);
}
EXPORT bool dire_combat_death_clear(DireBattleState *state,DireBattleHost *host) {
    return dire_battle_death_clear(state,host);
}
EXPORT bool dire_combat_action_native_step(DireActionNative *host,DirePhase *state,
        unsigned category,unsigned action) {
    return dire_action_native_step(host,state,category,action);
}
EXPORT bool dire_combat_action_step(DirePhase *state,unsigned category,unsigned action,
        DireServiceCall call,void *context) {
    return dire_action_step(state,category,action,call,context);
}
EXPORT bool dire_combat_shell001_runtime_begin(DireShell001Runtime *host,const DireShell001Launch *launch) {
    return dire_shell001_runtime_begin(host,launch);
}
EXPORT bool dire_combat_shell001_runtime_step(DireShell001Runtime *host,bool owner_valid) {
    return dire_shell001_runtime_step(host,owner_valid);
}

EXPORT bool dire_combat_shell001_native_arm(DireCombatNative *host,unsigned shell,unsigned kind,unsigned serial) {
    return dire_shell001_native_arm(host,shell,kind,serial);
}
EXPORT bool dire_combat_shell001_native_submit(DireShell001Factory *host,const DireShell001Launch *launch,unsigned *object) {
    return dire_shell001_native_submit(host,launch,object);
}
EXPORT bool dire_combat_shell001_native_binding(DireShell001Factory *host,unsigned request,unsigned *resource) {
    return dire_shell001_native_binding(host,request,resource);
}
EXPORT bool dire_combat_shell001_native_descriptor(DireShell001Factory *host,unsigned request,DireShell001Launch *launch) {
    return dire_shell001_native_descriptor(host,request,launch);
}
EXPORT bool dire_combat_shell054_native_children_call(void *context,DireShell054Command *command) {
    return dire_shell054_native_children_call(context,command);
}

EXPORT bool dire_combat_shell001_begin(DireShell001 *state,const DireShell001Launch *launch,
        bool hitdata_ready,bool hitsize_ready,DireShell001Host *host) {
    return dire_shell001_begin(state,launch,hitdata_ready,hitsize_ready,host);
}
EXPORT bool dire_combat_shell001_step(DireShell001 *state,DireShell001Host *host) {
    return dire_shell001_step(state,host);
}
EXPORT bool dire_combat_shell054_children_call(void *context,DireShell054Command *command) {
    return dire_shell054_children_call(context,command);
}

EXPORT bool dire_combat_shell054_update(DireShell054Flight *flight,DireShell054Scene *scene,
        DireShell054Active *active,DireShell054ActiveHost *host) {
    return dire_shell054_update(flight,scene,active,host);
}

EXPORT unsigned dire_combat_core_api(void) {return 1;}
EXPORT bool dire_combat_burst_start(DireBattleState *state,unsigned kind,unsigned variant,DireBattleHost *host) {
    return dire_burst_start(state,kind,variant,host);
}
EXPORT bool dire_combat_burst_step(DireBattleState *state,float dt,DireBattleHost *host) {
    return dire_burst_step(state,dt,host);
}
EXPORT bool dire_combat_burst_stop(DireBattleState *state,DireBattleHost *host) {
    return dire_burst_stop(state,host);
}
EXPORT unsigned dire_combat_burst_random(unsigned seed) {
    return dire_burst_random((uint16_t)seed);
}
EXPORT bool dire_combat_shell054_retire(DireShell054Flight *flight,DireShell054Scene *scene,int duration,DireShell054FinishHost *h) {
    return dire_shell054_retire(flight,scene,duration,h);
}
EXPORT bool dire_combat_shell054_finish_step(DireShell054Flight *flight,DireShell054Scene *scene,
        float clock_step,bool owner_valid,DireShell054FinishHost *h) {
    return dire_shell054_finish_step(flight,scene,clock_step,owner_valid,h);
}
EXPORT bool dire_combat_shell054_native_clear(DireCombatNative *h,unsigned shell) {
    return dire_shell054_native_clear(h,shell);
}
EXPORT bool dire_combat_shell054_scene_begin(const DireShell054Launch *launch,const float matrix[16],
        const unsigned angle[3],unsigned seed,DireShell054Rotate rotate,void *rotate_context,
        DireShell054Flight *flight,DireShell054Scene *scene,DireShell054SceneHost *h) {
    return dire_shell054_scene_begin(launch,matrix,angle,(uint16_t)seed,rotate,rotate_context,flight,scene,h);
}
EXPORT bool dire_combat_shell054_parts_enqueue(DireParts *s,unsigned table,int base,bool hot,DireShell054PartsHost *h) {
    return dire_shell054_parts_enqueue(s,table,base,hot,h);
}
EXPORT bool dire_combat_shell054_parts_step(DireParts *s,float dt,bool suppressed,DireShell054PartsHost *h) {
    return dire_shell054_parts_step(s,dt,suppressed,h);
}
EXPORT bool dire_combat_shell054_native_arm(DireCombatNative *h,unsigned shell,unsigned kind,unsigned serial) {
    return dire_shell054_native_arm(h,shell,kind,serial);
}
EXPORT bool dire_combat_shell054_native_endpoints(DireCombatNative *h,unsigned shell,const DireShell054Flight *s) {
    return dire_shell054_native_endpoints(h,shell,s);
}
EXPORT bool dire_combat_shell054_rotate(void *context,float vector[3],const unsigned angle[3]) {
    return dire_shell054_rotate(context,vector,angle);
}
EXPORT bool dire_combat_shell054_launch(unsigned kind,int part,unsigned payload,unsigned quest,
                                      float scale,DireShell054Launch *out) {
    return dire_shell054_launch(kind,part,payload,quest,scale,out);
}
EXPORT bool dire_combat_shell054_part_fire(void *context,unsigned kind,int part,unsigned payload) {
    return dire_shell054_part_fire(context,kind,part,payload);
}
EXPORT bool dire_combat_shell054_begin(const DireShell054Launch *launch,const float matrix[16],
        const unsigned owner_angle[3],unsigned seed,DireShell054Rotate rotate,void *context,
        DireShell054Flight *out) {
    return dire_shell054_begin(launch,matrix,owner_angle,(uint16_t)seed,rotate,context,out);
}
EXPORT void dire_combat_shell054_integrate(DireShell054Flight *state,float dt) {
    dire_shell054_integrate(state,dt);
}
EXPORT bool dire_combat_turn_select(unsigned table,int delta,DireMotionRecipe *recipe,unsigned *small) {
    if(table>=sizeof dire_turn_tables/sizeof *dire_turn_tables)return false;
    uint8_t selected=0;*recipe=*dire_turn_select(dire_turn_tables+table,(int16_t)delta,&selected);
    *small=selected;return true;
}
EXPORT bool dire_combat_turn_step(unsigned table,DireTurnState *state,const DireMotionClock *clock) {
    if(table>=sizeof dire_turn_tables/sizeof *dire_turn_tables)return false;
    dire_turn_step(dire_turn_tables+table,state,clock);return true;
}
EXPORT bool dire_combat_turn_begin(unsigned table,DireTurnState *state,unsigned target,unsigned flags,DireTurnServices *host) {
    if(table>=sizeof dire_turn_tables/sizeof *dire_turn_tables)return false;
    return dire_turn_begin(dire_turn_tables+table,state,(uint16_t)target,(uint8_t)flags,host);
}
EXPORT bool dire_combat_turn_update(unsigned table,DireTurnState *state,float blend,bool blend_flag1,
                                   DireTurnServices *host,bool *complete) {
    if(table>=sizeof dire_turn_tables/sizeof *dire_turn_tables)return false;
    return dire_turn_update(dire_turn_tables+table,state,blend,blend_flag1,host,complete);
}
EXPORT float dire_combat_paired_approach(float current,float target,float speed,float dt) {
    return dire_paired_approach(current,target,speed,dt);
}
EXPORT void dire_combat_paired_select(unsigned positive,unsigned negative,float weight,float cursor,DirePairedMotion *out) {
    *out=dire_paired_select(positive,negative,weight,cursor);
}
EXPORT bool dire_combat_native_pair(DireCombatNative *host,const DirePairedMotion *pair,float rate) {
    return dire_motion_native_pair(host,pair,rate);
}
EXPORT bool dire_combat_aim_step(DireAimState *state,const DireAimInput *input,DireAimServices *host) {
    return dire_aim_step(state,input,host);
}
EXPORT bool dire_combat_parts_enqueue(DireParts *parts,unsigned table,int base,bool hot,DirePartServices *h) {
    return dire_parts_enqueue(parts,table,base,hot,h);
}
EXPORT bool dire_combat_parts_step(DireParts *parts,float dt,bool suppressed,DirePartServices *h) {
    return dire_parts_step(parts,dt,suppressed,h);
}
EXPORT bool dire_combat_presentation(unsigned clip,DireServiceCall service,void *context) {
    return dire_presentation_hits_step(clip,service,context);
}
EXPORT bool dire_combat_esq(unsigned clip,unsigned material,bool skip_primary,
    bool suppress_material,bool same_area,DireEsqGate gate,DireEsqEmit emit,void *context) {
    return dire_esq_step(clip,material,skip_primary,suppress_material,same_area,gate,emit,context);
}
EXPORT bool dire_combat_native_step(DireCombatNative *host,unsigned clip) {
    return dire_combat_native_presentation(host,clip);
}
EXPORT bool dire_combat_native_arm(DireCombatNative *host,unsigned slot,unsigned row,unsigned flags) {
    unsigned result=0;float f=0;
    return dire_combat_native_service(host,DM_ATTACK,slot,row,flags,0,0,0,&result,&f);
}
