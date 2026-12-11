#include "shen_scope.h"
/* Fixed-address MHGURecomp development module. See package layout audit.
 * Exclusive stage1 profile, em019/task201/area5. No global busy.
 * Optional SHEN_M2_INPUTS adds area1/2 hunter snapshots and scoped damage hooks;
 * that module is a separate developer package, never the default M1 build.
 * Event resources live under private paths inside this profile's monster ARC.
 */
#include "runtime-bridge-abi.h"
#ifdef SHEN_FULL_QUEST
extern int shen_m1_runtime_quest_end(ShenM1Runtime *,void *);
extern unsigned shen_m1_runtime_timeout(ShenM1Runtime *,void *);
#endif
#include "event3_native.h"
#ifdef SHEN_FOOT_ATTACKS
#include "../stage-m3a/body_attack_runtime.h"
#endif
#define MAIN 0x200000u
#define MF(t,p,o) (*(t volatile *)((unsigned char *)(p)+(o)))
#ifdef SHEN_FULL_QUEST
extern volatile unsigned shen_test_start_area;
#endif
unsigned char shen_module_runtime[SHEN_M1_RUNTIME_CONTEXT_BYTES] __attribute__((aligned(16)));
unsigned char shen_module_native[4096] __attribute__((aligned(16)));
ShenEventNative shen_module_events;
unsigned shen_module_ready,shen_module_resource_ready,shen_module_token;
extern void shen_module_original_action(void *);
extern void shen_module_original_destroy(void *);
static ShenM1Runtime *runtime(void) {return (ShenM1Runtime *)shen_module_runtime;}
static ShenNativeContext *native(void) {return (ShenNativeContext *)shen_module_native;}
#ifdef SHEN_FULL_QUEST
unsigned shen_module_timeout(void *quest) {
    return shen_m1_runtime_timeout(runtime(),quest);
}
/* Original3A0660 is mov r0,#1; r4 owns the native quest traversal.
 * Its unconditional branch at668 otherwise makes even outcome0 succeed.
 * A false result must enter830, the native timeout-failure caller; test700
 * also permits success through QD flags / partial objectives. Other quests
 * return1 and resume the displaced store/success path at664. */
__attribute__((naked)) void shen_timeout_veneer(void) {
    __asm__ volatile("push {r1-r4,r12,lr}\nmov r0,r4\nbl shen_module_timeout\nstrb r0,[r4,#0x52]\ncmp r0,#0\npop {r1-r4,r12,lr}\naddeq lr,lr,#0x1cc\nbx lr");
}
#endif
#ifdef SHEN_DEATH_PORT
void shen_module_death_retire(void *obj) {
    shen_native_retire_owner(native(),obj);
#ifdef SHEN_PROJECTILE_VISUAL
    extern void shen_projectile_visual_retire_owner(unsigned);
    shen_projectile_visual_retire_owner((unsigned)obj);
#endif
}
#endif
#ifdef SHEN_PROJECTILE_VISUAL
extern int shen_projectile_resources_poll(void);
extern int shen_secondary_resources_poll(void);
extern void shen_projectile_visual_close(unsigned);
#include "../stage-m4/projectile_secondary_manager.h"
#endif
#ifdef SHEN_M2_INPUTS
extern void shen_m2_hunters_sample(unsigned,void *);
extern void shen_m2_hunters_reset(void);
#endif
#ifdef SHEN_M2_PARTS
extern void shen_m2_parts_reset(void);
#endif
#ifdef SHEN_M2_REACTIONS
extern void shen_m2_reaction_reset(void);
#endif
#ifdef SHEN_BODY_PORT
#include "../stage-m3a/body_adapter.h"
#include "../stage-m3a/body_resource.h"
extern unsigned shen_m2_body_part2_count(unsigned);
#endif
#ifdef SHEN_ATTACK_LAB
extern void shen_lab_marker(unsigned,void *);
unsigned shen_lab_shells_live(void) {
    ShenNativeStats s;shen_native_stats(native(),&s);return s.shells_live;
}
#endif
static int emit(void *user,void *obj,const ShenM1Event *event) {
    return shen_event3_native_emit(user,obj,(const ShenEventRequest *)event);
}
/* Three global request sites can run before our first target exists. Their
 * ordinary paths need only MAIN base; do not register DTI or claim resources. */
