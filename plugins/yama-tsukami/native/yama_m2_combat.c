/* Private fixed-first-move diagnostic. Source ticks own attack lifetime;
 * native GU owns collision, per-hit history, guard, defense and player HP.
 * Separate storage preserves the installed M1 runtime/reaction ABI.
 */
#include "yama_fu_attack_player.c"
#include "yama_fu_hunter_floor.c"
#define YAMA_BATTLE_EXTERNAL_TYPES 1
#include "yama_m2_battle_player.c"
#include "yama_gu_body_attack.c"
#include "yama_m2_hit_data.h"
#ifndef M2_PROFILE_COUNT
#define M2_PROFILE_COUNT 2u
static const unsigned m2_source_ids[2]={2,3};
static const unsigned m2_source_windows[2]={15,15};
#endif
static int combat_profile(unsigned id){
 for(unsigned j=0;j<M2_PROFILE_COUNT;j++)if(m2_source_ids[j]==id)return (int)j;
 return -1;
}
static unsigned combat_window(unsigned id){
#ifdef M2_REMAINING
 /*09D25CE8 refreshes attack1 duration99 every update until owner+324
  * differs from its captured resource. remaining_tick owns that boundary;
  * the unrefreshed generic49-tick countdown must not end this object. */
 if(id==1||id==21)return ~0u;
#endif
 int j=combat_profile(id);return j<0?0:m2_source_windows[j];
}
/* Each FU object has its own hit identity. Paired attacks emit at most two
 * non-overlapping objects; the one-event variants use slot0. */
static unsigned combat_lead(unsigned id){return id==111?10u:0u;}
static unsigned combat_selection(unsigned completed){
#ifdef M2_REMAINING
 /* Coverage only: normal landing/rise -> hold38 -> hold36 -> rotation ->
  * spray -> release -> suction. Natural source selection remains pending. */
 switch(completed%7u){case 0:return 9;case 1:return 2;case 2:return 7;case 3:return 15;
 case 4:return 8;case 5:return 0;default:return 12;}
#else
 #ifdef M2_BUGS
 return (completed&1)?12:0;
 #else
 (void)completed;return 12;
 #endif
#endif
}
static int combat_live_stage(unsigned stage){return stage==3||stage==4||stage==6;}
static unsigned combat_slot(unsigned id){
 return id==3||id==5||id==7||id==9?1u:0u;
}
static unsigned combat_diagnostic_minor(unsigned completed){
#ifdef M2_PAIRED_DIAGNOSTIC
 /* Explicit coverage order, never original weighted random selection. */
 switch(completed%6u){case 0:return 3;case 1:return 4;case 2:return 5;
 case 3:return 6;case 4:return 10;default:return 11;}
#else
 (void)completed;return 3;
#endif
}
typedef struct {
 uint32_t actor,generation,revision,fault,ticks,events,cancels;
 uint32_t age[2],pending[2],last_id;
 uint32_t world_attack;
 float hunter[3];
 uint32_t hunter_scene;
 YamaBattlePlayer player;
 YamaGuBodyAttack slots[2];
} M2Combat;
static M2Combat combats[CAPACITY];
/* Diagnostic pacing only: not FU think-time or a change to any animation.
 * Preserve20s: legacy1200 source ticks, FU30 candidate600. Count only
 * at the ready-to-select boundary while a valid upper-platform hunter exists.
 * Reactions/positioning/absence do not consume the hunter's test opportunity.
 * Separate storage preserves all published runtime/reaction/combat ABIs. */
