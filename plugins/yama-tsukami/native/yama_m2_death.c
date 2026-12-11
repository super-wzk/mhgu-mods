/* FU09D1F2D0/09D1F408. GU category11 ENTRY retains sole kill registration.
 * This file replaces its action playback, not its entry/quest bookkeeping.
 * Corpse construction and timers use native A134C/A19F8/ABA9C.
 * No HP writes, synthetic victory, or second 499B8 registration.
 */
typedef struct {
 uint32_t actor,generation,prepared,active,minor,step,ticks,corpse,tail_calls,fault;
} M2Death;
static M2Death death_states[CAPACITY];
static const unsigned yama_death_end_script[4]={21,4,255,0};
static M2Death*death_for(Instance*i){return &death_states[i-runtime.instances];}
EXPORT const M2Death*m2_death(void){return death_states;}
EXPORT unsigned m2_death_size(void){return sizeof(M2Death);}
static void death_created(Instance*i){*death_for(i)=(M2Death){.actor=i->actor,.generation=i->generation};}
static int death_scope(Instance*i){
 return i&&i->status>=SEEDED&&i->binding.attached&&i->body&&
  read32(i->actor+0x1428)==i->body&&byte(i->actor+0x1053)==YAMA_TOWER_CARRIER&&byte(i->actor+0x1054)==7&&
  byte(i->actor+0xb5f4)==19&&byte(i->actor+0xb5f5)==3&&!byte(i->actor+0xb5f7)&&
  (int32_t)read32(i->body+0x370)<=0&&owner_ok(&i->binding,i->actor,i->generation);
}
#include "yama_death_camera75.c"
static int death_prepare(Instance*i){
 M2Death*d=death_for(i);if(d->prepared)return !d->fault;
 if(!death_scope(i))return 0;
#ifdef YAMA_BACK90
 back90_detach(i);
#endif
 d->minor=reaction_for(i)->mode?1:0;
 if(!combat_cancel(i)){d->fault=1;return 0;}
 dust_detach(i);mist_detach(i);storm_detach(i);bugs_detach(i);rage_restore(i);
 reaction_for(i)->air.active=reaction_for(i)->recovery.active=0;
 d->prepared=1;return 1;
}
static int death_anim(Entry*s,uint8_t*f,unsigned clip,unsigned blend){
 int slot=recovery_slot(clip);if(slot<0)return 0;
 recovery_to_pose(s,f);if(blend)s->cache=blend;anim(s,slot);recovery_from_pose(s,f);
 return !s->fault&&!s->pose->fault;
}
static int death_profile_move(void*context,uint8_t*f,const uint32_t a[3]){
 if(a[0]||a[2])return 0;float ss,cc;suction_root_rotation(a[1],&ss,&cc);
 float x=fuf(f,0x240),y=fuf(f,0x244),z=fuf(f,0x248);
 wf(f,0x200,fuf(f,0x200)+cc*x+ss*z);wf(f,0x204,fuf(f,0x204)+y);wf(f,0x208,fuf(f,0x208)-ss*x+cc*z);
 for(unsigned k=0;k<3;k++)wf(f,0x240+4*k,fuf(f,0x240+4*k)+fuf(f,0x250+4*k));
 (void)context;return 1;
}
static int death_source(Instance*i){
 M2Death*d=death_for(i);M1Reaction*r=reaction_for(i);Entry*s=&i->entry;uint8_t*f=(uint8_t*)r->recovery.scratch;
 for(unsigned k=0;k<3;k++)wf(f,0x200+4*k,s->xyz[k]);w32(f,0x1f4,s->yaw);
 if(!yama_sweep_previous(f))return 0;
 recovery_from_pose(s,f);f[0x298]=5;f[0x299]=d->minor;f[0x1d5]=d->step;
 *(uint16_t*)(f+0x2ba)=5;
 if(!d->minor){
  if(d->step==0){
   d->step=1;w32(f,0x414,0);w32(f,0x410,fu32(f,0x410)&~2u);f[0x280]=3;
   if(!death_anim(s,f,63,0))return 0;
   wf(f,0x200,9674.f);wf(f,0x208,10182.f);w32(f,0x1f4,0xc000);
  }else if(d->step==1&&!(s->ch[0].flags&1)){d->step=2;d->corpse=1;w32(f,0x410,fu32(f,0x410)&~1u);}
 }else{
  switch(d->step){
  case 0:d->step=1;f[0x280]=2;w32(f,0x414,1);break;
  case 1:
   w32(f,0x414,fu32(f,0x414)-1);if((int32_t)fu32(f,0x414)>0)break;
   d->step=2;if(!death_anim(s,f,8,0)||!yama_profile_begin(f,10))return 0;
   wf(f,0x200,9674.f);wf(f,0x208,10182.f);w32(f,0x1f4,0xc000);
   wf(f,0x250,0.f);wf(f,0x254,-10.f);wf(f,0x258,0.f);break;
  case 2:case 3:{
   unsigned flags;YamaProfileIO io={i,death_profile_move};if(!yama_profile_tick(f,&io,&flags))return 0;
   if(d->step==2){if(!(s->ch[0].flags&1))d->step=3;break;}
   if(fuf(f,0x204)>fuf(f,0x2cc))break;
   d->step=4;wf(f,0x204,fuf(f,0x2cc));f[0x280]=3;
   if(!death_anim(s,f,9,10))return 0;
   for(unsigned k=0x240;k<0x260;k+=4)w32(f,k,0);break;
  }
  case 4:
   if(s->ch[0].flags&1)break;d->step=5;d->corpse=1;w32(f,0x410,fu32(f,0x410)&~1u);
   if(!death_anim(s,f,63,0))return 0;
   death_camera75_request(i,25,1);break;
  default:break;
  }
 }
 f[0x1d5]=d->step;recovery_to_pose(s,f);s->yaw&=65535;
 for(unsigned k=0;k<2;k++)s->ch[k].speed=2*s->speed_factor;
 whole(s);s->updates++;recovery_from_pose(s,f);d->ticks++;
 r->major=5;r->mode=f[0x280];
 /* Dead mode3 uses FU ground handling; air mode2 retains its profile Y. */
 if(!battle_world(s,f,197))return 0;
 death_camera75_tick(i);
 return !s->fault&&!s->pose->fault;
}
EXPORT int m1_death_dispatch(uint32_t actor){
 /* Native9B2BC selects11/1 at9B52C when body1BA==1 (the adapter's live
  * movement mode), or11/0 at9B548 for the ordinary ground default. Both
  * already passed755B4 kill registration. Other native death variants and
  * removal1A1 remain engine-owned; never register a second kill here. */
 Instance*i=find(actor);if(!death_scope(i)||byte(actor+0x73e0)!=11||byte(actor+0x73e1)>1||byte(i->body+0x1a1))return 0;
 M2Death*d=death_for(i);if(d->fault||!death_prepare(i))return 0;
 if(!d->active){
  d->active=1;uint8_t*f=(uint8_t*)reaction_for(i)->recovery.scratch;
  wf(f,0x4b0,1.f);f[0x4b5]=f[0x4b7]=0;i->entry.speed_factor=1.f;
  i->entry.pending=i->entry.redispatch=i->entry.halt=0;i->tick_credit=0.f;
#ifdef YAMA_POSE82
  pose82_capture(i);
#endif
  death_camera75_request(i,d->minor?24:25,0);
 }
 float delta=*(float*)(uintptr_t)(actor+0x1c);if(!finite(delta)||delta<0)return 0;
 if(delta<=8.f)i->tick_credit+=yama_source_delta(delta);
 while(i->tick_credit>=1.f){i->tick_credit-=1.f;
#ifdef YAMA_POSE82
  pose82_capture(i);
#endif
  if(!death_source(i)){d->fault=2;return 0;}sound74_tick(i);}
 entry_pose_compose(&i->entry);
#ifdef YAMA_POSE82
 if(!pose82_submit(i)){d->fault=3;return 0;}
#else
 if(!entry_binding_write(&i->binding,&i->entry,actor,i->generation)){d->fault=3;return 0;}
#endif
 for(unsigned k=0;k<3;k++){
  float v=i->entry.xyz[k]-(k==0?10110.f:k==2?9809.f:0.f);
  i->requested[k]=v;*(float*)(uintptr_t)(actor+0x40+4*k)=v;*(float*)(uintptr_t)(i->body+0x40+4*k)=v;
 }*(uint32_t*)(uintptr_t)(i->body+0x54)=i->entry.yaw;
 if(d->corpse){((void(*)(uint32_t,const void*,unsigned))(MAIN+0xa134c))(actor,yama_death_end_script,0);d->tail_calls++;}
 return 1;
}
/* Source corpse descriptor09D28F20: bone2 -> GU0, count5,radius1560,
 * flags1 uses original groundY. Shared DTP bytes are never modified. */