unsigned shen_module_hook_gate(ShenNativeContext *ignored,ShenNativeHookFrame *f) {
    (void)ignored;shen_native_bootstrap(native(),MAIN);return shen_native_hook_gate(native(),f);
}
unsigned shen_module_hook_select(ShenNativeContext *ignored,ShenNativeHookFrame *f) {
    (void)ignored;shen_native_bootstrap(native(),MAIN);return shen_native_hook_select(native(),f);
}
unsigned shen_module_hook_alloc_fail(ShenNativeContext *ignored,ShenNativeHookFrame *f) {
    (void)ignored;shen_native_bootstrap(native(),MAIN);return shen_native_hook_alloc_fail(native(),f);
}
unsigned shen_module_hook_target_result(ShenNativeContext *ignored,ShenNativeHookFrame *f) {
    (void)ignored;shen_native_bootstrap(native(),MAIN);
#ifdef SHEN_FOOT_ATTACKS
    shen_foot_result((void *)f->r[8],f->r[0],(void *)f->r[9]);
#endif
    return shen_native_hook_target_result(native(),f);
}
static int in_scope(void *obj) {
    if(!obj || MF(unsigned,obj,0)!=MAIN+0x17b44e8 ||
       MF(unsigned char,obj,0x1054)!=
#if defined(SHEN_FORTRESS_BATTLE) && !defined(SHEN_FULL_QUEST)
       5
#elif defined(SHEN_BACK_LAB) || defined(SHEN_BOMB_LAB)
       2
#elif defined(SHEN_AREA1_ROUTE)
#ifdef SHEN_FULL_QUEST
       (shen_test_start_area?shen_test_start_area:1u)
#else
       1
#endif
#else
       5
#endif
       || MF(unsigned short,obj,0xb5f4)!=SHEN_EM_ID)return 0;
    void *p=MF(void *,MAIN+0x1838d28,0);p=p?MF(void *,p,0):0;
    return p && MF(unsigned,p,0xe0)==SHEN_QUEST_ID;
}
static int initialize(void *obj) {
    if(shen_module_ready)return 1;
    if(!in_scope(obj) || shen_native_context_size()>sizeof(shen_module_native))return 0;
    ShenNativeConfig cfg={MAIN,412,sizeof(ShenEvent3Seed),shen_event3_native_state_size(),
        "cFUFortressShenM1Param","uFUFortressShenM1Event3",shen_event3_native_ops(),&shen_module_events};
    if(!shen_native_init(native(),&cfg))return 0;
    shen_native_hooks_ready(native(),7);
    shen_module_events.main_base=MAIN;shen_module_events.native=native();
    shen_module_events.debug_cadence=SHEN_EVENT_DEBUG_GU_PASSES;
    shen_module_events.world_unit=shen_module_events.model_unit=1.f;
    /* Projectile power bypasses native owner modifiers. Match the custom G4
     * quest's native attack row once; never multiply it into root/model scale. */
#ifdef SHEN_FULL_QUEST
    shen_module_events.fu_owner_multiplier=6.2f;
#else
    shen_module_events.fu_owner_multiplier=1.5f;
#endif
    ShenM1RuntimeConfig rt={SHEN_M1_RUNTIME_ABI,MAIN,emit,&shen_module_events,
                          SHEN_M1_DEBUG_FIXED_FU_INCREMENT,2.f,2};
    if(!shen_m1_runtime_init(runtime(),&rt))return 0;
    shen_module_ready=1;return 1;
}
int shen_module_think(void *obj,ShenM1OriginalThink original) {
    if(!initialize(obj))return original(obj);
#ifdef SHEN_FULL_QUEST
    if(shen_m1_runtime_quest_end(runtime(),obj))return original(obj);
#endif
    return shen_m1_runtime_think(runtime(),obj,original);
}
void shen_module_action(void *obj) {
    if(!initialize(obj)){shen_module_original_action(obj);return;}
#ifdef SHEN_FULL_QUEST
    if(shen_m1_runtime_quest_end(runtime(),obj)){shen_module_original_action(obj);return;}
#endif
    if(in_scope(obj) && !shen_module_resource_ready) {
        shen_module_resource_ready=shen_native_family_find(native(),0x5cb03aa3);
#ifdef SHEN_PROJECTILE_VISUAL
        if(shen_projectile_resources_poll()!=1)shen_module_resource_ready=0;
        if(shen_secondary_resources_poll()!=1)shen_module_resource_ready=0;
#endif
    }
    unsigned player_area=((unsigned (*)(void))(MAIN+0x4971c))();
    /* Legacy fixtures keep the explicit zero RNG input. HUNTER_SOURCES builds
     * override it only at the FU low-combo marker using the private stream. */
    ShenM1RuntimeInput input={++shen_module_token,0,0,player_area==
#if defined(SHEN_AREA1_ROUTE) && (!defined(SHEN_FORTRESS_BATTLE) || defined(SHEN_FULL_QUEST))
#ifdef SHEN_FULL_QUEST
        (shen_test_start_area?shen_test_start_area:1u)
#else
        1
#endif
#else
        5
#endif
        && shen_module_resource_ready};
#ifdef SHEN_INTRO
    extern unsigned shen_intro_scene_ready(void);
    if(!shen_test_start_area)input.start_ready=input.start_ready && shen_intro_scene_ready();
#endif
#ifdef SHEN_PROJECTILE_VISUAL
    /* Advance existing independent effects before this owner's new requests.
     * Positive owner actions are the explicit development cadence, not FU Hz. */
    if(MF(unsigned,shen_module_runtime,496)==(unsigned)obj)
        shen_secondary_owner_step((unsigned)obj,shen_module_token);
#endif
#ifdef SHEN_BODY_PORT
    if(MF(unsigned,shen_module_runtime,496)==(unsigned)obj &&
       MF(unsigned,shen_module_runtime,500)!=3 && MF(float,obj,0x1c)>0) {
        unsigned rec=MF(unsigned,obj,0x1428);
        if(rec && MF(int,rec,0x370)>0)shen_body_resource_apply(MAIN,obj);
    }
#endif
    shen_m1_runtime_action(runtime(),obj,&input,shen_module_original_action);
#ifdef SHEN_BODY_PORT
    /* Source species body-mask update is separate from damage aggregation.
     * Schedule it on the existing positive owned GU update, not each contact.
     * This cadence and part thresholds remain the explicit development ones. */
    if(shen_body_resource.owner==(unsigned)obj && MF(float,obj,0x1c)>0 &&
       MF(unsigned,shen_module_runtime,500)!=3)
        shen_body_update_mask(&shen_body_binding,(unsigned)obj,
                              shen_m2_body_part2_count((unsigned)obj));
#endif
#if defined(SHEN_M2_INPUTS) && !defined(SHEN_HUNTER_SOURCES)
    if(MF(unsigned,shen_module_runtime,496)==(unsigned)obj &&
       MF(unsigned,shen_module_runtime,500)!=3 && MF(float,obj,0x1c)>0)
        shen_m2_hunters_sample(MAIN,obj);
#endif
#ifdef SHEN_ATTACK_LAB
    if(in_scope(obj) && player_area==5 && shen_module_resource_ready && MF(float,obj,0x1c)>0
       && MF(unsigned,shen_module_runtime,500)!=3 && shen_module_token%90u==0)
        shen_lab_marker(MAIN,obj);
#endif
}
void shen_module_motion(void *obj) {
    if(!shen_module_ready){((void (*)(void *))(MAIN+0x951168))(obj);return;}
#ifdef SHEN_FULL_QUEST
    shen_m1_runtime_quest_end(runtime(),obj);
#endif
    shen_m1_runtime_motion(runtime(),obj);
}
void shen_module_destroy(void *obj) {
#ifdef SHEN_FOOT_ATTACKS
    shen_foot_release(obj,66);
#endif
#if defined(SHEN_BACK_LAB) || defined(SHEN_QUEST_BACK)
    extern void shen_back_release(void *);
    shen_back_release(obj);
#endif
    if(shen_module_ready && MF(unsigned,shen_module_runtime,496)==(unsigned)obj) {
#ifdef SHEN_AREA1_ROUTE
        shen_native_retire_owner(native(),obj);
#endif
        shen_m1_runtime_destroy(runtime(),obj);
#ifdef SHEN_M2_INPUTS
        shen_m2_hunters_reset();
#endif
#ifdef SHEN_HUNTER_SOURCES
        extern void shen_ai_reset(unsigned);
        shen_ai_reset(0);
#endif
#ifdef SHEN_M2_PARTS
        shen_m2_parts_reset();
#endif
#ifdef SHEN_M2_REACTIONS
        shen_m2_reaction_reset();
#endif
#ifdef SHEN_BODY_PORT
        shen_body_resource_release(obj);
        shen_body_reset(&shen_body_binding,(unsigned)obj);
#endif
        shen_native_family_adopt(native(),0);shen_module_resource_ready=0;
#ifdef SHEN_PROJECTILE_VISUAL
        shen_projectile_visual_close((unsigned)obj);
#endif
    }
    shen_module_original_destroy(obj);
}
