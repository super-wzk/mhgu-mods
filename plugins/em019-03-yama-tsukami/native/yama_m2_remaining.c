/* Opt-in development adapter for FU3/2,7,8 and Tower rotation3/15. The original remaining-player owns
 * local control/profile/animation. Outer events precede source-world response.
 * Presentation requests are retained for the renderer provider; until that
 * provider is connected, this feature is NOT a release candidate. */
#define YAMA_REMAINING_EXTERNAL_CORE 1
#include "yama_fu_remaining_player.c"
#define ye_f yo_f
#include "yama_fu_attack_events.c"
#undef ye_f
typedef struct {
 YamaRemainingPlayer player;
 YamaOuterOutput outer;
 uint32_t actor,generation,active,cycles,ticks,events,fault,visual_pending;
 float blast_xyz[3];
 YamaOuterEvent presentation[3];
} M2Remaining;
static M2Remaining remaining_states[CAPACITY];
/* Side storage preserves the published M2Remaining ABI. Source attack c2
 * captures owner+324; replaying clip47 retains it, switching to48 ends it. */
static uint32_t remaining_attack_resource[CAPACITY][2];
static uint32_t remaining_shakes[CAPACITY];
/* Explicit presentation boundary: these source dust requests are recorded,
 * not substituted with unrelated GU effects. Renderer remains pending. */
static uint32_t remaining_attached_requests[CAPACITY][2];
EXPORT const uint32_t*m2_ground_dust_requests(void){return &remaining_attached_requests[0][0];}
EXPORT const uint32_t*m2_remaining_shakes(void){return remaining_shakes;}
static M2Remaining*remaining_for(Instance*i){return &remaining_states[i-runtime.instances];}
EXPORT const M2Remaining*m2_remaining(void){return remaining_states;}
EXPORT unsigned m2_remaining_size(void){return sizeof(M2Remaining);}
static void remaining_created(Instance*i){
 remaining_shakes[i-runtime.instances]=0;remaining_attached_requests[i-runtime.instances][0]=remaining_attached_requests[i-runtime.instances][1]=0;
 M2Remaining*c=remaining_for(i);zero(c,sizeof(*c));c->actor=i->actor;c->generation=i->generation;
 remaining_attack_resource[i-runtime.instances][0]=remaining_attack_resource[i-runtime.instances][1]=0;
}
static void remaining_cancel(Instance*i){
 M2Remaining*c=remaining_for(i);remaining_player_cancel(&c->player);c->active=0;c->visual_pending=0;
 remaining_attack_resource[i-runtime.instances][0]=remaining_attack_resource[i-runtime.instances][1]=0;mist_cancel(i);
}
static int remaining_bone(void*context,const uint8_t*f,unsigned bone,float*p){
 Instance*i=context;M2Combat*b=combat_for(i);(void)f;
 if(!b->player.cache_valid||bone>=48)return 0;
 for(unsigned k=0;k<3;k++)p[k]=b->player.nodes[bone][k];return 1;
}
static int remaining_consume(void*context,uint8_t*f,const YamaOuterEvent*e){
 Instance*i=context;M2Remaining*c=remaining_for(i);M2Combat*b=combat_for(i);
 unsigned id,slot;
 switch(e->kind){
 case YE_ATTACK:
  if(e->id!=10&&e->id!=11&&e->id!=19&&e->id!=21&&e->id!=22)return 0;
  id=e->id;slot=(id==19||id==21)?1:0;break;
 case YE_ATTACHED_EFFECT:
  if(e->id!=11&&e->id!=19)return 0;
  remaining_attached_requests[i-runtime.instances][e->id==19]++;
  {float xyz[3];for(unsigned k=0;k<3;k++)xyz[k]=fuf(f,0x200+4*k);return dust_event(i,e->id,e->scale,xyz);}
 case YE_GENERIC_ATTACK:
  if(e->id!=11)return 0;id=111;slot=1;
  for(unsigned k=0;k<3;k++)c->blast_xyz[k]=e->xyz[k];break;
 case YE_POSITION_EFFECT:case YE_EFFECT_OBJECT:
  if(c->visual_pending>=3)return 0;
  c->presentation[c->visual_pending++]=*e;
  return mist_event(i,e->kind,e->id,e->scale,e->xyz);
 case YE_AUXILIARY:{
  /*09D20D78 only smooths the auxiliary model color. Preserve this source
   * state even though the GU auxiliary-material transport is separate. */
  if(f[0x7d5])return 1;
  const float colors[3]={0.1f,0.5f,1.f};unsigned v=f[0x7d4];if(v>=3)return 0;
  for(unsigned k=0;k<3;k++){
   float old=fuf(f,0x7c0+4*k);wf(f,0x7c0+4*k,old+(colors[v]-old)/85.f);
  }return 1;
 }
 default:return 0;
 }
 if(combat_profile(id)<0||(b->pending[slot]&&b->age[slot]<=combat_window(b->pending[slot])))return 0;
 if(e->kind==YE_ATTACK)remaining_attack_resource[i-runtime.instances][slot]=*(const uint16_t*)(f+0x324);
 b->pending[slot]=id;b->age[slot]=0;b->last_id=id;b->events++;c->events++;return 1;
}
/* Local factory09B65908 executes before whole/outer/world. Rotation requests
 * attack1 here; it is not an animation52 outer event and must not be replayed. */
