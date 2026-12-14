/* FU call[3] 09D27818..A1, deep0[7,8,14,15,6,9,13,12].
 * Scoped lower-phase successor, not the whole parent AI. The original weights
 * use the actor RNG's low five bits. This single-player adapter supplies a
 * private FU-recurrence stream; retail global call order remains separate.
 * Timers keep running during moves; expiry is tested at script re-entry. */
typedef struct {uint32_t actor,generation,stage,choice,choices,completed,upper_returns,fault,seed,waiting_bugs;} M2GroundAI;
static M2GroundAI ground_ai[CAPACITY];
EXPORT const M2GroundAI*m2_ground_ai(void){return ground_ai;}
EXPORT unsigned m2_ground_ai_size(void){return sizeof(M2GroundAI);}
static M2GroundAI*ground_ai_for(Instance*i){return &ground_ai[i-runtime.instances];}
static void ground_ai_created(Instance*i){*ground_ai_for(i)=(M2GroundAI){.actor=i->actor,.generation=i->generation,.seed=0x5321};}
static void ground_ai_cancel(Instance*i){M2GroundAI*g=ground_ai_for(i);g->stage=0;g->waiting_bugs=0;}
EXPORT unsigned m2_ground_choice(unsigned pick,unsigned enraged){
 static const unsigned w[2][8]={{4,4,6,6,2,4,2,4},{6,6,4,4,3,4,4,1}};
 static const unsigned actions[8]={10,11,5,6,8,0,9,20};
 unsigned total=0;for(unsigned k=0;k<8;k++){total+=w[!!enraged][k];if((pick&31)<total)return actions[k];}
 return 20;
}
/* Major3 initializer is identical for lower phase. Admission is from the
 * actual call[3] enter instruction (priority0), never a fabricated phase2. */
