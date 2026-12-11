/* Live single-player M1 adapter. GU supplies pre-defense ordinary part damage;
 * FU task3228 supplies .8 defense and policy8 thresholds for REACTION ONLY.
 * GU continues to own HP, armor/hitzones and unsupported/death reactions.
 */
#include "yama_m1_resource_data.h"
#include "yama_m1_world_provider.c"
typedef struct {
 uint32_t actor,generation,resource,frames,ready,last_pass,accepted,rejected,duplicate;
 uint32_t event,request,mode,major,recoil,variant,world_fault,resource_fault;
 float gu_multiplier;
 YamaParts parts;
 YamaAirPlayer air;
 YamaRecoveryPlayer recovery;
} M1Reaction;
static M1Reaction reactions[CAPACITY];
static M1Reaction*reaction_for(Instance*i){return &reactions[i-runtime.instances];}
EXPORT const M1Reaction*m1_reactions(void){return reactions;}
EXPORT uint32_t m1_reaction_size(void){return sizeof(M1Reaction);}
#ifdef M2_COMBAT
#include "yama_m2_combat.c"
#endif
#ifdef M2_NATURAL
#include "yama_m2_rage.c"
#include "yama_tranq92.c"
#endif
static void reaction_created(Instance*i){
 M1Reaction*r=reaction_for(i);zero(r,sizeof(*r));r->actor=i->actor;r->generation=i->generation;
 const int16_t limits[8]={1000,1750,1250,2000,1000,1000,2500,750};
 for(int k=0;k<8;k++)r->parts.remaining[k]=r->parts.reset[k]=limits[k];
 r->mode=r->major=2;r->air.major=2;r->air.control.mode=2;
 uint8_t*f=(uint8_t*)r->recovery.scratch;
 f[0x1e8]=58;f[0x1e9]=1;f[0x280]=2;f[0x298]=2;f[0x542]=0;f[0x4b9]=1;
 *(uint16_t*)(f+0x29a)=197;*(uint16_t*)(f+0x322)=0x5321;
 for(int k=0;k<3;k++)wf(f,0x220+k*4,1.f);wf(f,0x4b0,1.f);w32(f,0x410,1);
#ifdef M2_COMBAT
 combat_created(i);
#ifdef M2_NATURAL
 rage_created(i);
 tranq92_created(i);
#endif
#endif
}
static int reaction_bind(Instance*i){
 M1Reaction*r=reaction_for(i);uint32_t resource=read32(i->actor+0xf04);
 if(!resource)return 0;
 uint32_t data=read32(resource+0x64);if(!data)return 0;
 if(!r->ready){
  const uint32_t*h=(const uint32_t*)(uintptr_t)(data+M1_RESOURCE_OFFSET);
  if(h[0]!=0x31524d59||h[1]!=1||h[2]!=M1_RESOURCE_BYTES||h[3]!=M1_RESOURCE_BYTES/4||
     h[4]!=M1_RESOURCE_SUM||h[5]!=M1_POSE_SLOT_COUNT||h[6]!=M1_POSE_FRAME_COUNT){r->resource_fault=1;return 0;}
  const uint32_t*p=h+8;uint32_t sum=0;
  for(unsigned k=0;k<M1_RESOURCE_BYTES/4;k++)sum+=p[k];
  if(sum!=M1_RESOURCE_SUM){r->resource_fault=2;return 0;}
  r->resource=resource;r->frames=(uint32_t)(uintptr_t)p;r->ready=1;
 }else if(r->resource!=resource||r->frames!=data+M1_RESOURCE_OFFSET+32){r->resource_fault=3;return 0;}
 return entry_pose_bind_data((const Bone*)(uintptr_t)r->frames,M1_RESOURCE_BYTES);
}
static void reaction_destroying(Instance*i){
#ifdef M2_COMBAT
 combat_destroying(i);
#ifdef M2_NATURAL
 rage_restore(i);
#endif
#endif
 M1Reaction*r=reaction_for(i);
 if((uintptr_t)pose_external_frames==r->frames)pose_external_frames=0;
 zero(r,sizeof(*r));
}
static int reaction_position(Entry*s,M1Reaction*r,int present){
 /*09ac5d50 previous capture precedes local movement AND animation preupdates.
  * Keep recovery counters/active/returned untouched. Only commit private world
  * scratch after the bounded provider accepts; adapter suspends before host
  * submission on failure. This is not a general wall/raised-platform solver. */
 uint32_t storage[0x800/4];uint8_t*f=(uint8_t*)storage;
 for(unsigned k=0;k<sizeof(storage)/4;k++)storage[k]=r->recovery.scratch[k];
 f[0x280]=r->mode;f[0x298]=r->major;
 for(int k=0;k<3;k++)wf(f,0x200+4*k,s->xyz[k]);w32(f,0x1f4,s->yaw);
 if(!yama_sweep_previous(f))return 0;
 if(!entry_position_tick(s,present))return 0;
 if(s->halt){
  /* Keep the existing boundary idle animation; never execute opcode F8. */
  for(int k=0;k<2;k++)s->ch[k].speed=2*s->speed_factor;
  whole(s);s->updates++;
 }
 for(int k=0;k<3;k++)wf(f,0x200+4*k,s->xyz[k]);
 f[0x299]=s->minor;f[0x1d5]=s->step;w32(f,0x1f4,s->yaw);
 YamaSweepQuery q;YamaSweepResult result;YamaGroundResult ground;
 unsigned scene=present?197:127;
 if(!yama_sweep_prepare(f,scene,0,&q)||!m1_sweep_query(&q,&result)||
    !yama_sweep_apply(f,&q,&result)||!m1_ground_query(f,scene,&ground)||
    !yama_world_after_ground(f,&ground))return 0;
 for(int k=0;k<3;k++)s->xyz[k]=fuf(f,0x200+4*k);
 for(unsigned k=0;k<sizeof(storage)/4;k++)r->recovery.scratch[k]=storage[k];
 return 1;
}
static void reaction_air_sync(M1Reaction*r){
 /* FU09D1AA50 writes these fields on the same actor later read by natural
  * actions. The private air player must commit them to that shared scratch,
  * both at initialization and after execution (including its return tick).
  * Otherwise ground_ai_sync restores the pre-hit recoil on the next action. */
 uint8_t*f=(uint8_t*)r->recovery.scratch;
 r->major=r->air.major;r->mode=r->air.control.mode;
 r->recoil=r->air.recoil;r->variant=r->air.variant;
 f[0x298]=r->major;f[0x280]=r->mode;f[0x7ce]=r->recoil;f[0x7d4]=r->variant;
}
static int reaction_tick(Instance*i,int present){
 M1Reaction*r=reaction_for(i);Entry*s=&i->entry;
 if(!r->ready||!reaction_bind(i))return 0;
#ifdef M2_SENSING
 sensing_source_tick(i,r);
#endif
#ifdef M2_NATURAL
 rage_tick(i,r);
 if(!tranq92_tick(i,r))return 0;
#endif
 /*09AC65FC: once per FU update, including the recovery animation. */
 uint8_t*timer=(uint8_t*)r->recovery.scratch;
 if(timer[0x4b9]==1&&*(int16_t*)(timer+0x550)>0){
  (*(int16_t*)(timer+0x550))--;
#ifdef M2_REMAINING
  if(remaining_for(i)->active)((uint8_t*)remaining_for(i)->player.base.scratch)[0x550]=timer[0x550],((uint8_t*)remaining_for(i)->player.base.scratch)[0x551]=timer[0x551];
  if(bugs_for(i)->active)((uint8_t*)bugs_for(i)->player.base.scratch)[0x550]=timer[0x550],((uint8_t*)bugs_for(i)->player.base.scratch)[0x551]=timer[0x551];
  if(combat_for(i)->player.attack.active)((uint8_t*)combat_for(i)->player.attack.scratch)[0x550]=timer[0x550],((uint8_t*)combat_for(i)->player.attack.scratch)[0x551]=timer[0x551];
#endif
 }
 if(r->air.active){
  if(!air_player_tick(s,&r->air))return 0;
  reaction_air_sync(r);
  if(r->air.returned){s->halt=1;r->air.returned=0;}
 }else if(r->recovery.active){
  if(!recovery_player_tick(s,&r->recovery)||!m1_recovery_world(s,&r->recovery,present?197:127)){r->world_fault++;return 0;}
  uint8_t*f=(uint8_t*)r->recovery.scratch;r->major=f[0x298];r->mode=f[0x280];r->recoil=f[0x7ce];r->variant=f[0x7d4];
  if(r->recovery.returned)s->halt=1;
 }else{
#ifdef M2_COMBAT
  int fought=combat_tick(i,r);
  if(fought<0)return 0;
  if(fought)return !s->fault&&!s->pose->fault;
#endif
  if(r->major!=2||r->mode!=2){s->fault=6;return 0;}
  if(!reaction_position(s,r,present)){r->world_fault++;return 0;}
 }
 return !s->fault&&!s->pose->fault;
}
static void reaction_damage(Instance*i,const DamageRecord*d){
 M1Reaction*r=reaction_for(i);Entry*s=&i->entry;
 if(d->actor!=r->actor||d->generation!=r->generation||d->body!=i->body||!d->complete)return;
 if(r->last_pass&&(int32_t)(d->pass-r->last_pass)<=0){r->duplicate++;return;}
 r->last_pass=d->pass;
 const DamageSnapshot*b=&d->before,*a=&d->after;
 if((i->status==RUNNING||i->status==HANDOFF)&&a->hp>0&&a->event==3)
  *(uint16_t*)(uintptr_t)(i->body+0x3ae)=0;
 /* Only completed ordinary physical passes with actual HP consumption are
  * admitted. The amount comes from pre-defense parts, NEVER from HP delta.
  * Unsupported statuses and fatal events remain untouched for GU. */
 if(i->status!=HANDOFF||!r->ready||a->hp<=0||!b->hit_pending||b->attack_type!=1||
    !b->enabled||b->gate||b->major||b->minor||b->flags[0]||b->flags[1]||b->flags[2]||b->flags[3]||
    b->event||a->hp>=b->hp||(a->event!=0&&a->event!=3)||!owner_ok(&i->binding,i->actor,i->generation)){
  if(b->hit_pending)r->rejected++;return;
 }
 int any=0;for(int k=0;k<8;k++){if(b->parts[k]<0){r->rejected++;return;}any|=b->parts[k];}
 if(!any)return;
 if(!reaction_bind(i)){r->rejected++;return;}
 r->gu_multiplier=*(float*)(uintptr_t)(i->actor+0x142c);
#ifdef M2_NATURAL
 rage_damage(i,b);
 r->parts.multiplier=.8f*(rage_for(i)->active?.8f:1.f);
#else
 r->parts.multiplier=.8f;
#endif
 r->parts.mask=0;
 for(int k=0;k<8;k++)r->parts.damage[k]=b->parts[k];
 yama_parts_step(&r->parts);r->accepted++;r->event=r->parts.triggered?12:14;r->request=0;
 /* Normal GU flinch replaced only inside the verified ordinary pass. HP,
  * native accumulator cleanup and every other event retain native ownership. */
 if(a->event==3)*(uint16_t*)(uintptr_t)(i->body+0x3ae)=0;
 if(r->major==4||!r->parts.triggered)return;
 YamaReactionInput in={12,r->mode,r->major,s->minor,r->recoil,(int32_t)r->variant,s->xyz[1],0.f};
 YamaReaction request;yama_reaction_select(&in,&request);
 if(!request.kind)return;
 r->request=(request.major<<16)|request.minor;
 if(request.kind!=1||request.major!=4){s->fault=20;return;}
#ifdef M2_COMBAT
 if(!combat_cancel(i)){s->fault=25;return;}
#endif
 if(request.minor>=2&&request.minor<=5){
  r->air.control.mode=r->mode;r->air.recoil=r->recoil;r->air.variant=r->variant;
  if(!air_player_begin(s,&r->air,request.minor)){s->fault=21;return;}
  reaction_air_sync(r);s->halt=0;
 }else if(request.minor<=1){
  if(!recovery_player_begin(s,&r->recovery,request.minor)){s->fault=22;return;}
  r->major=4;r->recoil=r->variant=0;
 }else if(request.minor==8||request.minor==13){
  if(!recovery_player_rehit(s,&r->recovery)){s->fault=23;return;}r->major=4;
 }else s->fault=24;
}
