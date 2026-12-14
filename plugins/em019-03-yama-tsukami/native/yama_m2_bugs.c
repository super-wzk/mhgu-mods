/* Fixed coverage sequence: release -> suction -> repeat; not natural AI.
 * The original release controller owns quota and exact event ticks. Native GU
 * owns registered insects, rendering, combat and destruction. Separate storage
 * retains every installed Entry/Runtime/Combat layout.
 */
#define YAMA_RELEASE_EXTERNAL_CORE 1
/* Live battle admission already enforces unit actor scale. */
#define YAMA_RELEASE_ROOT_SCALE_STORE(s,f) do{(void)(s);(void)(f);}while(0)
#include "yama_fu_release_player.c"
#include "yama_fu_bug_spawn.c"
#include "yama_gu_bug_summon.c"
#include "yama_gu_bug_lifecycle.c"
typedef struct {
 YamaReleasePlayer player;
 YamaGuBugs native;
 uint32_t actor,generation,active,cycles,ticks,events,fault,placed,offscene,allocation_failed;
 uint32_t last_status,last_tick,last_actor,last_yaw;
 float last_xyz[3];
 uint32_t retry_done,wait_ticks;
} M2Bugs;
static M2Bugs bug_states[CAPACITY];
static YamaGuBugLife bug_lives[CAPACITY][4];
#include "yama_gu_bug_ai.c"
EXPORT const YamaGuBugLife*m2_bug_lives(void){return &bug_lives[0][0];}
EXPORT unsigned m2_bug_life_size(void){return sizeof(YamaGuBugLife);}
EXPORT const M2Bugs*m2_bugs(void){return bug_states;}
EXPORT unsigned m2_bugs_size(void){return sizeof(M2Bugs);}
static M2Bugs*bugs_for(Instance*i){return &bug_states[i-runtime.instances];}
static void bugs_created(Instance*i){
 M2Bugs*c=bugs_for(i);zero(c,sizeof(*c));c->actor=i->actor;c->generation=i->generation;
 zero(bug_lives[i-runtime.instances],sizeof(bug_lives[0]));
 zero(bug_ai_states[i-runtime.instances],sizeof(bug_ai_states[0]));bug_ai_rng[i-runtime.instances]=0x5321;
 zero(bug_render86[i-runtime.instances],sizeof(bug_render86[0]));
}
/* The admitted task starts in native3/3, not the ground-appearance12/0
 * callback. Finish its real movement setup once, then run FU summoned2/10
 * before handing the insect to the FU flight/attack controller.
 * The parent RNG word seeds this fixed test encounter; it is not advertised
 * as reproducing the independent FU factory RNG stream. */
