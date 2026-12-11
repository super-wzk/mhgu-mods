/* Opt-in presentation only. Source event -> per-source-tick pose -> scene;
 * resources and native callbacks never alter damage or combat decisions.
 * RNG is an explicitly private diagnostic stream with the FU recurrence and
 * float mapping, NOT the original shared task RNG sequence or GU AI RNG.
 */
#define YSR_MAIN MAIN
#include "yama_gu_storm_runtime.c"
#define YAMA_STORM_BONE_EXTERNAL_MATH 1
#include "yama_fu_storm_bone.c"
typedef struct {
 uint32_t actor,generation,ready,fault,events,missed,ticks,pending,cancels,seed_u,seed_f,animation;
 float bone[16];
} M2Storm;
static M2Storm m2_storms[CAPACITY];
EXPORT const M2Storm*m2_storm_state(void){return m2_storms;}
EXPORT uint32_t m2_storm_size(void){return sizeof(M2Storm);}
static M2Storm*storm_for(Instance*i){return &m2_storms[i-runtime.instances];}
static void storm_created(Instance*i){
 *storm_for(i)=(M2Storm){.actor=i->actor,.generation=i->generation,.seed_u=0x5321,.seed_f=1};
}
static uint32_t storm_random_step(uint32_t*s){
 uint32_t v=*s&65535u;if(!v)v=1;*s=(v*176u)%65363u;return *s;
}
static uint32_t storm_random_u(void*p){return storm_random_step(&((M2Storm*)p)->seed_u);}
static float storm_random_f(void*p){return ysp_mul((float)(storm_random_step(&((M2Storm*)p)->seed_f)&1023u),ysp_bits(0x3a83126f));}
static void storm_cancel(Instance*i){
 M2Storm*c=storm_for(i);c->pending=0;c->cancels++;
 yama_storm_runtime_cancel(i->actor,i->generation);
}
static void storm_detach(Instance*i){
 storm_cancel(i);yama_storm_runtime_detach(i->actor,i->generation);storm_for(i)->ready=0;
}
static void storm_poll(Instance*i){
 M2Storm*c=storm_for(i);if(c->fault||c->ready)return;
 int ready=yama_storm_runtime_poll();
 if(ready<0){c->fault=1;yama_storm_runtime_retired_complete();return;}
 if(!ready)return;
 if(!yama_storm_runtime_open(i->actor,i->generation)||!yama_storm_runtime_billboard(i->actor,i->generation)){
  c->fault=2;storm_detach(i);return;
 }
 c->ready=1;
}
static void storm_event(Instance*i){
 M2Storm*c=storm_for(i);c->events++;
 if(!c->ready||c->fault){c->missed++;return;}
 c->pending++;
}
static void storm_source_tick(Instance*i){
 M2Storm*c=storm_for(i);if(!c->ready||c->fault)return;
 YamaStormSystem*system=yst_find(i->actor,i->generation);
 if(!system){c->fault=3;return;}
 if(!c->pending&&system->scene.head==YSS_NONE)return;
 Entry*s=&i->entry;
 if(s->fault||i->pose.fault||!finite3(s->xyz)){c->fault=4;storm_cancel(i);return;}
 int slot=s->ch[0].slot;
 if(slot<0||(unsigned)slot>=sizeof(recovery_slots)/sizeof(recovery_slots[0])){c->fault=5;storm_cancel(i);return;}
 /* Compose now, inside the catch-up loop. Final GU pose submission remains
  * outside it, so this neither advances animation nor writes native tracks. */
 entry_pose_compose(s);
 YamaStormSceneInput in={.animation=1000u+recovery_slots[slot],.yaw=(int32_t)s->yaw,
  .random_context=c,.random_u=storm_random_u,.random_f=storm_random_f};
 if(!yama_storm_bone_world((const float*)&i->pose.world[2],s->xyz,s->yaw,in.bone_matrix)){
  c->fault=6;storm_cancel(i);return;
 }
 for(unsigned k=0;k<3;k++)in.bone[k]=in.bone_matrix[12+k];
 for(unsigned k=0;k<16;k++){in.camera[k]=k%5==0?1.f:0.f;c->bone[k]=in.bone_matrix[k];}
 while(c->pending){
  c->pending--;if(!yama_storm_runtime_spawn(i->actor,i->generation)){c->fault=7;storm_cancel(i);return;}
 }
 if(!yama_storm_runtime_tick(i->actor,i->generation,&in)){c->fault=8;storm_cancel(i);return;}
 c->ticks++;c->animation=in.animation;
}