#ifdef M2_NATURAL
#define M2_TEST_REST_TICKS 0u
#else
#define M2_TEST_REST_TICKS YAMA_DIAGNOSTIC_REST_TICKS
#endif
static uint32_t combat_test_rest[CAPACITY];
EXPORT unsigned m2_test_rest_ticks(void){return M2_TEST_REST_TICKS;}
static M2Combat*combat_for(Instance*i){return &combats[i-runtime.instances];}
EXPORT const M2Combat*m2_combats(void){return combats;}
EXPORT unsigned m2_combat_size(void){return sizeof(M2Combat);}
#ifdef M2_TARGETS
#include "yama_m2_target.c"
#endif
static void combat_lock(M2Combat*c){c->revision++;__asm__ volatile("dmb ish":::"memory");}
static void combat_unlock(M2Combat*c){__asm__ volatile("dmb ish":::"memory");c->revision++;}
#ifdef M2_SUCTION
#include "yama_m2_suction.c"
#endif
#ifdef M2_BUGS
#include "yama_m2_bugs.c"
#endif
#ifdef M2_REMAINING
#include "yama_m2_remaining.c"
static int combat_clear_slots(Instance*,M2Combat*);
#include "yama_m2_ground_ai.c"
#endif
#ifdef M2_NATURAL
#include "yama_m2_natural.c"
#endif
static void combat_created(Instance*i){
 M2Combat*c=combat_for(i);zero(c,sizeof(*c));c->actor=i->actor;c->generation=i->generation;
#ifdef M2_TARGETS
 target_created(i);
#ifdef M2_SENSING
 sensing_created(i);
#endif
#endif
 combat_test_rest[i-runtime.instances]=M2_TEST_REST_TICKS;
#ifdef M2_SUCTION
 suction_created(i);
#endif
#ifdef M2_BUGS
 bugs_created(i);
#endif
#ifdef M2_REMAINING
 remaining_created(i);ground_ai_created(i);
#ifdef M2_NATURAL
 natural_created(i);
#endif
#endif
}
extern unsigned yama_world_attack(unsigned actor,unsigned row,const float*position);
extern void yama_cancel_world_attack(unsigned actor,unsigned id);

static void combat_end_world_attack(Instance*i,M2Combat*c){
 if(!c->world_attack)return;
 yama_cancel_world_attack(i->actor,c->world_attack);
 c->world_attack=0;
}
static int combat_clear_slots(Instance*i,M2Combat*c){
 combat_end_world_attack(i,c);
 int ok=1;
#ifdef YAMA_SUCTION_BLOW_PRESENT
 gu_suction_blow_revoke(i->actor,i->generation);
#endif
 for(unsigned k=0;k<2;k++){
  if(!gu_body_attack_end(&c->slots[k],i->actor,i->generation))ok=0;
  c->age[k]=c->pending[k]=0;
 }
 if(!ok)c->fault=1;return ok;
}
static int combat_cancel(Instance*i){
#ifdef M2_REMAINING
 remaining_cancel(i);ground_ai_cancel(i);dust_cancel(i);
#ifdef M2_NATURAL
 natural_cancel(i);
#endif
#endif
#ifdef M2_BUGS
 bugs_cancel(i);
#endif
#ifdef M2_SUCTION
 suction_cancel(i);
#endif
 M2Combat*c=combat_for(i);combat_lock(c);int ok=combat_clear_slots(i,c);
 battle_player_cancel(&c->player);c->cancels++;
 combat_test_rest[i-runtime.instances]=M2_TEST_REST_TICKS;
 combat_unlock(c);return ok;
}
static void combat_destroying(Instance*i){
#ifdef M2_BUGS
 bugs_detach(i);
#endif
 combat_cancel(i);zero(combat_for(i),sizeof(M2Combat));
 combat_test_rest[i-runtime.instances]=0;
}
/* Current player position, not the donor's target pointer. Scene and original
 * floor classification are checked again by the battle player. */
static const float*combat_hunter(Instance*i,M2Combat*c){
#ifdef M2_TARGETS
 return target_hunter(i,c);
#else
 (void)i;
 uint32_t manager=read32(MAIN+0x2126f48),h=manager?read32(manager+0x58):0;
 c->hunter_scene=127;
 /* The controlled enemy is already restricted to Tower map1/area7 by
  * m1_dispatch. Local hunter1053 is255 in the captured live task, so it
  * cannot be used as a second map-ID gate. Match its current area instead;
  * source floor classification below still requires the upper platform. */
 if(!h||byte(h+0x1054)!=7)return 0;
 for(unsigned k=0;k<3;k++)c->hunter[k]=*(float*)(uintptr_t)(h+0x40+4*k)+(k==0?10110.f:(k==2?9809.f:0.f));
 if(!finite3(c->hunter))return 0;c->hunter_scene=197;return c->hunter;
#endif
}
/* Called once per existing FU tick. Event k0 stays unarmed; k1..15 retain
 * one native hit identity, k16 closes before the next collision traversal.
 * GU renders may subdivide a source tick; they do not generate fresh IDs. */