static int bugs_emerge(YamaGuBugs*n,YamaGuBugLife*s,uint32_t pending){
 uint32_t a=s->actor,b=s->body;unsigned major=ygb8(a+0x73e0),minor=ygb8(a+0x73e1);
 if(s->spawn_anchor!=1&&s->spawn_anchor!=2)return 0;
 if((int32_t)ygb32(b+0x370)<=0||ygb8(b+0x5cbb)||major==10||major==11||ygb16(b+0x3ae)){
  bugs_emerge_restore_scale(s);
  s->spawn_anchor=4;s->emerge_cancelled++;return 0;
 }
 if(s->spawn_anchor==1){
  if(major!=3||minor!=3||pending||ygb8(a+0x73e5))return 0;
  /* Real3/3 phase0 invokes BF590/BCA40 and advances to phase1. */
  if(!ygb8(b+0x1a1))((void(*)(uint32_t))(YGB_MAIN+0x10e94bc))(a);
  if(ygb8(b+0x1ba)!=1||!ygb8(b+0x1a1))return 0;
  if(!yama_gu_bugs_place(n,a,s->spawn_xyz,s->spawn_yaw))return 0;
  s->spawn_scale=*(float*)(uintptr_t)(b+0x1ac);
  for(unsigned k=0;k<3;k++)ye_w(s->source,0x200+4*k,s->spawn_xyz[k]);
  *(uint32_t*)(s->source+0x1f0)=0;*(uint32_t*)(s->source+0x1f4)=s->spawn_yaw;
  s->source[0x1d5]=0;ye_w(s->source,0x7ac,1.f);
  for(unsigned k=0;k<3;k++)ye_w(s->source,0x220+4*k,1.f);
  /* The GU scene supplies the floor. The emergence hover target starts at
   * the emitted height; after this short source path, the FU flight adapter owns targets. */
  ye_w(s->source,0x5d4,s->spawn_xyz[1]);s->spawn_anchor=2;
 }
 if(pending||ygb8(a+0x73e5)||major!=3||minor!=3){
  bugs_emerge_restore_scale(s);s->spawn_anchor=4;s->emerge_cancelled++;return 0;
 }
 float dt=*(float*)(uintptr_t)(a+0x1c);if(!(dt>=0.f&&dt<=8.f))return 1;
 /* Feed back the engine's previous collision-corrected position. */
 for(unsigned k=0;k<3;k++)ye_w(s->source,0x200+4*k,*(float*)(uintptr_t)(b+0x40+4*k));
 ye_w(s->source,0x2cc,*(float*)(uintptr_t)(b+0x5b4));
 s->emerge_credit+=yama_source_delta(dt);
 while(s->emerge_credit>=1.f){
  s->emerge_credit-=1.f;YamaBugEmergence q;yama_bug_emergence_tick(s->source,&q);s->emerge_ticks++;
  if(q.returned){s->spawn_anchor=3;break;}
 }
 float xyz[3];for(unsigned k=0;k<3;k++)xyz[k]=ye_f(s->source,0x200+4*k);
 yama_gu_bugs_place(n,a,xyz,*(uint32_t*)(s->source+0x1f4));
 *(float*)(uintptr_t)(b+0x1ac)=s->spawn_scale*ye_f(s->source,0x220);
 ((void(*)(uint32_t))(YGB_MAIN+0x7bdd4))(a);
 if(s->spawn_anchor==3){
  *(float*)(uintptr_t)(b+0x1ac)=s->spawn_scale;
  for(unsigned k=0;k<3;k++)*(float*)(uintptr_t)(b+0x1d0+4*k)=xyz[k];
  /* Native3/3 phase1 is still initialized and paused beneath this owner.
   * Keep its animation beneath the FU controller. Re-requesting it would
   * re-run target selection/transition callbacks and discard that setup. */
 }
 return 1;
}
static int bugs_life_dispatch(uint32_t actor,uint32_t pending){
 for(unsigned j=0;j<CAPACITY;j++){
  YamaGuBugs*n=&bug_states[j].native;
  for(unsigned k=0;k<4;k++)if(n->actors[k]==actor&&ygb_stable(n)&&ygb_actor(n,k)){
   YamaGuBugLife*s=&bug_lives[j][k];
   if(s->actor==actor&&s->body==n->bodies[k]&&s->identity==n->identities[k]){
    int emerging=bugs_emerge(n,s,pending);
    int flying=0;
    if(!emerging)flying=bugs_ai_dispatch(n,s,&bug_ai_states[j][k],j,pending);
    return yama_gu_bug_life_dispatch(n,s,pending,flying)||emerging||flying;
   }
  }
 }
 return 0;
}
/* The GU dash arms its own small-hit channel0 before arrival (10EA55C /
 * 10EA668). FU09B4FA18 creates the generic blast at arrival instead. Do not
 * keep a native bump followed by that independent explosion. The existing
 * attack-clock hook runs after native arming and before collision traversal,
 * including the very first frame; pre-dispatch clearing would be too early.
 * Restrict this to a live owned summon, the native dash and channel0. */
