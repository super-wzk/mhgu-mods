/* M1 adapter, deliberately not armed by construction. A source-backed bootstrap
 * must explicitly supply Entry + Pose; no fabricated starting clock is chosen.
 * Hooks are paired with the real donor ctor and its shared base dtor.
 * Normal-world update cadence and original task bootstrap remain release gates.
 */
#include <stdint.h>
#include "yama_source_time.h"

#define YAMA_TOWER_CARRIER 2u
#define YAMA_QUEST_ID 10011581u
uint32_t yama_main __attribute__((visibility("hidden")));
void yama_native_init(uint32_t base){yama_main=base;}
#ifdef M2_NATURAL
static float natural_rage_override(const void*);
#define ENTRY_BEFORE_WHOLE(s) do{float rage_speed=natural_rage_override(s);if(rage_speed>0.f){(s)->speed_factor=rage_speed;for(unsigned k=0;k<2;k++)(s)->ch[k].speed=2.f*rage_speed;}}while(0)
#endif
#ifdef M1_LIVE_RECOVERY
#ifdef M2_SUCTION
#include "yama_m2_suction_profile.h"
#endif
#include "yama_fu_recovery_player.c"
#define YAMA_PLAYERS_COMBINED 1
#include "yama_fu_air_player.c"
#include "yama_fu_reaction.c"
#else
#include "yama_m1_binding.c"
#endif
#define EXPORT __attribute__((visibility("default")))
#define MAIN yama_main
#define CAPACITY 4
#ifdef YAMA_TRANQ92_TEST
EXPORT void m94_grant_test_supplies(uint32_t actor);
#endif
enum { EMPTY, CREATED, SEEDED, RUNNING, HANDOFF, SUSPENDED };
enum { WHY_NONE, WHY_HOST_STATE, WHY_HOST_GATE, WHY_BINDING, WHY_BODY,
       WHY_SOURCE, WHY_DESTROYED, WHY_HOST_PENDING, WHY_TIME, WHY_DEAD, WHY_AREA,
       WHY_QUEST_END };
typedef struct {
 uint32_t actor,generation,status,reason,dispatches,feedbacks,major,minor;
 uint32_t body;
 float requested[3],observed[3],correction[3];
 float tick_credit,delta;
 Entry entry; Pose pose; Binding binding;
} Instance;
#ifdef YAMA_BACK90
static void back90_detach(Instance*);
#endif
typedef struct {
 uint32_t serial,generation,actor,event,status,reason,updates,phase,minor,step,pc,yaw;
 float xyz[3],requested[3],correction[3],clock[2],tick_credit,delta;
} Record;
typedef struct {
 uint32_t magic,version,generation,created,destroyed,duplicates,overflow,serial;
 Instance instances[CAPACITY]; Record records[64];
} Runtime;
#ifdef M1_BOOTSTRAP
#include "yama_m1_bootstrap.h"
#endif
static Runtime runtime;
#ifdef YAMA_POSE82
#include "yama_pose82.c"
#endif
static uint8_t byte(uint32_t p){return *(uint8_t*)(uintptr_t)p;}
static int finite3(const float*p){
 for(int k=0;k<3;k++){union{float f;uint32_t u;}v;v.f=p[k];if((v.u&0x7f800000)==0x7f800000)return 0;}return 1;
}
static int finite(float f){union{float f;uint32_t u;}v;v.f=f;return (v.u&0x7f800000)!=0x7f800000;}
static void zero(void*p,unsigned n){uint8_t*d=p;for(unsigned i=0;i<n;i++)d[i]=0;}
#ifdef M2_NATURAL
#include "yama_rewards73.c"
#include "yama_sdk_tower.c"
#endif
#ifdef M2_STORM
#include "yama_m2_storm.c"
#endif
#ifdef M2_REMAINING
#include "yama_m2_mist.c"
#include "yama_m2_dust.c"
#endif
static Instance*find(uint32_t actor){
 for(int i=0;i<CAPACITY;i++)if(runtime.instances[i].status&&runtime.instances[i].actor==actor)return &runtime.instances[i];
 return 0;
}
/* Native BD8B0 selects blood family from species/small flag. Daimyo returns1
 * (the blue family), ordinary red-blood monsters return0. Override only our
 * live, bound Yama owner; never change the actor species or shared effects.
 * A false answer means execute the entire original selector, not return0.
 */