EXPORT unsigned m2_death_corpse(uint32_t actor,unsigned(*original)(uint32_t)){
 Instance*i=find(actor);if(!death_scope(i)||!death_for(i)->corpse||byte(actor+0x73e0)!=11)return original(actor);
 uint32_t old=read32(actor+0x75f0);if(!old)return original(actor);
 uint8_t view[0x90] __attribute__((aligned(4)));for(unsigned k=0;k<sizeof(view);k++)view[k]=byte(old+k);
 struct {uint8_t kind,count,pad[2];float radius;uint8_t b8,joint,b10,b11;} point={0,5,{0,0},1560.f,0,0,0,0};
 *(uint32_t*)(view+0x6c)=(uint32_t)(uintptr_t)&point;view[0x8e]=1;
 *(uint32_t*)(uintptr_t)(actor+0x75f0)=(uint32_t)(uintptr_t)view;
 unsigned handle=((unsigned(*)(uint32_t,unsigned,unsigned,unsigned))(MAIN+0xaba9c))(actor,0,1,0);
 *(uint32_t*)(uintptr_t)(actor+0x75f0)=old;*(uint32_t*)(uintptr_t)(i->body+0x5d38)=handle;return handle;
}
/* FU condition2B8 controls the single body push sphere. Other shapes retain
 * their original effective flags, including nonblocking long tentacles. */
EXPORT unsigned m2_push_flags(uint32_t actor,uint32_t record,unsigned flags){
 Instance*i=find(actor);if(!i||(i->status!=RUNNING&&i->status!=HANDOFF)||i->reason||!owner_ok(&i->binding,actor,i->generation))return flags;
 uint32_t res=read32(actor+0x75cc),data=res?read32(res+0x64):0;
 if(!data||record!=data+16||flags!=0x180)return flags;
 const uint8_t*f=(const uint8_t*)reaction_for(i)->recovery.scratch;
 return (f[0x2b8]&1)?flags:flags&~0x80u;
}
