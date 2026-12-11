/* Fixed-first-move diagnostic sequencer, not natural FU selection probabilities.
 * Invoked after existing phase2 positioning stops before09d276f8. Preserves
 * source2/2 turn, accepted3/3, actual animation finish and source world suffix.
 * External caller owns target acquisition, native attack slots and reactions.
 * Ordinary attacks can later share this execution layer; do not filter RNG
 * results from the original complete selection tables to reach this move.
 */
#ifndef YAMA_BATTLE_EXTERNAL_TYPES
#include "yama_fu_recovery_player.c"
#define YAMA_PLAYERS_COMBINED 1
#include "yama_fu_attack_player.c"
#include "yama_m1_world_provider.c"
#include "yama_fu_hunter_floor.c"
#endif
typedef struct {
 YamaAttackPlayer attack;
 uint32_t stage,turns,completed,wait_reason,fault,cache_valid;
 float nodes[48][3];
} YamaBattlePlayer;
enum { YAMA_BATTLE_WAIT_NONE,YAMA_BATTLE_WAIT_OFFSCENE,YAMA_BATTLE_WAIT_NO_FLOOR,
       YAMA_BATTLE_WAIT_LOWER,YAMA_BATTLE_WAIT_PHASE };
static void battle_cache(Entry*s,YamaBattlePlayer*b){
 entry_pose_compose(s);float angle=(s->yaw&65535)*0.00009587380255199969f;
 float ss=sn(angle),cc=cs(angle);
 for(unsigned j=0;j<48;j++){
  const Bone*w=&s->pose->world[j];
  b->nodes[j][0]=s->xyz[0]+cc*w->p[0]+ss*w->p[2];
  b->nodes[j][1]=s->xyz[1]+w->p[1];
  b->nodes[j][2]=s->xyz[2]-ss*w->p[0]+cc*w->p[2];
 }
 b->cache_valid=1;
}
static int battle_node(void*context,const Entry*s,unsigned bone,float*p){
 (void)s;YamaBattlePlayer*b=context;if(!b->cache_valid||bone>=48)return 0;
 for(unsigned k=0;k<3;k++)p[k]=b->nodes[bone][k];return 1;
}
static int battle_ground(void*context,const float*p,float*h){
 (void)context;return yama_contact_ground(p,h);
}
__attribute__((visibility("default"))) unsigned battle_player_size(void){return sizeof(YamaBattlePlayer);}
__attribute__((visibility("default"))) void battle_player_cancel(YamaBattlePlayer*b){
 if(!b)return;attack_player_cancel(&b->attack);b->stage=0;b->cache_valid=0;b->wait_reason=0;
}
static int battle_world(Entry*s,uint8_t*f,unsigned scene){
 for(unsigned k=0;k<3;k++)wf(f,0x200+4*k,s->xyz[k]);
 w32(f,0x1f4,s->yaw);f[0x299]=s->minor;f[0x1d5]=s->step;f[0x790]=s->phase;
 YamaSweepQuery q;YamaSweepResult result;YamaGroundResult ground;
 if(!yama_sweep_prepare(f,scene,0,&q)||!m1_sweep_query(&q,&result)||
    !yama_sweep_apply(f,&q,&result)||!m1_ground_query(f,scene,&ground)||
    !yama_world_after_ground(f,&ground))return 0;
 for(unsigned k=0;k<3;k++)s->xyz[k]=fuf(f,0x200+4*k);return 1;
}
/* Return0 = no ownership/no tick: caller runs existing positioning/idle.
 * Return1 = one source tick completed. Return-1 = latched fault, hand off.
 * hunter_xyz is FU space; null means no validated single-player target.
 * rng is the explicit diagnostic seed, never advertised as retail global RNG.
 * private_world stores original actor metadata shared with reaction owner.
 */