static int ground_ai_request(Entry*s,uint8_t*f,unsigned minor){
 if(s->phase!=3||f[0x4b8]||f[0x769]||f[0x6db]>1)return 0;
 f[0x2b8]=minor==9?0:(f[0x2b8]|1);f[0x7d8]=0;wf(f,0x4b0,1.f);
 *(uint16_t*)(f+0x322)=(uint16_t)s->rng;f[0x769]=0;
 f[0x298]=3;f[0x299]=minor;f[0x1d5]=f[0x1d6]=f[0x1d7]=0;
 for(unsigned k=0;k<4;k++){f[0x1a8+k]=0;*(uint16_t*)(f+0x1b0+2*k)=0;*(uint16_t*)(f+0x1b8+2*k)=0;}
 w32(f,0x3f4,suction_action_elapsed(s->starts[0],s->blends[0]));
 w32(f,0x288,fu32(f,0x288)&0x100100);w32(f,0x28c,0);f[0x4b7]=1;f[0x4b5]=0;s->pending=0;s->halt=0;return 1;
}
static void ground_ai_sync(M1Reaction*r,Entry*s){
 uint8_t*f=(uint8_t*)r->recovery.scratch;r->major=f[0x298];r->mode=f[0x280];
 r->recoil=f[0x7ce];r->variant=f[0x7d4];f[0x790]=s->phase;
}
static void ground_ai_finish(Instance*i,M1Reaction*r,M2Combat*b){
 M2GroundAI*g=ground_ai_for(i);g->stage=0;g->completed++;
 b->player.stage=0;combat_clear_slots(i,b);ground_ai_sync(r,&i->entry);
}
static int ground_ai_begin_remaining(Instance*i,M1Reaction*r,M2Combat*b,unsigned minor){
 M2Remaining*c=remaining_for(i);uint8_t*f=(uint8_t*)r->recovery.scratch;
 if(!ground_ai_request(&i->entry,f,minor)||!remaining_player_init(&i->entry,&c->player,f))return 0;
 c->active=3;c->visual_pending=0;b->player.stage=6;return 1;
}
static int ground_ai_tick(Instance*i,M1Reaction*r,M2Combat*b,const float*h){
 M2GroundAI*g=ground_ai_for(i);Entry*s=&i->entry;uint8_t*f=(uint8_t*)r->recovery.scratch;
 if(s->phase!=3&&!g->stage)return 0;
 if(g->fault)return -1;
 if(!g->stage){
  /* The root invokes call[3] again after the preceding action finishes. */
  int expired=*(int16_t*)(f+0x550)<=0;
  if(expired){s->phase=2;f[0x790]=2;target(s,0);g->stage=8;s->pc=0x09d27825;}
  else{target(s,1);g->stage=1;s->pc=0x09d27831;}
  s->halt=0;s->pending=0;action(s,4);f[0x298]=2;f[0x299]=4;f[0x4b5]=0;
 }
 if(g->stage==1||g->stage==8||g->stage==7){
  if(s->pending){
   if(g->stage==8){
    g->upper_returns++;g->stage=0;s->pc=0x09d27648;s->pending=1;s->halt=1;
    s->root_index=1;s->level=s->return_pc=0;f[0x6db]=0;ground_ai_sync(r,s);return 0;
   }
   if(g->stage==7){ground_ai_finish(i,r,b);return 1;}
   if(g->waiting_bugs){
    M2Bugs*bc=bugs_for(i);
    if(bc->native.ready){
     g->waiting_bugs=0;bc->wait_ticks=0;
     if(!ground_ai_request(s,f,0)||!release_player_init(s,&bc->player,f))goto fail;
     bc->active=1;b->player.stage=5;g->stage=4;
    }else if(bc->native.fault||++bc->wait_ticks>180u){
     g->waiting_bugs=0;bc->wait_ticks=0;
     ground_ai_finish(i,r,b);return 1;
    }
   }else{
    unsigned rng=storm_random_step(&g->seed);s->rng=rng;
    g->choice=m2_ground_choice(rng,(fu32(f,0x638)&0x20)!=0);g->choices++;
    if(g->choice==0){
     M2Bugs*bc=bugs_for(i);
     if(!bc->native.ready){
      if(bc->native.fault){ground_ai_finish(i,r,b);return 1;}
      g->waiting_bugs=1;
     }else{
      bc->wait_ticks=0;
      if(!ground_ai_request(s,f,0)||!release_player_init(s,&bc->player,f))goto fail;
      bc->active=1;b->player.stage=5;g->stage=4;
     }
    }else if(g->choice==8){if(!ground_ai_begin_remaining(i,r,b,8))goto fail;g->stage=3;}
    else if(g->choice==9){
     M2Remaining*c=remaining_for(i);remaining_player_cancel(&c->player);
     if(!ymp_ground_request(s,f,2,9,0))goto fail;
     zero(&c->player,sizeof(c->player));for(unsigned k=0;k<512;k++)c->player.base.scratch[k]=((uint32_t*)f)[k];
     c->player.base.active=1;c->active=4;c->visual_pending=0;b->player.stage=6;g->stage=5;
    }else if(g->choice==20){
     s->pending=0;action(s,0);f[0x298]=2;f[0x299]=0;f[0x4b5]=0;g->stage=7;
    }else{
     if(!ground_ai_request(s,f,g->choice)||!attack_player_init(s,&b->player.attack,f))goto fail;
     b->player.stage=3;g->stage=2;
    }
   }
  }
  if(g->stage==1||g->stage==8||g->stage==7){
   if(!yama_sweep_previous(f))goto fail;
   dispatch(s,b->hunter_scene==197);if(s->redispatch){dispatch(s,b->hunter_scene==197);s->redispatch=0;}
   for(unsigned k=0;k<2;k++)s->ch[k].speed=2*s->speed_factor;
   whole(s);s->updates++;f[0x298]=2;f[0x280]=2;ap_sync(s,f);
   if(!battle_world(s,f,b->hunter_scene))goto fail;
   battle_cache(s,&b->player);ground_ai_sync(r,s);return 1;
  }
 }
 if(g->stage==3||g->stage==5||g->stage==6){
  int done=remaining_tick(i,r,b,h);if(done<0)goto fail;
  if(!remaining_for(i)->active){
   if(g->stage==5){if(!ground_ai_begin_remaining(i,r,b,9))goto fail;g->stage=6;}
   else ground_ai_finish(i,r,b);
  }return 1;
 }
 if(g->stage==4){
  int done=bugs_tick(i,r,b,h);if(done<0)goto fail;
  if(!bugs_for(i)->active)ground_ai_finish(i,r,b);return 1;
 }
 if(g->stage==2){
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
  if(b->player.attack.returned)ground_ai_finish(i,r,b);return 1;
 }
fail:g->fault=g->stage;return -1;
}
