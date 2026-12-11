/* Continuous FU3/0 and3/2 player. No native GU spawns/effects/hits claimed.
 * Motion09AC8DF8 is a local-velocity transform, NOT targeting/turning.
 * Supported source attitude: zero pitch/roll, arbitrary yaw and actor scale.
 * Root transform includes scale; the velocity transform does not. */
#ifndef YAMA_RELEASE_EXTERNAL_CORE
#include "yama_fu_suction_player.c"
#endif
#include "yama_fu_hold38.c"
typedef struct {
 YamaAttackPlayer base;
 uint32_t count,unhandled;
 YamaBugEvent events[6];
} YamaReleasePlayer;
#ifndef YAMA_RELEASE_ROOT_SCALE_STORE
#define YAMA_RELEASE_ROOT_SCALE_STORE(s,f) do{for(unsigned k=0;k<3;k++)(s)->suction_root_scale[k]=ap_float(f,0x220+4*k);}while(0)
#endif
/* Synchronous factory boundary: invoked at source09ADA830, BEFORE whole().
 * The provider must use the current source-time bone cache, not compose a new
 * pose here. Return1 means the request was consumed, including offscene or
 * allocation failure. Return0 is an adapter fault; never retry that tick.
 * Species census is separate and remains fixed at entry. A consumed request
 * is not a claim that a GU actor was created. Providers may not reenter player.
 */
typedef struct {
 void*context;
 int(*spawn)(void*context,const Entry*entry,const uint8_t*source);
} YamaReleaseIO;
typedef struct {Entry*s;YamaReleasePlayer*r;YamaBugOutput*q;const int32_t*species;const YamaReleaseIO*io;} ReleaseContext;
static int rp_species(void*ctx,unsigned i){return ((ReleaseContext*)ctx)->species[i];}
static void rp_event(void*opaque,uint8_t*f,const YamaBugEvent*e){
 ReleaseContext*c=opaque;Entry*s=c->s;YamaReleasePlayer*r=c->r;
 if(r->count>=6){c->q->fault=1;return;}
 r->events[r->count++]=*e;
 if(e->kind==YAMA_BUG_ANIMATION){
  int slot=ap_slot(e->a);if(slot<0){c->q->fault=1;return;}
  sp_to_pose(s,f);anim(s,slot);ap_sync(s,f);
 }else if(e->kind==YAMA_BUG_MOTION){
  float ss,cc;suction_root_rotation(ap_word(f,0x1f4),&ss,&cc);
  float x=ap_float(f,0x240),y=ap_float(f,0x244),z=ap_float(f,0x248);
  ap_wf(f,0x200,ap_float(f,0x200)+(cc*x+ss*z));
  ap_wf(f,0x204,ap_float(f,0x204)+y);
  ap_wf(f,0x208,ap_float(f,0x208)+(-ss*x+cc*z));sp_to_pose(s,f);
 }else if(e->kind==YAMA_BUG_SPAWN){
  if(c->io){
   if(!c->io->spawn||!c->io->spawn(c->io->context,s,f))c->q->fault=1;
  }else r->unhandled|=1u<<YAMA_BUG_SPAWN;
 }
 else if(e->kind==YAMA_BUG_ACTION){
  sp_to_pose(s,f);YamaAttackOutput q={0};AttackPlayerContext ac={s,&r->base,0,&q};
  YamaAttackEvent ae={YAMA_ATTACK_ACTION,e->a,e->b,e->c};ap_event(&ac,f,&ae);
  if(q.fault)c->q->fault=1;
 }else c->q->fault=1;
}
__attribute__((visibility("default"))) unsigned release_player_size(void){return sizeof(YamaReleasePlayer);}
__attribute__((visibility("default"))) int release_player_init(Entry*s,YamaReleasePlayer*r,const uint8_t*f){
 if(!s||!s->pose||s->fault||s->pose->fault||!r||r->base.active||!f||((uintptr_t)f&3)||
  f==(uint8_t*)r||f[0x1e8]!=58||f[0x298]!=3||(f[0x299]!=0&&f[0x299]!=2)||
  f[0x1d5]||f[0x4b5]||f[0x4b8]||f[0x769]||f[0x6db]>1||
  ap_word(f,0x1f0)||ap_word(f,0x1f8)||(ap_word(f,0x638)&0x80)||(ap_word(f,0x288)&0x20000))return 0;
 unsigned slot=f[0x299]==0?49:38;
 if(ap_slot(1)!=0||ap_slot(slot)<0||ap_slot(slot+1)<0)return 0;
 *r=(YamaReleasePlayer){0};for(unsigned k=0;k<512;k++)r->base.scratch[k]=((const uint32_t*)f)[k];
 YAMA_RELEASE_ROOT_SCALE_STORE(s,f);
 r->base.active=1;sp_to_pose(s,(uint8_t*)r->base.scratch);
 s->decel=0;s->rng=*(uint16_t*)(f+0x322);s->variant=f[0x7d8];return 1;
}
__attribute__((visibility("default"))) void release_player_cancel(YamaReleasePlayer*r){
 if(r){attack_player_cancel(&r->base);r->count=r->unhandled=0;}
}
__attribute__((visibility("default"))) int release_player_tick_io(Entry*s,YamaReleasePlayer*r,const int32_t*species,const YamaReleaseIO*io){
 if(!s||!s->pose||s->fault||s->pose->fault||!r||!r->base.active||r->base.fault||!pose_external_frames)return 0;
 uint8_t*f=(uint8_t*)r->base.scratch;r->count=r->unhandled=0;
 if(f[0x298]!=3||(s->minor!=0&&s->minor!=2)||f[0x299]!=s->minor||s->pending||
 f[0x4b8]||f[0x769]||ap_word(f,0x1f0)||ap_word(f,0x1f8)||(!s->minor&&!species))return ap_fail(&r->base,1);
 ap_sync(s,f);YamaBugOutput q={0};ReleaseContext c={s,r,&q,species,io};
 q.context=&c;q.species=rp_species;q.dispatch=rp_event;
 /* Direct branches keep this static NSO position independent. An exported
  * function-pointer choice may become an absolute linker table in rodata. */
 if(!(s->minor?yama_hold38_tick(f,&q):yama_bug_tick(f,&q)))return ap_fail(&r->base,2);
 if(f[0x4b7]&&!r->base.returned&&!(s->minor?yama_hold38_tick(f,&q):yama_bug_tick(f,&q)))return ap_fail(&r->base,2);
 f[0x4b7]=0;sp_to_pose(s,f);
 for(unsigned k=0;k<2;k++)s->ch[k].speed=2.f*s->speed_factor;
 whole(s);ap_sync(s,f);r->base.ticks++;s->updates++;
 if(s->fault||s->pose->fault)return ap_fail(&r->base,3);
 if(r->base.returned)r->base.active=0;return 1;
}
/* Existing offline caller retains unresolved-output semantics. */
__attribute__((visibility("default"))) int release_player_tick(Entry*s,YamaReleasePlayer*r,const int32_t*species){
 return release_player_tick_io(s,r,species,0);
}