__attribute__((visibility("default"))) int battle_player_tick_pair(
 Entry*s,YamaBattlePlayer*b,uint8_t*private_world,const float*hunter_xyz,
 unsigned hunter_scene,unsigned rng,unsigned requested_minor){
 if(!s||!b||!private_world||((uintptr_t)private_world&3)||!s->pose||s->fault||s->pose->fault||b->fault)return -1;
 if(!ya_slot(requested_minor))return -1;
 uint8_t*f=private_world;
 for(unsigned k=0;k<3;k++)if(fuf(f,0x220+4*k)!=1.f){b->fault=7;return -1;}
 if((fu32(f,0x1f0)&65535)||(fu32(f,0x1f8)&65535)){b->fault=8;return -1;}
 if(!b->stage){
  if(s->phase!=2){b->wait_reason=YAMA_BATTLE_WAIT_PHASE;return 0;}
  if(s->halt!=2||!s->pending||s->minor!=0||s->pc!=0x09d276f8)return 0;
  if(hunter_scene!=197||!hunter_xyz){b->wait_reason=YAMA_BATTLE_WAIT_OFFSCENE;return 0;}
  YamaHunterFloor floor;
  if(!yama_hunter_floor(hunter_xyz,&floor)){b->wait_reason=YAMA_BATTLE_WAIT_NO_FLOOR;return 0;}
  if(((floor.flags>>16)&255)!=2){b->wait_reason=YAMA_BATTLE_WAIT_LOWER;return 0;}
  battle_cache(s,b);
  for(unsigned k=0;k<3;k++)s->target[k]=hunter_xyz[k];
  s->pending=0;s->halt=0;action(s,2);b->stage=2;b->turns++;b->wait_reason=0;
 }
 if(!b->cache_valid)battle_cache(s,b);
 for(unsigned k=0;k<3;k++)wf(f,0x200+4*k,s->xyz[k]);w32(f,0x1f4,s->yaw);
 if(!yama_sweep_previous(f)){b->fault=1;return -1;}
 if(b->stage==2){
  if(s->pending){
   /* Consume the completed source turn at the diagnostic selection point.
    * Actual3/3 admission/initializer is translated from09d1ac28/09d1aa20. */
   f[0x298]=2;f[0x299]=0;f[0x280]=2;f[0x790]=2;
   *(int16_t*)(f+0x32c)=(int16_t)s->starts[0];*(int16_t*)(f+0x334)=(int16_t)s->blends[0];
   if(!attack_player_request_pair(f,0,rng,requested_minor)){b->fault=2;return -1;}
   f[0x4b5]=0;s->pending=0;
   if(!attack_player_init(s,&b->attack,f)){b->fault=3;return -1;}
   b->stage=3;
  }else{
   if(s->minor!=2){b->fault=4;return -1;}
   dispatch(s,hunter_scene==197);if(s->redispatch){dispatch(s,hunter_scene==197);s->redispatch=0;}
   for(unsigned k=0;k<2;k++)s->ch[k].speed=2*s->speed_factor;
   whole(s);s->updates++;f[0x298]=2;f[0x280]=2;
  }
 }
 if(b->stage==3){
  YamaAttackIO io={hunter_scene,b,battle_node,battle_ground};
  if(!attack_player_tick(s,&b->attack,&io)){b->fault=5;return -1;}
  /* Keep shared reaction metadata, clocks and contact flags from this exact
   * tick. previous-position fields captured above precede anim preupdates. */
  uint32_t previous[4];for(unsigned k=0;k<4;k++)previous[k]=fu32(f,0x210+4*k);
  for(unsigned k=0;k<0x800/4;k++)((uint32_t*)f)[k]=b->attack.scratch[k];
  for(unsigned k=0;k<4;k++)w32(f,0x210+4*k,previous[k]);
 }
 if(!battle_world(s,f,hunter_scene)){b->fault=6;return -1;}
 if(b->stage==3){
  for(unsigned k=0;k<0x800/4;k++)b->attack.scratch[k]=((uint32_t*)f)[k];
  if(b->attack.returned){
   b->completed++;b->stage=0;
   /* Diagnostic loop restart, not a translated random-selection return PC. */
   s->pc=0x09d27648;s->level=0;s->root_index=1;s->return_pc=0;s->halt=1;
  }
 }
 battle_cache(s,b);return 1;
}
/* Compatibility entry preserves the published fixed-first-move diagnostic. */
__attribute__((visibility("default"))) int battle_player_tick(
 Entry*s,YamaBattlePlayer*b,uint8_t*f,const float*h,unsigned scene,unsigned rng){
 return battle_player_tick_pair(s,b,f,h,scene,rng,3);
}
