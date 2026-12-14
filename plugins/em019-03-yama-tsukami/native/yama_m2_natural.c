/* Ancient Tower scene197 call[2], 09D276F0..09D27814.
 * Source conditions and complete 32-way tables; no diagnostic rotation/rest.
 * Single-player GU target acquisition is an explicit adapter policy;
 * complete FU awareness/priority producers remain separate.
 * The private recurrence preserves weights, not retail shared RNG call order.
 */
typedef struct {
 uint32_t actor,generation,stage,choice,choices,completed,branch,seed,fault,turns;
} M2Natural;
static M2Natural natural_states[CAPACITY];
#ifdef YAMA_TRANQ92_TEST
/* Explicit diagnostic scheduling; retail weight tables below stay intact. */
static uint32_t tranq92_test_rest[CAPACITY];
#endif
#ifdef YAMA_BACK95_TEST
/* Boarding diagnostic only. Reuse ordinary high-fall4/1 and all real back
 * gates. No synthetic damage, hunter teleport or automatic rider binding.
 * The sole recovery parameter override is60 hold loops instead of10. */
typedef struct {uint32_t actor,generation,wait,falls,fault;} YamaBack95Test;
static YamaBack95Test back95_tests[CAPACITY];
EXPORT const YamaBack95Test*m95_back_tests(void){return back95_tests;}
EXPORT unsigned m95_back_test_size(void){return sizeof(YamaBack95Test);}
#endif
static M2Natural*natural_for(Instance*i){return &natural_states[i-runtime.instances];}
EXPORT const M2Natural*m2_natural(void){return natural_states;}
EXPORT unsigned m2_natural_size(void){return sizeof(M2Natural);}
static void natural_created(Instance*i){
 *natural_for(i)=(M2Natural){.actor=i->actor,.generation=i->generation,.seed=0x5321};
#ifdef YAMA_TRANQ92_TEST
 tranq92_test_rest[i-runtime.instances]=0;
#endif
#ifdef YAMA_BACK95_TEST
 back95_tests[i-runtime.instances]=(YamaBack95Test){.actor=i->actor,.generation=i->generation,.wait=90};
#endif
}
static void natural_cancel(Instance*i){natural_for(i)->stage=0;}
EXPORT unsigned m2_natural_choice(unsigned branch,unsigned pick,unsigned rage){
 static const unsigned upper[11]={3,4,7,13,15,8,10,11,0,12,20};
 static const unsigned uw[2][11]={{4,4,4,4,1,3,4,4,3,1,0},{3,3,4,3,3,2,3,3,3,5,0}};
 static const unsigned lower[4]={8,0,9,20};
 static const unsigned lw[2][4]={{14,16,1,1},{16,15,1,0}};
 static const unsigned fallback[5]={10,11,5,6,20},fw[5]={7,7,7,7,4};
 unsigned count=branch==0?11:branch==1?4:5,total=0;
 for(unsigned k=0;k<count;k++){
  total+=branch==0?uw[!!rage][k]:branch==1?lw[!!rage][k]:fw[k];
  if((pick&31)<total)return branch==0?upper[k]:branch==1?lower[k]:fallback[k];
 }return 20;
}
static void natural_finish(Instance*i,M1Reaction*r,M2Combat*b){
 M2Natural*n=natural_for(i);Entry*s=&i->entry;uint8_t*f=(uint8_t*)r->recovery.scratch;
 n->stage=0;n->completed++;b->player.stage=0;combat_clear_slots(i,b);
 s->pc=0x09d27648;s->level=s->return_pc=0;s->root_index=1;s->halt=1;f[0x6db]=0;
 ground_ai_sync(r,s);
#ifdef YAMA_TRANQ92_TEST
 tranq92_test_rest[i-runtime.instances]=240;
#endif
}
static int natural_dispatch(Instance*i,M1Reaction*r,M2Combat*b){
 Entry*s=&i->entry;uint8_t*f=(uint8_t*)r->recovery.scratch;
 if(!yama_sweep_previous(f))return 0;
 dispatch(s,b->hunter_scene==197);if(s->redispatch){dispatch(s,b->hunter_scene==197);s->redispatch=0;}
 for(unsigned k=0;k<2;k++)s->ch[k].speed=2*s->speed_factor;
 whole(s);s->updates++;f[0x298]=2;f[0x280]=2;ap_sync(s,f);
 if(!battle_world(s,f,b->hunter_scene))return 0;
 ground_ai_sync(r,s);battle_cache(s,&b->player);return 1;
}
static int natural_begin(Instance*i,M1Reaction*r,M2Combat*b){
 M2Natural*n=natural_for(i);Entry*s=&i->entry;uint8_t*f=(uint8_t*)r->recovery.scratch;
 unsigned minor=n->choice;
 /* A first lower/fallback action has no preceding turn to seed contacts. */
 if(!b->player.cache_valid)battle_cache(s,&b->player);
 if(minor==0&&!bugs_for(i)->native.ready){
  M2Bugs*bc=bugs_for(i);
  if(bc->native.fault||++bc->wait_ticks>180u){bc->wait_ticks=0;return 3;}
  return 2;
 }
 if(minor==0)bugs_for(i)->wait_ticks=0;
 if(minor==20){s->pending=0;s->halt=0;action(s,0);f[0x298]=2;f[0x299]=0;f[0x4b5]=0;n->stage=7;return 1;}
 f[0x298]=2;f[0x280]=2;f[0x790]=2;
 if(!bugs_request(s,f))return 0;
 f[0x299]=minor;*(uint16_t*)(f+0x322)=(uint16_t)n->seed;s->rng=n->seed;s->halt=0;
 if(minor==0){
  if(!release_player_init(s,&bugs_for(i)->player,f))return 0;
  bugs_for(i)->active=1;b->player.stage=5;n->stage=5;
 }else if(minor==12||minor==13){
  f[0x6db]=1;
  if(!suction_player_init(s,&suction_for(i)->player,f))return 0;
  suction_for(i)->active=1;b->player.stage=4;n->stage=4;
 }else if(minor==7||minor==8||minor==9||minor==15){
  if(!remaining_player_init(s,&remaining_for(i)->player,f))return 0;
  remaining_for(i)->active=1;remaining_for(i)->visual_pending=0;b->player.stage=6;n->stage=6;
 }else{
  if(!attack_player_init(s,&b->player.attack,f))return 0;
  b->player.stage=3;n->stage=3;
 }
 return 1;
}
static int natural_tick(Instance*i,M1Reaction*r,M2Combat*b,const float*h){
 M2Natural*n=natural_for(i);Entry*s=&i->entry;uint8_t*f=(uint8_t*)r->recovery.scratch;
 if(n->fault)return -1;
 if(!n->stage){
  if(s->phase!=2||s->halt!=2||!s->pending||s->minor||s->pc!=0x09d276f8)return 0;
  YamaHunterFloor floor;n->branch=2;
#ifdef M2_TARGETS
  if(target_choose(i,r,h)){
#else
  if(h){
#endif
   n->branch=yama_hunter_floor(h,&floor)&&((floor.flags>>16)&255)==2?0:1;
   for(unsigned k=0;k<3;k++)s->target[k]=h[k];
  }
#ifdef YAMA_TRANQ92_TEST
  /* Diagnostic waits for actual acquisition; normal FU fallback is unchanged. */
  if(n->branch==2)return 0;
#endif
  if(n->branch==0){s->pending=0;s->halt=0;action(s,2);n->stage=1;n->turns++;}
  else n->stage=2;
 }
 if(n->stage==1){
  if(!s->pending){if(!natural_dispatch(i,r,b))goto fail;return 1;}
  n->stage=2;
 }
 if(n->stage==2){
#ifdef YAMA_BACK95_TEST
  YamaBack95Test*t=&back95_tests[i-runtime.instances];
  /* Stay quiet while the hunter is below or absent; a back test starts only
   * after the same genuine upper-platform acquisition and turn as combat. */
  if(n->branch!=0||s->xyz[1]<=1100.f){if(!natural_dispatch(i,r,b))goto fail;return 1;}
  if(t->wait){t->wait--;if(!natural_dispatch(i,r,b))goto fail;return 1;}
  if(!combat_clear_slots(i,b)||!recovery_player_begin(s,&r->recovery,1)){
   t->fault=1;goto fail;
  }
  f[0x7d3]=60;
  r->request=0x40001;r->major=4;r->recoil=r->variant=0;
  n->stage=0;t->falls++;t->wait=450;return 1;
#else
#ifdef YAMA_TRANQ92_TEST
  unsigned*rest=&tranq92_test_rest[i-runtime.instances];
  if(*rest){(*rest)--;if(!natural_dispatch(i,r,b))goto fail;return 1;}
#endif
  n->choice=m2_natural_choice(n->branch,storm_random_step(&n->seed),(fu32(f,0x638)&0x20)!=0);
#ifdef YAMA_TRANQ92_TEST
  if(n->branch==0)n->choice=12;
#endif
  n->choices++;n->stage=8;
#endif
 }
 if(n->stage==8){
  int ready=natural_begin(i,r,b);
  if(!ready)goto fail;
  if(ready==2)return 1;
  if(ready==3){natural_finish(i,r,b);return 1;}
 }
 if(n->stage==7){
  if(s->pending){natural_finish(i,r,b);return 1;}
  if(!natural_dispatch(i,r,b))goto fail;return 1;
 }
 if(n->stage==4||n->stage==5||n->stage==6){
  int result=n->stage==4?suction_tick(i,r,b,h):n->stage==5?bugs_tick(i,r,b,h):remaining_tick(i,r,b,h);
  if(result<0)goto fail;
  if(!b->player.stage)natural_finish(i,r,b);return result;
 }
 if(n->stage==3){
  if(!yama_sweep_previous(f))goto fail;
  YamaAttackIO io={b->hunter_scene,&b->player,battle_node,battle_ground};
  if(!attack_player_tick(s,&b->player.attack,&io))goto fail;
  uint32_t previous[4];for(unsigned k=0;k<4;k++)previous[k]=fu32(f,0x210+4*k);
  for(unsigned k=0;k<512;k++)((uint32_t*)f)[k]=b->player.attack.scratch[k];
  for(unsigned k=0;k<4;k++)w32(f,0x210+4*k,previous[k]);
  if(!battle_world(s,f,b->hunter_scene))goto fail;
  for(unsigned k=0;k<512;k++)b->player.attack.scratch[k]=((uint32_t*)f)[k];
  for(unsigned j=0;j<b->player.attack.attack_count;j++){
   unsigned id=b->player.attack.attack_ids[j],slot=combat_slot(id);
   if(combat_profile(id)<0||(b->pending[slot]&&b->age[slot]<=combat_window(b->pending[slot])))goto fail;
   b->pending[slot]=id;b->age[slot]=0;b->last_id=id;b->events++;
  }
  for(unsigned j=0;j<b->player.attack.effect_count;j++){
   YamaAttackContactEffect*e=&b->player.attack.effects[j];if(!dust_event(i,e->kind,e->scale,e->xyz))goto fail;
  }
  battle_cache(s,&b->player);ground_ai_sync(r,s);b->ticks++;
  if(b->player.attack.returned){b->player.completed++;natural_finish(i,r,b);}return 1;
 }
fail:n->fault=n->stage;return -1;
}