EXPORT int m1_red_blood(uint32_t actor){
 Instance*i=find(actor);
 if(!i||(i->status!=RUNNING&&i->status!=HANDOFF)||i->reason||!i->body)return 0;
 if(byte(actor+0x1053)!=YAMA_TOWER_CARRIER||byte(actor+0x1054)!=7||
    byte(actor+0xb5f4)!=19||byte(actor+0xb5f5)!=3||byte(actor+0xb5f7)||
    read32(actor+0x1428)!=i->body)return 0;
 return owner_ok(&i->binding,actor,i->generation);
}
/* FU rage is owned by rage_states, including its timing and multipliers.
 * GU A3FAC would independently attach the donor's persistent C1103 emitter
 * to bone0. Suppress only that presentation producer for the bound Yama;
 * shared hit effects and our private storm/mist/dust factories bypass it. */
EXPORT int m86_host_rage_visual(uint32_t actor){return m1_red_blood(actor);}
/* Tower89 live snapshot: three donor em019_00u bank2/1121 parents remained
 * while B62C was zero. Filter this separate donor factory request, not only
 * A3FAC's persistent common rage handle. Private FU PEL leases are distinct.
 * The original factory and its stack arguments run unchanged on fallback. */
EXPORT int m89_host_particle(uint32_t actor,uint32_t resource,unsigned bank,unsigned id){
 if(bank!=2||id!=1121||!resource||!m1_red_blood(actor))return 0;
 return resource==read32(actor+0x1358)||resource==read32(actor+0xb624);
}
#ifdef M2_NATURAL
static void tranq92_incoming(Instance*);
#include "yama_special74.c"
#include "yama_shake74.c"
#endif
#include "yama_m1_diagnostic.c"
#ifdef M1_DAMAGE_TRACE
#include "yama_m1_damage_trace.c"
#endif
#ifdef M2_NATURAL
#include "yama_sound74.c"
#include "yama_m2_death.c"
#endif
static void record(Instance*i,uint32_t event){
 uint32_t serial=++runtime.serial;Record*r=&runtime.records[(serial-1)&63];
 r->serial=0;r->generation=i->generation;r->actor=i->actor;r->event=event;
 r->status=i->status;r->reason=i->reason;r->updates=i->entry.updates;r->phase=i->entry.phase;
 r->minor=i->entry.minor;r->step=i->entry.step;r->pc=i->entry.pc;r->yaw=i->entry.yaw;
 for(int k=0;k<3;k++){r->xyz[k]=i->entry.xyz[k];r->requested[k]=i->requested[k];r->correction[k]=i->correction[k];}
 for(int k=0;k<2;k++)r->clock[k]=i->entry.ch[k].pos;
 r->tick_credit=i->tick_credit;r->delta=i->delta;
 __asm__ volatile("dmb ish":::"memory");r->serial=serial;
}
static void suspend(Instance*i,uint32_t why){
#ifdef YAMA_BACK90
 back90_detach(i);
#endif
#ifdef M2_NATURAL
 rage_restore(i);
#endif
#ifdef M2_REMAINING
 dust_detach(i);mist_detach(i);
#endif
#ifdef M2_BUGS
 bugs_detach(i);
#endif
#ifdef M2_STORM
 storm_detach(i);
#endif
#ifdef M2_COMBAT
 combat_cancel(i);
#endif
 diag_incident(i,why);
 if(i->binding.attached)entry_binding_detach(&i->binding,i->actor,i->generation);
 i->status=SUSPENDED;i->reason=why;record(i,4);
}
#ifdef M2_NATURAL
/* GU owns quest results. Query both native end predicates: mode1 alone misses
 * failure phases5/6. Stop only this profile's living actor, leaving category11
 * death/corpse playback and native kill registration intact. No result writes.
 */