static int remaining_local(void*context,Entry*s,uint8_t*f,const YamaRemainingEvent*e){
 Instance*i=context;M2Remaining*c=remaining_for(i);M2Combat*b=combat_for(i);
 (void)s;
 if(e->kind==YR_SERVICE_8813024){
  if(e->a!=2||e->b!=2||e->c)return 0;
  /* FU request captures owner root, type2, distance profile0. */
  if(b->hunter_scene==197){
#ifdef M2_NATURAL
   shake74_request(i);
#else
   ((void(*)(uint32_t,int32_t,uint32_t,uint32_t))(MAIN+0xc24d8))(i->actor,-1,2,0);
#endif
   remaining_shakes[i-runtime.instances]++;
  }return 1;
 }
 if(e->kind!=YR_YAMA_ATTACK||e->a!=1||e->b||e->c)return 0;
 if(combat_profile(1)<0||(b->pending[0]&&b->age[0]<=combat_window(b->pending[0])))return 0;
 remaining_attack_resource[i-runtime.instances][0]=*(const uint16_t*)(f+0x324);
 b->pending[0]=1;b->age[0]=0;b->last_id=1;b->events++;c->events++;return 1;
}
static int remaining_tick(Instance*i,M1Reaction*r,M2Combat*b,const float*h){
 M2Remaining*c=remaining_for(i);Entry*s=&i->entry;uint8_t*f=(uint8_t*)r->recovery.scratch;
 if(c->fault)return -1;
 if(!c->active){
  unsigned requested=combat_selection(b->player.completed);
  if((requested!=2&&requested!=7&&requested!=8&&requested!=9&&requested!=15)||b->player.stage!=2||!s->pending)return 0;
  if(!bugs_request(s,f)){c->fault=1;return -1;}
  f[0x299]=(uint8_t)requested;
  if(!remaining_player_init(s,&c->player,f)){c->fault=2;return -1;}
  c->active=1;c->visual_pending=0;b->player.stage=6;
 }
 if(c->active==1&&c->player.base.returned&&f[0x298]==0){
  if(!remaining_player_rise(s,&c->player)){c->fault=7;return -1;}
  c->active=2;
 }
 for(unsigned k=0;k<3;k++)wf(f,0x200+4*k,s->xyz[k]);w32(f,0x1f4,s->yaw);
 if(!yama_sweep_previous(f)){c->fault=3;return -1;}
 YamaAttackIO contacts={b->hunter_scene,&b->player,battle_node,battle_ground};
 YamaRemainingIO local={i,&contacts,remaining_local};
 if(!remaining_player_tick(s,&c->player,&local)){c->fault=4;return -1;}
 for(unsigned j=0;j<c->player.base.effect_count;j++){
  YamaAttackContactEffect*e=&c->player.base.effects[j];
  if(!dust_event(i,e->kind,e->scale,e->xyz)){c->fault=8;return -1;}
 }
 uint32_t previous[4];for(unsigned k=0;k<4;k++)previous[k]=fu32(f,0x210+4*k);
 for(unsigned k=0;k<512;k++)((uint32_t*)f)[k]=c->player.base.scratch[k];
 for(unsigned k=0;k<4;k++)w32(f,0x210+4*k,previous[k]);
 YamaOuterIO outer={b->hunter_scene,i,remaining_bone,remaining_consume};
 if(!yama_outer_events(f,&outer,&c->outer)){c->fault=5;return -1;}
 sp_to_pose(s,f);
 if(!battle_world(s,f,h?197:127)){c->fault=6;return -1;}
 for(unsigned k=0;k<512;k++)c->player.base.scratch[k]=((uint32_t*)f)[k];
 /* Original09D25D64 refreshes duration while09D25D68..84 checks the
  * captured resource. Expire in the same source pass as a resource switch,
  * before native collision commit; no new hit identity on clip47 replay. */
 for(unsigned k=0;k<2;k++){
  unsigned id=b->pending[k];
  if((id==1||id==10||id==11||id==19||id==21||id==22)&&
     *(const uint16_t*)(f+0x324)!=remaining_attack_resource[i-runtime.instances][k]){
   b->pending[k]=0;remaining_attack_resource[i-runtime.instances][k]=0;
  }
 }
 r->major=f[0x298];r->mode=f[0x280];r->recoil=f[0x7ce];r->variant=f[0x7d4];
 c->ticks++;b->ticks++;
 if(c->player.base.returned&&(f[0x298]==2||s->phase==3)){
  c->cycles++;c->active=0;
  if(s->phase==3){battle_cache(s,&b->player);return 1;}
  b->player.completed++;b->player.stage=0;
  s->pc=0x09d27648;s->level=0;s->root_index=1;s->return_pc=0;s->halt=1;f[0x6db]=0;
  combat_test_rest[i-runtime.instances]=M2_TEST_REST_TICKS;
 }
 battle_cache(s,&b->player);return 1;
}
