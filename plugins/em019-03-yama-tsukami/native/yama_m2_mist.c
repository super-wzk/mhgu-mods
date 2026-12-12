/* FU3/8 presentation provider. Uses the accepted native model transport and
 * two private, independently registered PEL banks. No combat writes here. */
#define YAMA_MIST_EXTERNAL_MATH 1
#include "yama_fu_mist_scene.c"
typedef struct {
 uint32_t actor,generation,ready,fault,events,missed,ticks,closing,seed_u,seed_f;
 YamaMistScene scene;uint32_t tokens[13],stopping[13];
} M2Mist;
static M2Mist m2_mists[CAPACITY];
EXPORT const M2Mist*m2_mist_state(void){return m2_mists;}
EXPORT unsigned m2_mist_size(void){return sizeof(M2Mist);}
static M2Mist*mist_for(Instance*i){return &m2_mists[i-runtime.instances];}
static uint32_t mist_random_u(void*p){return storm_random_step(&((M2Mist*)p)->seed_u);}
static float mist_random_f(void*p){return ysp_mul((float)(storm_random_step(&((M2Mist*)p)->seed_f)&1023u),ysp_bits(0x3a83126f));}
static void mist_created(Instance*i){*mist_for(i)=(M2Mist){.actor=i->actor,.generation=i->generation,.seed_u=0x5321,.seed_f=1};}
static void mist_cancel(Instance*i){
 M2Mist*c=mist_for(i);yama_mist_scene_cancel(&c->scene);
 for(unsigned k=0;k<13;k++)if(c->tokens[k]&&!c->stopping[k]){
  yama_storm_native_stop(c->tokens[k]);c->stopping[k]=1;
 }
}
static void mist_detach(Instance*i){mist_for(i)->closing=1;mist_cancel(i);}
static void mist_poll(Instance*i){
 M2Mist*c=mist_for(i);if(c->ready||c->fault||c->closing)return;
 c->ready=yama_fx_ready(2)&&yama_fx_ready(3);
}
static int mist_event(Instance*i,unsigned kind,unsigned id,float scale,const float*xyz){
 M2Mist*c=mist_for(i);c->events++;
 if(!c->ready||c->fault||c->closing){c->missed++;return 1;}
 YamaMistInput in={0,c,mist_random_u,mist_random_f};
 int ok=kind==4?yama_mist_scene_position(&c->scene,id,scale,xyz,&in):yama_mist_scene_object(&c->scene);
 if(!ok){c->fault=2;mist_cancel(i);}return 1;
}
static void mist_source_tick(Instance*i){
 M2Mist*c=mist_for(i);if(!c->ready||c->fault||c->closing)return;
 if(c->scene.active){
  entry_pose_compose(&i->entry);float bone[16];
  if(!yama_storm_bone_world((const float*)&i->pose.world[2],i->entry.xyz,i->entry.yaw,bone)){c->fault=3;mist_cancel(i);return;}
  YamaMistInput in={bone,c,mist_random_u,mist_random_f};
  if(!yama_mist_scene_tick(&c->scene,&in)){c->fault=4;mist_cancel(i);return;}c->ticks++;
 }
 for(unsigned k=0;k<13;k++){
  YamaMistParticle*p=&c->scene.particles[k];uint32_t token=c->tokens[k];
  if(token&&(!p->active||!p->visible||c->stopping[k])){
   if(!c->stopping[k]){c->stopping[k]=1;yama_storm_native_stop(token);}
   if(!ysr_token(token)){c->tokens[k]=c->stopping[k]=0;token=0;}
  }
  if(!p->active||!p->visible||c->stopping[k])continue;
  if(!token){
   token=ysr_latest_token+1;unsigned bank=k<7?0:1,kind=k==0?0:1;
   if(!token||!yama_storm_native_create(i->actor,i->generation,token,kind,2+bank)){c->fault=5;mist_cancel(i);return;}
   c->tokens[k]=token;
  }
  float matrix[16];for(unsigned j=0;j<16;j++)matrix[j]=p->matrix[j];matrix[12]-=10110.f;matrix[14]-=9809.f;
  int ok=k?yama_storm_render_publish_billboard(token,i->generation,matrix,p->color):yama_storm_render_publish(token,i->generation,matrix,p->color);
  if(!ok){c->fault=6;mist_cancel(i);return;}
 }
}
