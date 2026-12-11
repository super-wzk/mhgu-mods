/* Continuous local playback for the remaining seven FU attack entries.
 * Outer events, body/world collision, native effect entities and natural choice
 * remain caller-owned; call outer events once AFTER this local tick. No GU ABI.
 * Synchronous contact/world/action services may not defer scratch mutations.
 * Normal air return uses the proven Entry idle adapter; ground return remains
 * an explicit service so it cannot accidentally enter the midair initializer.
 */
#ifndef YAMA_REMAINING_EXTERNAL_CORE
#include "yama_fu_suction_player.c"
#endif
/* The standalone controller predates inclusion in the shared player TU. */
#define emit yr_emit
#define finish yr_finish
#define playing yr_playing
#define crossing yr_crossing
#define begin yr_begin
#define clamp yr_clamp
#define rotation yr_rotation
#define hold yr_hold
#define ground yr_ground
#include "yama_fu_remaining_attacks.c"
#undef emit
#undef finish
#undef playing
#undef crossing
#undef begin
#undef clamp
#undef rotation
#undef hold
#undef ground
#undef U
#undef H
#undef F
#undef I
#undef CALL
#undef SERVICE
#undef ANIM
#include "yama_fu_attack_motion.c"
typedef struct {
 void*context;const YamaAttackIO*contact;
 int(*service)(void*,Entry*,uint8_t*,const YamaRemainingEvent*);
} YamaRemainingIO;
typedef struct {YamaAttackPlayer base;uint32_t count;YamaRemainingEvent events[16];} YamaRemainingPlayer;
typedef struct {Entry*s;YamaRemainingPlayer*r;const YamaRemainingIO*io;} RemainingContext;
static int ymp_move(void*ctx,uint8_t*f,const uint32_t a[3]){
 RemainingContext*c=ctx;if(a[0]||a[2])return 0;
 float ss,cc;suction_root_rotation(a[1],&ss,&cc);
 float x=ap_float(f,0x240),y=ap_float(f,0x244),z=ap_float(f,0x248);
 ap_wf(f,0x200,ap_float(f,0x200)+(cc*x+ss*z));
 ap_wf(f,0x204,ap_float(f,0x204)+y);
 ap_wf(f,0x208,ap_float(f,0x208)+(-ss*x+cc*z));
 for(unsigned k=0;k<3;k++)ap_wf(f,0x240+4*k,ap_float(f,0x240+4*k)+ap_float(f,0x250+4*k));
 sp_to_pose(c->s,f);return 1;
}
static int ymp_ground_request(Entry*s,uint8_t*f,unsigned major,unsigned minor,unsigned pending){
 if(!((major==0&&minor==1)||(major==2&&minor==9)))return 0;
 f[0x2b8]|=1;if(major==2)f[0x7d8]=0;ap_wf(f,0x4b0,1.f);
 *(uint16_t*)(f+0x322)=0x5321;f[0x769]=0;
 f[0x298]=major;f[0x299]=minor;f[0x1d5]=f[0x1d6]=f[0x1d7]=0;
 for(unsigned k=0;k<4;k++){f[0x1a8+k]=0;*(uint16_t*)(f+0x1b0+2*k)=0;*(uint16_t*)(f+0x1b8+2*k)=0;}
#ifdef YAMA_ACTION_ELAPSED
 *(uint32_t*)(f+0x3f4)=YAMA_ACTION_ELAPSED(s);
#else
 *(uint32_t*)(f+0x3f4)=(uint32_t)((int16_t)s->starts[0]-ab((float)s->blends[0]));
#endif
 *(uint32_t*)(f+0x288)&=0x100100;*(uint32_t*)(f+0x28c)=0;
 f[0x4b5]=pending;f[0x4b7]=1;sp_to_pose(s,f);s->decel=0;s->rng=0x5321;s->variant=f[0x7d8];return 1;
}
static int ymp_event(void*ctx,uint8_t*f,const YamaRemainingEvent*e){
 RemainingContext*c=ctx;Entry*s=c->s;YamaRemainingPlayer*r=c->r;
 if(r->count>=16)return 0;r->events[r->count++]=*e;unsigned flags;
 switch(e->kind){
 case YR_ANIMATION:{int slot=ap_slot(e->a);if(slot<0)return 0;sp_to_pose(s,f);anim(s,slot);ap_sync(s,f);return !s->fault&&!s->pose->fault;}
 case YR_PROFILE_INIT:return yama_profile_begin(f,e->a);
 case YR_PROFILE_UPDATE:{YamaProfileIO io={c,ymp_move};return yama_profile_tick(f,&io,&flags);}
 case YR_ROTATION_CURVE:{int ok=yama_rotation_curve(f,e->a,&flags);sp_to_pose(s,f);return ok;}
 case YR_HEIGHT_INIT:return yama_suction_tower_motion_begin(f,(int)e->a,(int)e->b,e->value);
 case YR_HEIGHT_UPDATE:{int ok=yama_suction_motion_tick(f);sp_to_pose(s,f);return ok;}
 case YR_CONTACT_INIT:case YR_CONTACT_UPDATE:
  return c->io&&c->io->contact&&attack_player_contacts(s,&r->base,c->io->contact,e->kind==YR_CONTACT_INIT);
 case YR_FALL:
  for(unsigned k=0;k<3;k++)ap_wf(f,0x240+4*k,ap_float(f,0x240+4*k)+ap_float(f,0x250+4*k));
  for(unsigned k=0;k<3;k++)ap_wf(f,0x200+4*k,ap_float(f,0x200+4*k)+ap_float(f,0x240+4*k));
  sp_to_pose(s,f);return 1;
 case YR_ACTION:
  if(e->a==2&&e->b==0&&e->c==0){
   sp_to_pose(s,f);YamaAttackOutput q={0};AttackPlayerContext ac={s,&r->base,0,&q};
   YamaAttackEvent ae={YAMA_ATTACK_ACTION,2,0,0};ap_event(&ac,f,&ae);return !q.fault;
  }
  if(e->a==0&&e->b==1&&e->c==0){
   if(!ymp_ground_request(s,f,0,1,1))return 0;
   /*09D20540 immediate ground-idle redispatch, before this tick's whole. */
   f[0x1d5]=1;*(uint32_t*)(f+0x410)&=~2u;f[0x280]=0;sp_to_pose(s,f);
   int slot=ap_slot(1);if(slot<0)return 0;anim(s,slot);ap_sync(s,f);s->redispatch=0;
   r->base.returned=1;return !s->fault&&!s->pose->fault;
  }
  /* Other ground transitions remain an explicit caller service. */
  if(!c->io||!c->io->service||!c->io->service(c->io->context,s,f,e))return 0;
  r->base.returned=1;return 1;
 default:return c->io&&c->io->service&&c->io->service(c->io->context,s,f,e);
 }
}
static int ymp_minor(unsigned m){return m==1||m==2||m==7||m==8||m==9||m==15||m==16;}
__attribute__((visibility("default"))) unsigned remaining_player_size(void){return sizeof(YamaRemainingPlayer);}
__attribute__((visibility("default"))) int remaining_player_init(Entry*s,YamaRemainingPlayer*r,const uint8_t*f){
 if(!s||!s->pose||s->fault||s->pose->fault||!r||r->base.active||!f||((uintptr_t)f&3)||
  f==(uint8_t*)r||f[0x1e8]!=58||f[0x298]!=3||!ymp_minor(f[0x299])||f[0x1d5]||f[0x4b5]||
  f[0x6db]>1||f[0x4b8]||f[0x769]||ap_word(f,0x1f0)||ap_word(f,0x1f8)||
  (ap_word(f,0x638)&0x80)||(ap_word(f,0x288)&0x20000))return 0;
 static const unsigned slots[]={1,36,37,38,39,46,47,48,51,52,53,54};
 for(unsigned k=0;k<sizeof(slots)/sizeof(*slots);k++)if(ap_slot(slots[k])<0)return 0;
 *r=(YamaRemainingPlayer){0};for(unsigned k=0;k<512;k++)r->base.scratch[k]=((const uint32_t*)f)[k];
#ifndef YAMA_REMAINING_EXTERNAL_CORE
 for(unsigned k=0;k<3;k++)s->suction_root_scale[k]=ap_float(f,0x220+4*k);
#else
 for(unsigned k=0;k<3;k++)if(ap_float(f,0x220+4*k)!=1.f)return ap_fail(&r->base,8);
#endif
 r->base.active=1;sp_to_pose(s,(uint8_t*)r->base.scratch);s->decel=0;s->rng=*(uint16_t*)(f+0x322);s->variant=f[0x7d8];return 1;
}
/* Consume the actual deep0[11] successor once, on the next script tick. */
__attribute__((visibility("default"))) int remaining_player_rise(Entry*s,YamaRemainingPlayer*r){
 if(!s||!r||r->base.active||!r->base.returned||r->base.fault||ap_slot(2)<0)return 0;
 uint8_t*f=(uint8_t*)r->base.scratch;
 if(f[0x298]!=0||f[0x299]!=1||!f[0x4b5]||f[0x280]!=0)return 0;
 if(!ymp_ground_request(s,f,2,9,0))return 0;r->base.active=1;r->base.returned=0;return 1;
}
__attribute__((visibility("default"))) void remaining_player_cancel(YamaRemainingPlayer*r){
 if(r){attack_player_cancel(&r->base);r->count=0;}
}
__attribute__((visibility("default"))) int remaining_player_tick(Entry*s,YamaRemainingPlayer*r,const YamaRemainingIO*io){
 if(!s||!s->pose||s->fault||s->pose->fault||!r||!r->base.active||r->base.fault||!pose_external_frames)return 0;
 uint8_t*f=(uint8_t*)r->base.scratch;r->count=0;ap_outputs(&r->base);
 if(!((f[0x298]==3&&ymp_minor(s->minor))||(f[0x298]==2&&s->minor==9))||f[0x299]!=s->minor||s->pending||f[0x4b8]||f[0x769])return ap_fail(&r->base,1);
 ap_sync(s,f);YamaRemainingOutput q={0};RemainingContext ctx={s,r,io};q.context=&ctx;q.dispatch=ymp_event;
 if(!yama_remaining_tick(f,&q))return ap_fail(&r->base,2);
 if(f[0x4b7]&&!r->base.returned&&!yama_remaining_tick(f,&q))return ap_fail(&r->base,2);
 f[0x4b7]=0;sp_to_pose(s,f);
 /*09AC67D0 clears the high angle half after control, before whole/root. Keep
  * full wrapped additions visible to synchronous services earlier this tick. */
 s->yaw&=65535u;
 for(unsigned k=0;k<2;k++)s->ch[k].speed=2.f*s->speed_factor;
 whole(s);ap_sync(s,f);r->base.ticks++;s->updates++;
 if(s->fault||s->pose->fault)return ap_fail(&r->base,3);
 if(r->base.returned)r->base.active=0;return 1;
}