static int bugs_filter_dash_attack(uint32_t slot){
 for(unsigned j=0;j<CAPACITY;j++){
  YamaGuBugs*n=&bug_states[j].native;
  for(unsigned k=0;k<4;k++){
   YamaGuBugLife*s=&bug_lives[j][k];uint32_t a=n->actors[k],b=n->bodies[k];
   if(!a||!b||slot!=b+0x998||!ygb_stable(n)||!ygb_actor(n,k)||
      s->actor!=a||s->body!=b||s->identity!=n->identities[k]||s->exiting)continue;
   if((int32_t)ygb32(b+0x370)<=0||ygb8(b+0x5cbb)||
      ygb8(a+0x73e0)!=7||ygb8(a+0x73e1)>3)return 0;
   ((void(*)(uint32_t,unsigned))(YGB_MAIN+0x7e048))(a,0);
   /* Original1692A8 follows this hook: a zero duration selects its native
    * inactive branch. Leave explosion channel1 and all native hit reactions. */
   *(float*)(uintptr_t)(slot+0x60)=0.f;
   return 1;
  }
 }
 return 0;
}
static void bugs_poll(Instance*i){
 M2Bugs*c=bugs_for(i);
 if(c->native.ready)return;
 if(!c->native.fault){yama_gu_bugs_poll(&c->native);return;}
 if(!c->retry_done){
  c->retry_done=1;
  yama_gu_bugs_close(&c->native);
  c->native.fault=0;
  yama_gu_bugs_poll(&c->native);
 }
}
static void bugs_cancel(Instance*i){M2Bugs*c=bugs_for(i);release_player_cancel(&c->player);c->active=0;}
static void bugs_detach(Instance*i){
 M2Bugs*c=bugs_for(i);bugs_cancel(i);
 if(!yama_gu_bugs_close(&c->native))c->fault=8;
}
static uint32_t bugs_allocate(void*context,const YamaBugSpawnDescriptor*d){
 Instance*i=context;YamaGuBugs*n=&bugs_for(i)->native;
 uint32_t a=yama_gu_bugs_allocate(n,gba16(i->body+0x1b6),7);
 if(a){
  unsigned summoned=0;
  for(unsigned j=0;j<d->count;j++)if(d->fields[j].offset==6&&d->fields[j].width==1)
   summoned=d->fields[j].value&1;
  if(summoned)for(unsigned k=0;k<4;k++)if(n->actors[k]==a){
   yama_gu_bug_life_init(&bug_lives[i-runtime.instances][k],a,n->bodies[k],n->identities[k]);
   zero(&bug_ai_states[i-runtime.instances][k],sizeof(YamaGuBugAi));
  }
 }
 return a;
}
static int bugs_matrix(void*context,const uint8_t*f,unsigned bone,float*out){
 Instance*i=context;(void)f;if(bone!=34||!i->entry.pose)return 0;
 /* Cached preceding source tick; NEVER advance/recompose during factory IO. */
 return yama_storm_bone_world((const float*)&i->pose.world[34],i->entry.xyz,i->entry.yaw,out);
}
static int bugs_spawn(void*context,const Entry*s,const uint8_t*f){
 Instance*i=context;M2Bugs*c=bugs_for(i);M2Combat*b=combat_for(i);
 (void)s;YamaBugSpawnIO io={b->hunter_scene,i,bugs_allocate,bugs_matrix};
 YamaBugSpawnResult result;unsigned status=yama_bug_spawn_request(f,&io,&result);
 c->events++;c->last_status=status;c->last_tick=c->player.base.ticks;c->last_actor=result.token;
 if(status==YAMA_BUG_SPAWN_OTHER_SCENE){c->offscene++;return 1;}
 if(status==YAMA_BUG_SPAWN_ALLOCATION_FAILED){c->allocation_failed++;return 1;}
 if(status!=YAMA_BUG_SPAWN_PLACEMENT_READY){c->fault=5;return 0;}
 float xyz[3];for(unsigned k=0;k<3;k++)xyz[k]=result.xyz[k]-(k==0?10110.f:(k==2?9809.f:0.f));
 if(!yama_gu_bugs_place(&c->native,result.token,xyz,result.yaw)){c->fault=6;return 0;}
 for(unsigned k=0;k<4;k++)if(c->native.actors[k]==result.token){
  YamaGuBugLife*l=&bug_lives[i-runtime.instances][k];
  for(unsigned j=0;j<3;j++)l->spawn_xyz[j]=xyz[j];
  l->spawn_yaw=result.yaw;l->spawn_anchor=1;
  *(uint16_t*)(l->source+0x322)=*(const uint16_t*)(f+0x322);
 }
 for(unsigned k=0;k<3;k++)c->last_xyz[k]=xyz[k];c->last_yaw=result.yaw;c->placed++;return 1;
}
static int bugs_request(Entry*s,uint8_t*f){
 if(f[0x298]!=2||f[0x280]!=2||f[0x790]!=2||s->minor!=0||!s->pending||f[0x4b8]||f[0x769]||f[0x6db]>1)return 0;
 f[0x2b8]|=1;f[0x7d8]=0;wf(f,0x4b0,1.f);*(uint16_t*)(f+0x322)=0x5321;
 f[0x298]=3;f[0x299]=0;f[0x1d5]=f[0x1d6]=f[0x1d7]=0;
 for(unsigned k=0;k<4;k++){f[0x1a8+k]=0;*(uint16_t*)(f+0x1b0+2*k)=0;*(uint16_t*)(f+0x1b8+2*k)=0;}
 w32(f,0x3f4,suction_action_elapsed(s->starts[0],s->blends[0]));
 w32(f,0x288,fu32(f,0x288)&0x100100);w32(f,0x28c,0);f[0x4b7]=1;f[0x4b5]=0;s->pending=0;return 1;
}
static int bugs_tick(Instance*i,M1Reaction*r,M2Combat*b,const float*h){
 M2Bugs*c=bugs_for(i);Entry*s=&i->entry;uint8_t*f=(uint8_t*)r->recovery.scratch;
 if(c->fault||c->native.fault)return -1;
 if(!c->active){
  if(combat_selection(b->player.completed)!=0||b->player.stage!=2||!s->pending)return 0;
  if(!c->native.ready||!bugs_request(s,f)||!release_player_init(s,&c->player,f)){c->fault=1;return -1;}
  c->active=1;b->player.stage=5;
 }
 int32_t species[20];unsigned count=yama_gu_bugs_census(&c->native);
 for(unsigned k=0;k<20;k++)species[k]=k<count?56:-1;
 /* Capture the pre-step sweep origin in the shared reaction record.
  * Apply world correction directly to the release player's active record. */
 for(unsigned k=0;k<3;k++)wf(f,0x200+4*k,s->xyz[k]);
 w32(f,0x1f4,s->yaw);
 if(!yama_sweep_previous(f)){c->fault=2;return -1;}
 uint32_t previous[4];
 for(unsigned k=0;k<4;k++)previous[k]=fu32(f,0x210+4*k);
 uint8_t*release=(uint8_t*)c->player.base.scratch;
 YamaReleaseIO io={i,bugs_spawn};
 if(!release_player_tick_io(s,&c->player,species,&io)){c->fault=3;return -1;}
 for(unsigned k=0;k<4;k++)w32(release,0x210+4*k,previous[k]);
 if(!battle_world(s,release,h?197:127)){c->fault=4;return -1;}
 __builtin_memcpy(f,release,sizeof(c->player.base.scratch));
 if(c->player.unhandled){c->fault=7;return -1;}
 r->major=f[0x298];r->mode=f[0x280];r->recoil=f[0x7ce];r->variant=f[0x7d4];
 c->ticks++;b->ticks++;
 if(c->player.base.returned){
  c->cycles++;c->active=0;
  if(s->phase==3){battle_cache(s,&b->player);return 1;}
  b->player.completed++;b->player.stage=0;
  s->pc=0x09d27648;s->level=0;s->root_index=1;s->return_pc=0;s->halt=1;f[0x6db]=0;
  combat_test_rest[i-runtime.instances]=M2_TEST_REST_TICKS;
 }
 battle_cache(s,&b->player);return 1;
}
