/* Tower67 species58 sensing. Source scalar decisions/expiry are translated;
 * the GU static-terrain segment is an explicit engine adapter. It does not
 * implement FU dynamic blockers, complete status/skill mappings, alert wakeup
 * or an exact PSP VFPU angle lookup. Local hunter only. Tower71 supplies
 * the audited mode1 ray height, independently of the skill15 predicate.
 */
#include "yama_fu_sensing.c"
#include "yama_sense_heading78.c"
#include "yama_sense_alert79.c"
typedef struct {
 uint32_t actor,generation,ticks,refreshes,skips,unresolved,rays,blocked,unavailable;
 uint32_t profile,object[4],slot;
 FuHunterSensorState sensor[4];
 FuHunterKeepState keep;
 int delay;
} M2Sensing;
static M2Sensing sensing_states[CAPACITY];
static M2Sensing*sensing_for(Instance*i){return &sensing_states[i-runtime.instances];}
#include "yama_m2_skills.c"
#ifdef M2_THREAT
static void sensing_forget_slot(M2Sensing*s,unsigned slot);
#include "yama_m2_threat.c"
#endif
EXPORT const M2Sensing*m2_sensing(void){return sensing_states;}
EXPORT unsigned m2_sensing_size(void){return sizeof(M2Sensing);}
static void sensing_created(Instance*i){
 M2Sensing*s=sensing_for(i);zero(s,sizeof(*s));s->actor=i->actor;s->generation=i->generation;
 /* Unmapped: bit0 remaining skill/status categories,
  * 2 FU ray filters/dynamic blockers,3 alert/interrupt,4 full contribution,
  * 5 original profile/delay writers,6 exact VFPU heading. */
 /*09ABA0C8's actual keep caller passes a3=1: registry rootXYZ even
  * for special targetkind13.09ADA7B0's alternate base-point predicate
  * requires species21/46 (and hunter species12), not58. The root point
  * is independently proven by the actual keep caller, not that predicate.
  * See sensing-source.json and completion77/fu-target-base.txt. */
 s->unresolved=125;s->slot=255;
 skills_created(i);
#ifdef M2_THREAT
 threat_created(i);
#endif
}
static void sensing_forget_slot(M2Sensing*s,unsigned slot){
 unsigned bit=1u<<slot;s->keep.mask&=~bit;s->keep.keep_mask&=~bit;
 s->keep.priority[slot]=s->keep.timer[slot]=0;zero(&s->sensor[slot],sizeof(s->sensor[slot]));
#ifdef M2_THREAT
 threat_forget(&runtime.instances[s-sensing_states],slot);
#endif
}
static void sensing_source_tick(Instance*i,M1Reaction*r){
 M2Sensing*s=sensing_for(i);M2Combat*c=combat_for(i);M2Target*t=target_for(i);
 const float*local=target_hunter(i,c);uint8_t*f=(uint8_t*)r->recovery.scratch;
 skills_sample(i);
 s->ticks++;s->slot=t->slot;
 /* FU09AC5DC0 consumes the actor's signed delay byte;09ACB2C8 and
  *09AC9CB8 select the profile written by setup/resource configuration.
  * Diagnostics mirror those fields, rather than own a second configuration
  * that can silently remain at profile0 after the source scratch changes. */
 s->profile=f[0x4b6];s->delay=(int8_t)f[0x4b4];
 FuHunterRefresh refresh={r->major,f[0x4b9],s->delay};FuHunterRefreshOutput gate;
 shen_hunter_refresh_entry(&refresh,&gate);s->delay=refresh.delay4b4;
 f[0x4b4]=(uint8_t)s->delay;
 if(!gate.refresh){s->skips++;
#ifdef M2_THREAT
  goto maintenance;
#else
  return;
#endif
 }s->refreshes++;
 FuHunterKeepInput in={0};FuHunterKeepOutput plan;FuHunterKeepState next;
 unsigned profile=s->profile<2?s->profile:0;
 const float*p=yama_sense_profiles[profile];in.stage=197;in.yaw=i->entry.yaw;
 in.half_angle=(unsigned)p[4];in.max_xz=p[0];in.min_xz=p[1];in.max_above=p[2];in.max_below=p[3];
 in.entity_y=i->entry.xyz[1];in.suppress_acquisition=f[0x4b9];in.table_timer=yama_sense_timer;
 in.acquisition=(FuPriorityParameter){yama_sense_parameters[0][0],yama_sense_parameters[0][1]};
 for(unsigned slot=0;slot<4;slot++){
  unsigned object=slot==t->slot?t->hunter:0;
  if(object&&s->object[slot]&&s->object[slot]!=object)sensing_forget_slot(s,slot);
  if(object)s->object[slot]=object;
  FuHunterSensorInput si={0};FuHunterSensorState*ss=&s->sensor[slot];
  si.present=object!=0;si.slot=slot;si.entity_stage=197;si.yaw=i->entry.yaw;
  if(object){
   unsigned area=byte(object+0x1054);si.player_stage=area==7?197:127;
   si.player_action=yama_gu_source_action(object);
   si.flags=yama_gu_target_eligible(MAIN,object,area)?1u:0u;
   float pos[3];for(unsigned k=0;k<3;k++)pos[k]=*(float*)(uintptr_t)(object+0x40+4*k)+(k==0?10110.f:k==2?9809.f:0.f);
   si.excluded=!finite3(pos);
   if(!si.excluded){
    float dx=pos[0]-i->entry.xyz[0],dy=pos[1]-i->entry.xyz[1],dz=pos[2]-i->entry.xyz[2];
    si.distance3d=sq(dx*dx+dy*dy+dz*dz);si.distance_xz=sq(dx*dx+dz*dz);
    si.target_yaw=yama_source_sense_heading(dx,dz);
    in.players[slot].target_y=pos[1];
   }
  }
  si.sense_range=p[5];si.table_timer=yama_sense_timer;
  for(unsigned k=0;k<5;k++)si.notice_range[k]=yama_sense_notice[k];
  for(unsigned k=0;k<4;k++){
   si.sectors[k]=yama_sense_sectors[k];si.bands[k]=yama_sense_bands[profile][k];
   unsigned category=skills_category(i,slot,k+3);
   si.increments[k]=yama_sense_parameters[category][0];si.caps[k]=yama_sense_parameters[category][1];
  }
  ss->mask=s->keep.mask;ss->priority=s->keep.priority[slot];ss->timer=s->keep.timer[slot];
  shen_hunter_sensor_slot(ss,&si);s->keep.mask=ss->mask;s->keep.priority[slot]=ss->priority;s->keep.timer[slot]=ss->timer;
  /* Preserve the sensor's own reset/retain decisions, then execute the
   * original accumulation request. The source VM sees the same +688 cache.
   * Unknown GU activity extensions are reported, never treated as quiet. */
  if(ss->alert_request>=0){
   unsigned flags=object?yama_gu_priority_skills(MAIN,object):0;
   unsigned result=yama_source_alert79(&ss->alert,f[0x6da],f[0x4c1],f[0x4b9],
     object!=0,yama_gu_activity_category79(object),(flags&13u)!=0,
     (unsigned)ss->alert_request,ss->sector);
   (void)result;
  }
  *(int32_t*)(f+0x688+4*slot)=ss->alert;
  FuHunterKeepPlayer*h=&in.players[slot];h->present=si.present;h->flags=si.flags&&!si.excluded;
  h->stage=si.player_stage;h->pose=object?yama_gu_sensing_pose(object):0;
  h->action=si.player_action;
  h->distance_xz=ss->distance_xz;h->target_yaw=ss->target_yaw;
  h->ray_result=1;
 }
 /* First pass asks the source which rays are necessary. No ray service is
  * called for inactive, other-scene or geometrically rejected hunters. */
 next=s->keep;shen_hunter_keep(&next,&in,&plan);s->blocked=s->unavailable=0;
 for(unsigned slot=0;slot<4;slot++)if(plan.requests[slot]&2){
  uint32_t manager=read32(MAIN+0x21270e0),h=s->object[slot];
  if(!manager||!h){s->unavailable|=1u<<slot;continue;}
  float start[4] __attribute__((aligned(16)))={i->entry.xyz[0]-10110.f,i->entry.xyz[1]+100.f,i->entry.xyz[2]-9809.f,0.f};
  float end[4] __attribute__((aligned(16)))={*(float*)(uintptr_t)(h+0x40),plan.ray_target_y[slot],*(float*)(uintptr_t)(h+0x48),0.f};
  typedef unsigned(*Segment)(uint32_t,const float*,const float*,unsigned,void*,void*,unsigned,unsigned);
  unsigned blocked=((Segment)(MAIN+0x1838fc))(manager,start,end,7,0,0,48,0x400)!=0;
  s->rays++;if(blocked)s->blocked|=1u<<slot;in.players[slot].ray_result=blocked;
 }
 next=s->keep;shen_hunter_keep(&next,&in,&plan);s->keep=next;
 FuHunterExpiry expiry={.mask=next.mask,.keep_mask=next.keep_mask,.table_timer=yama_sense_timer};
 for(unsigned slot=0;slot<4;slot++)expiry.timer[slot]=next.timer[slot];
 shen_hunter_expire(&expiry);s->keep.mask=expiry.mask;
 for(unsigned slot=0;slot<4;slot++)s->keep.timer[slot]=expiry.timer[slot];
#ifdef M2_THREAT
maintenance:
 threat_tick(i,r);
#endif
 t->candidate_mask=s->keep.mask;t->policy=2;
 f[0x503]=(uint8_t)s->keep.mask;f[0x513]=(uint8_t)s->keep.keep_mask;
 for(unsigned slot=0;slot<4;slot++){
  *(int16_t*)(f+0x514+2*slot)=(int16_t)s->keep.timer[slot];
  *(int32_t*)(f+0x554+4*slot)=s->keep.priority[slot];
  wf(f,0x658+4*slot,s->sensor[slot].distance3d);
 }
 (void)local;
}