static int combat_tick(Instance*i,M1Reaction*r){
 M2Combat*c=combat_for(i);if(c->fault)return -1;combat_lock(c);
 for(unsigned k=0;k<2;k++)if(c->pending[k]&&c->age[k]<=combat_window(c->pending[k]))c->age[k]++;
 const float*h=combat_hunter(i,c);
#ifdef M2_REMAINING
 int ground=ground_ai_tick(i,r,c,h);
 if(ground){
  if(ground<0){c->fault=10;combat_clear_slots(i,c);}
  combat_unlock(c);return ground;
 }
#endif
#ifdef M2_NATURAL
 int result=natural_tick(i,r,c,h);
 if(result<0){c->fault=12;combat_clear_slots(i,c);}
 combat_unlock(c);return result;
#endif
 uint32_t*rest=&combat_test_rest[i-runtime.instances];Entry*s=&i->entry;
 if(!c->player.stage&&*rest){
  if(s->phase==2&&s->halt==2&&s->pending&&s->minor==0&&s->pc==0x09d276f8&&h){
   YamaHunterFloor floor;
   if(yama_hunter_floor(h,&floor)&&((floor.flags>>16)&255)==2)(*rest)--;
  }
  combat_unlock(c);return 0;
 }
 unsigned completed_before=c->player.completed;
#ifdef M2_REMAINING
 int remaining=remaining_tick(i,r,c,h);
 if(remaining){
  if(remaining<0){c->fault=9;combat_clear_slots(i,c);remaining_cancel(i);}
  combat_unlock(c);return remaining;
 }
#endif
#ifdef M2_BUGS
 if(!c->player.stage&&combat_selection(c->player.completed)==0&&!bugs_for(i)->native.ready){combat_unlock(c);return 0;}
 int released=bugs_tick(i,r,c,h);
 if(released){
  if(released<0){c->fault=8;combat_clear_slots(i,c);bugs_cancel(i);}
  combat_unlock(c);return released;
 }
#endif
#ifdef M2_SUCTION
 int special=suction_tick(i,r,c,h);
 if(special){
  if(special<0){c->fault=6;combat_clear_slots(i,c);suction_cancel(i);}
  combat_unlock(c);return special;
 }
#endif
 int done=battle_player_tick_pair(&i->entry,&c->player,(uint8_t*)r->recovery.scratch,h,c->hunter_scene,0x5321,
     combat_diagnostic_minor(c->player.completed));
 if(done<0){c->fault=2;combat_clear_slots(i,c);combat_unlock(c);return -1;}
 if(done){
  c->ticks++;uint8_t*f=(uint8_t*)r->recovery.scratch;
  r->major=f[0x298];r->mode=f[0x280];r->recoil=f[0x7ce];r->variant=f[0x7d4];
  if(c->player.stage==3){
#ifdef M2_REMAINING
   for(unsigned j=0;j<c->player.attack.effect_count;j++){
    YamaAttackContactEffect*e=&c->player.attack.effects[j];
    if(!dust_event(i,e->kind,e->scale,e->xyz)){c->fault=11;done=-1;break;}
   }
#endif
   for(unsigned j=0;j<c->player.attack.attack_count;j++){
    unsigned id=c->player.attack.attack_ids[j];
    if(combat_profile(id)<0){c->fault=3;done=-1;break;}
    unsigned k=combat_slot(id);
    if(c->pending[k]&&c->age[k]<=combat_window(c->pending[k])){c->fault=4;done=-1;break;}
    c->pending[k]=id;c->age[k]=0;c->last_id=id;c->events++;
   }
  }else if(!combat_clear_slots(i,c))done=-1;
  if(c->player.completed!=completed_before)*rest=M2_TEST_REST_TICKS;
 }
 combat_unlock(c);return done;
}
/* Commit only after final pose/entity submission in this GU dispatch. */
static int combat_commit(Instance*i){
 M2Combat*c=combat_for(i);if(c->fault)return 0;combat_lock(c);int ok=1;
#ifdef M2_SUCTION
 if(!suction_geometry(i)){c->fault=7;combat_clear_slots(i,c);suction_cancel(i);combat_unlock(c);return 0;}
#endif
#ifdef M2_REMAINING
 if(c->pending[1]!=111)combat_end_world_attack(i,c);
#endif
 for(unsigned k=0;k<2;k++){
  YamaGuBodyAttack*b=&c->slots[k];
  unsigned id=c->pending[k],window=combat_window(id);
  if(id&&!window){ok=0;break;}
  if(!id||c->age[k]<=combat_lead(id)||c->age[k]>window||
#ifdef M2_SUCTION
     !combat_live_stage(c->player.stage)){
#else
     c->player.stage!=3){
#endif
   if(!gu_body_attack_end(b,i->actor,i->generation))ok=0;
   if(k==1)combat_end_world_attack(i,c);
   if(id&&c->age[k]>window)c->pending[k]=0;
#ifdef M2_REMAINING
  }else if(id==111){
   if(!gu_body_attack_end(b,i->actor,i->generation)){ok=0;break;}
   if(!c->world_attack){
    const float*source=remaining_for(i)->blast_xyz;
    const float position[3]={source[0]-10110.f,source[1],source[2]-9809.f};
    c->world_attack=yama_world_attack(i->actor,m2_hde_indices[combat_profile(id)],position);
    if(!c->world_attack){ok=0;break;}
   }
#endif
  }else if(!b->owned){
   if(!b->actor&&!gu_body_attack_bind(b,i->actor,i->generation,k)){ok=0;break;}
   int profile=combat_profile(id);
   if(profile<0||!gu_body_attack_begin(b,i->actor,i->generation,id,m2_hde_indices[profile],m2_hde_records[profile])){ok=0;break;}
  }
 }
#ifdef M2_SUCTION
 if(c->slots[1].owned&&c->pending[1]==100&&ok){
  if(!gu_suction_live_bind(i->actor,i->generation,c->slots[1].body+0x998+0xb8))ok=0;
 }else gu_suction_live_revoke(i->actor,i->generation);
#ifdef YAMA_SUCTION_BLOW_PRESENT
 if(c->slots[0].owned&&c->pending[0]==16&&ok){
  if(!gu_suction_blow_bind(i->actor,i->generation,c->slots[0].body+0x998))ok=0;
 }else gu_suction_blow_revoke(i->actor,i->generation);
#endif
#endif
 if(!ok){c->fault=5;combat_clear_slots(i,c);}combat_unlock(c);return ok;
}
/* Hook after the native motion validity check. Only the duration test and
 * decrement are bypassed for this matching source-owned slot. Native lead,
 * active/motion checks and immunity timers64/68 still run; source k16 and
 * reaction/death/destructor cancellation use the original native reset.
 */