EXPORT int m1_quest_end(uint32_t actor){
 Instance*i=find(actor);
 if(!i||i->status<SEEDED)return 0;
 if(i->status==SUSPENDED)return i->reason==WHY_QUEST_END;
 if(byte(actor+0x1053)!=YAMA_TOWER_CARRIER||byte(actor+0x1054)!=7||
    byte(actor+0xb5f4)!=19||byte(actor+0xb5f5)!=3||byte(actor+0xb5f7))return 0;
 uint32_t body=read32(actor+0x1428);
 if(!body||(int32_t)read32(body+0x370)<=0)return 0;
 uint32_t q=read32(MAIN+0x1838d28);q=q?read32(q):0;
 if(!q||read32(q+0xe0)!=YAMA_QUEST_ID)return 0;
 unsigned(*query)(uint32_t,unsigned,unsigned)=(void*)(MAIN+0x3a5ed0);
 if(!query(q,1,1)&&!query(q,0,1))return 0;
 suspend(i,WHY_QUEST_END);return 1;
}
#endif
EXPORT void m1_destroying(uint32_t actor);
EXPORT void m1_retire_all(void){
 for(int n=0;n<CAPACITY;n++)if(runtime.instances[n].status){
  m1_destroying(runtime.instances[n].actor);
 }
}
/* 0 = Native, 1 = Block, 2 = Replace with (0, 0) */
EXPORT uint32_t m1_action_request(uint32_t actor,uint8_t group,uint8_t slot){
 Instance*i=find(actor);
 if(!i||byte(actor+0xb5f4)!=0x13||byte(actor+0xb5f5)!=3)return 0u;
 if(group==0u&&slot==0u)return 0u;
 if(group==0u&&slot==1u)return 2u;
 if(group==11u&&slot<=1u)return 0u;
 if(group==12u&&slot==255u)return 0u;
 if(group==13u)return 0u;
 return 1u;
}
EXPORT Runtime*m1_runtime(void){return &runtime;}
EXPORT uint32_t m1_runtime_size(void){return sizeof(runtime);}
EXPORT uint32_t m1_instance_size(void){return sizeof(Instance);}
EXPORT uint32_t m1_record_size(void){return sizeof(Record);}
EXPORT uint32_t m1_created(uint32_t actor){
 runtime.magic=0x314d4159;runtime.version=2;
 if(!actor)return 0;
 if(find(actor)){m1_destroying(actor);}
 for(int n=0;n<CAPACITY;n++)if(!runtime.instances[n].status){
  Instance*i=&runtime.instances[n];zero(i,sizeof(*i));i->actor=actor;
  runtime.generation++;if(!runtime.generation)runtime.generation++;
  i->generation=runtime.generation;i->status=CREATED;runtime.created++;
#ifdef YAMA_POSE82
  pose82_reset(i);
#endif
#ifdef M2_STORM
  storm_created(i);
#endif
#ifdef M2_REMAINING
  dust_created(i);mist_created(i);
#endif
#ifdef M1_LIVE_RECOVERY
  reaction_created(i);
#endif
#ifdef M2_NATURAL
  death_created(i);
#endif
  diag_created(i);record(i,1);return i->generation;
 }
 runtime.overflow++;return 0;
}
EXPORT void m1_destroying(uint32_t actor){
 Instance*i=find(actor);if(!i)return;
#ifdef YAMA_BACK90
 back90_detach(i);
#endif
#ifdef M2_REMAINING
 dust_detach(i);mist_detach(i);
#endif
#ifdef M2_STORM
 storm_detach(i);
#endif
#ifdef M1_DAMAGE_TRACE
 damage_destroying(i);
#endif
 /* Runs before the base destructor can change the vtable/free native caches. */
 if(i->binding.attached)entry_binding_detach(&i->binding,actor,i->generation);
#ifdef M1_LIVE_RECOVERY
 reaction_destroying(i);
#endif
 i->reason=WHY_DESTROYED;i->status=EMPTY;runtime.destroyed++;record(i,5);i->actor=0;
}
EXPORT int m1_seed(uint32_t actor,const Entry*s,const Pose*p){
 Instance*i=find(actor);
 if(!i||i->status!=CREATED||!s||!p||s->fault||s->halt||p->fault||
    s->phase!=0||s->minor!=20||(s->step!=0&&s->step!=1)||s->pending||s->redispatch||
    s->pc!=0x09d27648||!finite3(s->xyz)||!finite3(s->target))return 0;
 for(int c=0;c<2;c++){
  const Clock*t=&s->ch[c];
  const float*f=&t->pos;for(int k=0;k<9;k++)if(!finite(f[k]))return 0;
  if(t->slot<0||t->slot>3||t->oldslot<0||t->oldslot>3||t->mode < -1||t->mode>1||
     t->pos<0||t->pos>ends[t->slot]||t->pos!=(int)t->pos||t->speed!=2||
     t->end!=ends[t->slot]||t->loop!=(loops[t->slot]<0?0:loops[t->slot]))return 0;
  if(t->mode&&(t->remain<=0||t->oldpos<0||t->oldpos>ends[t->oldslot]||
     t->oldpos!=(int)t->oldpos||t->weight<0||t->weight>1||t->inc<=0||t->inc>1))return 0;
 }
 for(int b=0;b<2;b++)for(int j=0;j<48;j++){
  const Bone*x=&p->banks[b][j];
  for(int k=0;k<9;k++)if(!finite(x->q[k]))return 0;
  if(!finite3(x->p)||!finite3(x->scale))return 0;
 }
 /* Both source banks and both blend clocks are required, including a freeze
  * caused by switching from the cinematic animation before its blend ends. */
 i->entry=*s;
 /* The generated bootstrap contains the original Pose layout. */
 __builtin_memcpy(&i->pose,p,__builtin_offsetof(Pose,world_valid));
 i->pose.world_valid=0;i->entry.pose=&i->pose;i->status=SEEDED;record(i,2);return 1;
}
EXPORT void m1_observe(uint32_t actor){
 Instance*i=find(actor);if(!i||(i->status!=RUNNING&&i->status!=HANDOFF))return;
#ifdef M2_NATURAL
 if(death_scope(i)&&(!death_for(i)->fault))return;
 if(m1_quest_end(actor))return;
#endif
 uint32_t body=read32(actor+0x1428);
 if(!body||(int32_t)read32(body+0x370)<=0)return;
 if(byte(actor+0x73e0)==12&&byte(actor+0x73e1)==255){
  suspend(i,WHY_HOST_GATE);return;
 }
}
static void native_motion(uint32_t actor){
 typedef void(*Set)(uint32_t,uint32_t,uint32_t,uint32_t,float,float,float);
 ((Set)(MAIN+0x954640))(actor,0,1,0,0.f,0.f,1.f);
 if(read32(actor+0x4a4)==2){
  ((Set)(MAIN+0x954640))(actor,1,0xffff,0,0.f,0.f,1.f);
  ((void(*)(uint32_t))(MAIN+0xafeec))(actor);
 }
 ((void(*)(uint32_t))(MAIN+0x951168))(actor);
}
#ifdef M2_REMAINING
/* The lower successor also runs airborne-mode attacks (e.g.3/8), whose root
 * can briefly cross floor0. FU09AC684C deliberately leaves mode2 Y intact.
 * Its completed world result owns Y; GU's Daimyo floor clamp must not add a
 * second response. The existing recovery2/18 gate below is unchanged. */
