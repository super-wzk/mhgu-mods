/* Independent special-action pose player, PRIVATE FU layout and Entry only.
 * Uses immutable slots40..45, real clocks/root sampling and synchronous height
 * motion. No GU hunter hit or capture object is created by this player.
 * Source effects/capture/damage requests are ordered outputs with explicit
 * unhandled bits. Consumer must implement them before claiming playable combat.
 * Target yaw is a supplied source-helper result; natural targeting is external.
 * Action3 acceptance supports the audited local context,6db1/4b8=0,arg4 path.
 * The6db0 path preserves source request rejection and later retry.
 * Outer09D20660/auxiliary visuals and source world collision are NOT executed.
 */
/* Private opt-in profile: source actor scale belongs to this Entry instance.
 * Default Entry builds retain their previous layout and root transform. */
#ifndef YAMA_SUCTION_EXTERNAL_CORE
#include "yama_fu_suction_numeric.h"
#include "yama_suction_root_data.h"
#define ENTRY_ROOT_VALUE(slot,frame,k) (suction_roots[suction_root_offsets[recovery_slots[slot]]+(frame)][k])
#define ENTRY_ROOT_ROTATION(yaw,ss,cc) suction_root_rotation(yaw,ss,cc)
#define YAMA_ACTION_ELAPSED(s) suction_action_elapsed((s)->starts[0],(s)->blends[0])
#define ENTRY_ROOT_SCALE_STATE float suction_root_scale[3];
#define ENTRY_ROOT_SCALE(s,k) ((s)->suction_root_scale[k])
#define ENTRY_ROOT_SCALE_INIT(s) do{for(unsigned k=0;k<3;k++)(s)->suction_root_scale[k]=1.f;}while(0)
#include "yama_fu_attack_player.c"
#endif
#include "yama_fu_suction_prelude.c"
typedef struct {
 YamaAttackPlayer base;
 uint32_t count,unhandled,transitions;
 YamaSuctionEvent events[8];
} YamaSuctionPlayer;
typedef struct {Entry*s;YamaSuctionPlayer*r;YamaSuctionOutput*q;unsigned target_yaw;} SuctionPlayerContext;
static int sp_minor(unsigned minor){return (minor>=12&&minor<=14)||minor==17||minor==18;}
static void sp_to_pose(Entry*s,uint8_t*f){
 for(unsigned k=0;k<3;k++)s->xyz[k]=ap_float(f,0x200+4*k);
 s->yaw=ap_word(f,0x1f4);s->minor=f[0x299];s->step=f[0x1d5];
 s->pending=f[0x4b5];s->speed_factor=ap_float(f,0x4b0);
}
static void sp_fail(SuctionPlayerContext*c,unsigned fault){c->q->fault=1;ap_fail(&c->r->base,fault);}
static int sp_pred(void*opaque,uint8_t*f,unsigned kind,unsigned frame){
 (void)f;SuctionPlayerContext*c=opaque;Clock*p=&c->s->ch[0];
 if(kind==YAMA_SUCTION_CROSS)return ap_crosses(p,(float)frame);
 if(kind==YAMA_SUCTION_REACHED)return !p->mode&&(float)frame<=p->pos;
 if(kind==YAMA_SUCTION_TARGET_YAW)return (int)c->target_yaw;
 sp_fail(c,6);return 0;
}
static void sp_event(void*opaque,uint8_t*f,const YamaSuctionEvent*e){
 SuctionPlayerContext*c=opaque;Entry*s=c->s;YamaSuctionPlayer*r=c->r;
 if(r->count>=8){sp_fail(c,7);return;}
 r->events[r->count++]=*e;
 if(e->kind==YAMA_SUCTION_ANIMATION){
  int slot=ap_slot(e->a);if(slot<0){sp_fail(c,2);return;}
  sp_to_pose(s,f);anim(s,slot);ap_sync(s,f);
 }else if(e->kind==YAMA_SUCTION_MOTION_BEGIN){
  union{uint32_t bits;float f;} value={e->c};
  if(!yama_suction_tower_motion_begin(f,(int32_t)e->a,(int32_t)e->b,value.f))sp_fail(c,3);
 }else if(e->kind==YAMA_SUCTION_MOTION_TICK){
  if(!yama_suction_motion_tick(f)){sp_fail(c,3);return;}
  sp_to_pose(s,f);
 }else if(e->kind==YAMA_SUCTION_ACTION){
  if(e->a==2&&e->b==0&&e->c==0){
   sp_to_pose(s,f);
   YamaAttackOutput q={0};AttackPlayerContext ac={s,&r->base,0,&q};
   YamaAttackEvent ae={YAMA_ATTACK_ACTION,2,0,0};ap_event(&ac,f,&ae);
   if(q.fault){sp_fail(c,4);return;}r->transitions++;
  }else if(e->a==3&&(e->b==17||e->b==18)&&e->c==4){
   f[0x2b8]|=1;
   if(!f[0x6db])return; /* Original09D1AC88 rejects arg4 here. */
   if(f[0x6db]!=1||f[0x4b8]){sp_fail(c,4);return;}
   f[0x7d8]=0;*(float*)(f+0x4b0)=1.f;
   *(uint16_t*)(f+0x322)=0x5321;f[0x769]=0;
   f[0x298]=3;f[0x299]=(uint8_t)e->b;f[0x1d5]=f[0x1d6]=f[0x1d7]=0;
   for(unsigned i=0;i<4;i++){f[0x1a8+i]=0;*(uint16_t*)(f+0x1b0+2*i)=0;*(uint16_t*)(f+0x1b8+2*i)=0;}
   int blend=(int16_t)s->blends[0];if(blend<0)blend=(int16_t)-blend;
   *(uint32_t*)(f+0x3f4)=(uint32_t)((int16_t)s->starts[0]-blend);
   *(uint32_t*)(f+0x288)&=0x100100;*(uint32_t*)(f+0x28c)=0;f[0x4b7]=1;
   sp_to_pose(s,f);s->rng=0x5321;s->variant=0;s->decel=0;r->transitions++;
  }else sp_fail(c,4);
 }else if(e->kind==YAMA_SUCTION_OBJECT||e->kind==YAMA_SUCTION_CAPTURE||e->kind==YAMA_SUCTION_ATTACK){
  r->unhandled|=1u<<e->kind;
 }else sp_fail(c,6);
}
__attribute__((visibility("default"))) unsigned suction_player_size(void){return sizeof(YamaSuctionPlayer);}
__attribute__((visibility("default"))) int suction_player_init(Entry*s,YamaSuctionPlayer*r,const uint8_t*f){
 if(!s||!s->pose||s->fault||s->pose->fault||!r||r->base.active||!f||((uintptr_t)f&3)||
    f==(uint8_t*)r||f[0x1e8]!=58||*(uint16_t*)(f+0x29a)!=197||f[0x298]!=3||!sp_minor(f[0x299])||
    f[0x1d5]||f[0x4b5]||f[0x6db]>1||f[0x4b8]||f[0x769]||(ap_word(f,0x638)&0x80)||(ap_word(f,0x288)&0x20000))return 0;
 if(ap_slot(1)!=0)return 0;
 for(unsigned slot=40;slot<=45;slot++)if(ap_slot(slot)<0)return 0;
 *r=(YamaSuctionPlayer){0};for(unsigned i=0;i<512;i++)r->base.scratch[i]=((const uint32_t*)f)[i];
#ifndef YAMA_SUCTION_EXTERNAL_CORE
 for(unsigned k=0;k<3;k++)s->suction_root_scale[k]=ap_float(f,0x220+4*k);
#else
 /* Existing live Entry ABI has unit actor scale. Reject other scales;
  * do not silently discard the standalone player's scale contract. */
 for(unsigned k=0;k<3;k++)if(ap_float(f,0x220+4*k)!=1.f)return ap_fail(&r->base,8);
#endif
 r->base.active=1;sp_to_pose(s,(uint8_t*)r->base.scratch);s->decel=0;s->rng=*(uint16_t*)(f+0x322);s->variant=f[0x7d8];
 return 1;
}
__attribute__((visibility("default"))) void suction_player_cancel(YamaSuctionPlayer*r){
 if(!r)return;attack_player_cancel(&r->base);r->count=r->unhandled=0;
 for(unsigned i=0;i<8;i++)r->events[i]=(YamaSuctionEvent){0};
}
__attribute__((visibility("default"))) int suction_player_tick(Entry*s,YamaSuctionPlayer*r,unsigned target_yaw){
 if(!s||!s->pose||s->fault||s->pose->fault||!r||!r->base.active||r->base.fault||!pose_external_frames)return 0;
 uint8_t*f=(uint8_t*)r->base.scratch;r->count=r->unhandled=0;
 if(f[0x298]!=3||!sp_minor(s->minor)||f[0x299]!=s->minor||s->pending||f[0x4b8]||f[0x769])return ap_fail(&r->base,1);
 ap_sync(s,f);YamaSuctionOutput q={0};SuctionPlayerContext ctx={s,r,&q,target_yaw};q.context=&ctx;q.predicate=sp_pred;q.dispatch=sp_event;
 if(!yama_suction_control_tick(f,&q))return ap_fail(&r->base,r->base.fault?r->base.fault:5);
 if(f[0x4b7]&&!r->base.returned){
  if(!yama_suction_control_tick(f,&q))return ap_fail(&r->base,r->base.fault?r->base.fault:5);
 }
 f[0x4b7]=0;sp_to_pose(s,f);
 for(unsigned i=0;i<2;i++)s->ch[i].speed=2.f*s->speed_factor;
 whole(s);ap_sync(s,f);r->base.ticks++;s->updates++;
 if(s->fault||s->pose->fault)return ap_fail(&r->base,5);
 if(r->base.returned)r->base.active=0;
 return 1;
}