EXPORT int m2_source_lifetime(uint32_t slot){
#ifdef M2_BUGS
 if(bugs_ai_attack_lifetime(slot))return 1;
 if(bugs_filter_dash_attack(slot))return 0;
#endif
 for(unsigned n=0;n<CAPACITY;n++){
  Instance*i=&runtime.instances[n];M2Combat*c=&combats[n];
  if(i->status!=HANDOFF||i->reason||c->fault||c->actor!=i->actor||c->generation!=i->generation||
#ifdef M2_SUCTION
     !combat_live_stage(c->player.stage))continue;
#else
     c->player.stage!=3)continue;
#endif
  for(unsigned k=0;k<2;k++){
   YamaGuBodyAttack*b=&c->slots[k];
   if(!b->owned||!c->pending[k]||b->source_id!=c->pending[k]||c->age[k]<=combat_lead(c->pending[k])||
      c->age[k]>combat_window(c->pending[k])||slot!=b->body+0x998+0xb8*k)continue;
   uint32_t a=i->actor;
   if(!gba_owner(b,a,i->generation)||!owner_ok(&i->binding,a,i->generation)||
      gba16(slot+0x34)!=b->hit_id||!byte(slot+5)||read32(slot+0xc)!=a||
      (int32_t)read32(b->body+0x370)<=0||gba16(b->body+0x3ae)||
      byte(a+0x73e0)||byte(a+0x73e1)||byte(a+0x73e5)||
      byte(a+0x1053)!=YAMA_TOWER_CARRIER||byte(a+0x1054)!=7||(byte(a+0xba44)&2))return 0;
   return 1;
  }
 }
 return 0;
}