static int ground_air_height(uint32_t actor){
 Instance*i=find(actor);if(!i||i->status!=HANDOFF||i->reason)return 0;
 M1Reaction*r=reaction_for(i);Entry*s=&i->entry;M2GroundAI*g=ground_ai_for(i);
 int successor_idle=!g->stage&&g->completed&&s->phase==3&&s->pending&&
    s->minor==0&&s->pc==0x09d27831&&r->major==2;
 if((!g->stage&&!successor_idle)||g->fault||(s->phase!=3&&g->stage!=8)||!r->ready||
    r->actor!=actor||r->generation!=i->generation||r->air.active||r->recovery.active||
    r->world_fault||r->resource_fault||r->mode!=2||s->fault||i->pose.fault||
    combat_for(i)->fault||remaining_for(i)->fault)return 0;
 uint32_t body=read32(actor+0x1428);if(!body||body!=i->body)return 0;
 if(!owner_ok(&i->binding,actor,i->generation)||
    byte(actor+0x73e0)||byte(actor+0x73e1)||byte(actor+0x73e5)||
    byte(actor+0x1053)!=YAMA_TOWER_CARRIER||byte(actor+0x1054)!=7||(byte(actor+0xba44)&2)||
    (int32_t)read32(body+0x370)<=0||*(uint16_t*)(uintptr_t)(body+0x3ae)||
    byte(body+0x1ba)!=1||byte(body+0x5bc)||byte(body+0x5c8e)||byte(body+0x5cd5)||
    byte(body+0x5cd7)||byte(body+0x944)||read32(body+0x92c))return 0;
 uint8_t*f=(uint8_t*)r->recovery.scratch;
 float y=*(float*)(uintptr_t)(body+0x44),floor=*(float*)(uintptr_t)(body+0x5b4);
 if(f[0x280]!=2||f[0x298]!=r->major||f[0x299]!=s->minor||f[0x790]!=s->phase||
    fuf(f,0x204)!=s->xyz[1]||fuf(f,0x2cc)!=0.f)return 0;
 return floor==0.f&&finite(y)&&y<0.f&&y==i->requested[1]&&y==s->xyz[1];
}
#endif
/* Only the FU2/18 negative root excursion owns this floor operation. The
 * original GU function remains responsible for all other actors/states and
 * nonnegative positions. No sticky body flags or constant height correction.
 * Its normal floor0/mode1 clamp otherwise feeds +181 back into source motion.
 */
EXPORT int m1_preserve_recovery_height(uint32_t actor){
#ifdef M2_REMAINING
 if(ground_air_height(actor))return 1;
#endif
#ifdef M1_LIVE_RECOVERY
 Instance*i=find(actor);if(!i||i->status!=HANDOFF||i->reason)return 0;
 M1Reaction*r=reaction_for(i);Entry*s=&i->entry;
 if(!r->ready||r->actor!=actor||r->generation!=i->generation||!r->recovery.active||
    r->air.active||r->world_fault||r->resource_fault||r->recovery.fault||
    r->recovery.world_ticks!=r->recovery.ticks||!r->recovery.ticks||
    r->major!=2||r->mode!=2||s->phase!=2||s->minor!=18||s->fault||i->pose.fault)return 0;
 uint32_t body=read32(actor+0x1428);if(!body||body!=i->body)return 0;
 if(!owner_ok(&i->binding,actor,i->generation)||
    byte(actor+0x73e0)||byte(actor+0x73e1)||byte(actor+0x73e5)||
    byte(actor+0x1053)!=YAMA_TOWER_CARRIER||byte(actor+0x1054)!=7||(byte(actor+0xba44)&2)||
    (int32_t)read32(body+0x370)<=0||*(uint16_t*)(uintptr_t)(body+0x3ae)||
    byte(body+0x1ba)!=1||byte(body+0x5bc)||byte(body+0x5c8e)||byte(body+0x5cd5)||
    byte(body+0x5cd7)||byte(body+0x944)||read32(body+0x92c))return 0;
 float y=*(float*)(uintptr_t)(body+0x44),floor=*(float*)(uintptr_t)(body+0x5b4);
 const uint8_t*f=(const uint8_t*)r->recovery.scratch;
 if(f[0x298]!=2||f[0x299]!=18||f[0x280]!=2||fuf((uint8_t*)f,0x2cc)!=0.f)return 0;
 return floor==0.f&&finite(y)&&y<0.f&&y==i->requested[1]&&y==s->xyz[1];
#else
 (void)actor;return 0;
#endif
}
EXPORT int m1_dispatch(uint32_t actor,uint32_t native_transition){
#ifdef M2_BUGS
 if(bugs_life_dispatch(actor,native_transition))return 1;
#endif
 Instance*i=find(actor);if(!i)return 0;
#ifdef M1_BOOTSTRAP
 /* Private Tower profile only, em019_03 in Tower area 7. CommonLarge spawns
  * may initially sit in cat 13; exit via universal endAction (0x75224 -> 0:0). */
 if(i->status==CREATED&&byte(actor+0x1053)==YAMA_TOWER_CARRIER&&byte(actor+0x1054)==7&&
    byte(actor+0xb5f4)==0x13&&byte(actor+0xb5f5)==3&&!byte(actor+0xb5f7)){
  if(byte(actor+0x73e0)==13){
   ((void(*)(uint32_t))(MAIN+0x75224))(actor);
   return 0;
  }
  if(!native_transition&&!byte(actor+0x73e5)&&!byte(actor+0x73e0)&&!byte(actor+0x73e1)&&
     read32(actor+0xf0)&&read32(actor+0x490)==48&&read32(actor+0x5e0)&&
     read32(actor+0xf04)&&read32(read32(actor+0xf04)+0x64))
   m1_seed(actor,(const Entry*)bootstrap_entry,(const Pose*)bootstrap_pose);
 }
#endif
#ifdef M2_NATURAL
 if(death_scope(i)){
  if(byte(actor+0x73e0)==11)return m1_death_dispatch(actor);
  if(death_prepare(i))return 0;
 }
#endif
 if(i->status<SEEDED||i->status==SUSPENDED)return 0;
#ifdef M2_NATURAL
 if(m1_quest_end(actor))return 0;
#endif
 m1_observe(actor);if(i->status==SUSPENDED)return 0;
 /* Transient native transition or host action while alive: defer without permanently
  * suspending the living instance so it resumes once neutral 0:0 returns. */
 if(native_transition){
  return 0;
 }
 float delta=*(float*)(uintptr_t)(actor+0x1c);
 if(!finite(delta)||delta<0){suspend(i,WHY_TIME);return 0;}
 i->delta=delta;
 /* A finite startup/frame hitch is not an invalid clock. Hold FU time for
  * this dispatch while still binding/submitting the pose and checking native
  * lifecycle below. The next ordinary delta resumes the same source state;
  * do not rewrite EN_DT, accumulate a burst, or restart the encounter. */
 if(delta>8.f)delta=0.f;
 uint32_t body=read32(actor+0x1428);i->dispatches++;
 if(!body){suspend(i,WHY_BODY);return 0;}
 /* Never renew the neutral host watchdog or submit another FU pose while
  * native damage/death or an area transition needs ownership. */
 if((int32_t)read32(body+0x370)<=0){suspend(i,WHY_DEAD);return 0;}
 if(*(uint16_t*)(uintptr_t)(body+0x3ae)){return 0;}
 if(byte(actor+0x1053)!=YAMA_TOWER_CARRIER||byte(actor+0x1054)!=7||(byte(actor+0xba44)&2)){
  return 0;
 }
 if((i->status==RUNNING||i->status==HANDOFF)&&
    (byte(actor+0x73e5)||byte(actor+0x73e0)!=i->major||byte(actor+0x73e1)!=i->minor)){
  if(byte(actor+0x73e0)!=11&&byte(actor+0x73e0)!=12)
   ((void(*)(uint32_t))(MAIN+0x75224))(actor);
  return 0;
 }
 if(i->status==SEEDED){
  /* This implementation has only validated the neutral host entry. Other
   * states must remain native; never erase reaction/death/initialization flags. */
  if(byte(actor+0x73e5)||byte(actor+0x73e0)||byte(actor+0x73e1))return 0;
  i->major=byte(actor+0x73e0);i->minor=byte(actor+0x73e1);i->body=body;
#ifdef M1_LIVE_RECOVERY
  if(!reaction_bind(i)){suspend(i,WHY_BINDING);return 0;}
#endif
  native_motion(actor);
  if(!entry_binding_attach(&i->binding,actor,i->generation)){suspend(i,WHY_BINDING);return 0;}
  i->status=RUNNING;
#ifdef YAMA_POSE82
  pose82_capture(i);
#endif
  diag_armed(i);
 }else{
  if(body!=i->body){suspend(i,WHY_BODY);return 0;}
  float*v=(float*)(uintptr_t)(body+0x40);
  if(!finite3(v)){suspend(i,WHY_BODY);return 0;}
  for(int k=0;k<3;k++){
   i->observed[k]=v[k];i->correction[k]=v[k]-i->requested[k];
   i->entry.xyz[k]=v[k]+(k==0?10110.f:(k==2?9809.f:0.f));
  }i->feedbacks++;
 }
#ifdef YAMA_TRANQ92_TEST
 /* Supply the diagnostic pouch during entry as well as combat. Keep the
  * existing owner, hunter-state and once-per-generation guards. */
 m94_grant_test_supplies(actor);
#endif
 uint32_t manager=read32(MAIN+0x2126f48),hunter=manager?read32(manager+0x58):0;
 int present=hunter&&byte(hunter+0x1054)==7;
#ifdef M2_BUGS
 bugs_poll(i);
#endif
#ifdef M2_STORM
 storm_poll(i);
#endif
#ifdef M2_REMAINING
 dust_poll(i);mist_poll(i);
#endif
 /* EN_DT is GU's native unit delta. Keep FU's integer-clock algorithm intact
  * and accumulate fractions instead of speeding it up with display FPS. */
 if(i->status==RUNNING){
  i->tick_credit+=yama_source_delta(delta);
  while(i->tick_credit>=1.f&&!i->entry.halt&&!i->entry.fault){
   i->tick_credit-=1.f;
#ifdef YAMA_POSE82
   pose82_capture(i);
#endif
#ifdef M2_NATURAL
   shake74_tick(i);
#endif
#ifdef M2_SENSING
   sensing_source_tick(i,reaction_for(i));
#endif
   entry_tick(&i->entry,present);
#ifdef M2_NATURAL
   sound74_tick(i);
#endif
#ifdef M2_STORM
   storm_source_tick(i);
#endif
#ifdef M2_REMAINING
   dust_source_tick(i);mist_source_tick(i);
#endif
  }
 }
#ifdef M1_LIVE_RECOVERY
 else if(i->status==HANDOFF){
  i->tick_credit+=yama_source_delta(delta);
  while(i->tick_credit>=1.f&&!i->entry.fault){
   i->tick_credit-=1.f;
#ifdef YAMA_POSE82
   pose82_capture(i);
#endif
#ifdef M2_NATURAL
   shake74_tick(i);
#endif
   if(!reaction_tick(i,present)){suspend(i,WHY_SOURCE);return 0;}
#ifdef M2_NATURAL
   sound74_tick(i);
#endif
#ifdef M2_STORM
   storm_source_tick(i);
#endif
#ifdef M2_REMAINING
   dust_source_tick(i);mist_source_tick(i);
#endif
  }
 }
#endif
 if(i->entry.fault||i->pose.fault||!finite3(i->entry.xyz)){suspend(i,WHY_SOURCE);return 0;}
 entry_pose_compose(&i->entry);
#ifdef YAMA_POSE82
 if(!pose82_submit(i)){suspend(i,WHY_BINDING);return 0;}
#else
 if(!entry_binding_write(&i->binding,&i->entry,actor,i->generation)){suspend(i,WHY_BINDING);return 0;}
#endif
 ((void(*)(uint32_t))(MAIN+0x7bdd4))(actor);
 if(byte(body+0x1ba)!=1)((void(*)(uint32_t,uint32_t))(MAIN+0xbc8b0))(actor,1);
 for(int k=0;k<3;k++){
  float v=i->entry.xyz[k]-(k==0?10110.f:(k==2?9809.f:0.f));
  i->requested[k]=v;*(float*)(uintptr_t)(actor+0x40+k*4)=v;*(float*)(uintptr_t)(body+0x40+k*4)=v;
 }
 *(uint32_t*)(uintptr_t)(body+0x54)=i->entry.yaw;
#ifdef M2_COMBAT
 if(!combat_commit(i)){suspend(i,WHY_SOURCE);return 0;}
#endif
 uint32_t was_handoff=i->status==HANDOFF;
 if(i->entry.halt){i->status=HANDOFF;diag_handoff(i);}
 /* AD7B4 counts unchanged native actions, not our FU clips. Its timeout
  * invokes 75224 and the old map's recovery point before the next dispatch.
  * Renew only after a successful owned update, in neutral 0/0; no change to
  * FU clocks, timeout thresholds, native recovery code or HP. */
 if(!byte(actor+0x73e0)&&!byte(actor+0x73e1)&&!byte(actor+0x73e5)&&
    !(byte(actor+0xba44)&2)&&(int32_t)read32(body+0x370)>0&&
    !*(uint16_t*)(uintptr_t)(body+0x3ae)&&owner_ok(&i->binding,actor,i->generation))
  *(float*)(uintptr_t)(actor+0x13f8)=0.f;
 /* HANDOFF retains damage admission and native interruption observation.
  * The reaction caller may run bounded phase2 positioning, then pause before
  * awareness/target selection at F8; it never restarts entry initialization. */
 if(!was_handoff||i->dispatches%120==0)record(i,i->status==HANDOFF?6:3);
 return 1;
}

#ifdef M2_NATURAL
#include "yama_hit_history74.c"
#include "yama_guard75.c"
#include "yama_heading75.c"
#include "yama_hunter_recovery77.c"
#include "yama_hunter_recovery80.c"
#endif
#ifdef YAMA_BACK90
#include "yama_back90.c"
#include "yama_bomb91.c"

#endif
