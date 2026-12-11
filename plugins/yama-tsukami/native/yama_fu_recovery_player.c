/* Independent recovery controls + source pose player, normal local context.
 * Private FU-layout memory only. Initial accepted action is caller-supplied.
 * No GU damage hook, world query, effect spawning or runtime asset loader.
 * Later scripts stop at the first returned idle; no guessed combat behavior.
 */
#include "yama_m1_binding.c"
#define YAMA_FALL_LIVE_EVENTS 1
#include "yama_fu_fall.c"
#include "yama_fu_world.c"
#include "yama_fu_sweep.c"
typedef struct {
 uint32_t scratch[0x800/4];
 uint32_t active,returned,ticks,resets,impacts,transitions,fault,world_ticks,sweep_enabled,sweep_ticks;
} YamaRecoveryPlayer;

__attribute__((visibility("default"))) int recovery_player_enable_sweep(YamaRecoveryPlayer*r){
 if(!r||!r->active||r->ticks||r->fault)return 0;
 uint8_t*f=(uint8_t*)r->scratch;YamaSweepQuery q;
 if(!yama_sweep_prepare(f,*(uint16_t*)(f+0x29a),0,&q))return 0;
 r->sweep_enabled=1;return 1;
}
__attribute__((visibility("default"))) int recovery_player_sweep_query(YamaRecoveryPlayer*r,unsigned scene,unsigned flags,YamaSweepQuery*q){
 if(!r||!r->sweep_enabled||r->fault||!r->ticks||r->sweep_ticks==r->ticks||(!r->active&&!r->returned))return 0;
 return yama_sweep_prepare((uint8_t*)r->scratch,scene,flags,q);
}
__attribute__((visibility("default"))) int recovery_player_sweep(Entry*s,YamaRecoveryPlayer*r,const YamaSweepQuery*q,const YamaSweepResult*result){
 if(!s||!r||!r->sweep_enabled||r->fault||!r->ticks||r->sweep_ticks==r->ticks||(!r->active&&!r->returned))return 0;
 uint8_t*f=(uint8_t*)r->scratch;
 if(!yama_sweep_apply(f,q,result))return 0;
 for(int i=0;i<3;i++)s->xyz[i]=fuf(f,0x200+4*i);
 r->sweep_ticks=r->ticks;return 1;
}

/* Finish the same update after an explicit ground query. The query does not
 * mutate GU memory. It must also finish the tick that returned to idle. */
__attribute__((visibility("default"))) int recovery_player_ground(Entry*s,YamaRecoveryPlayer*r,const YamaGroundResult*q){
 if(!s||!r||r->fault||!r->ticks||r->world_ticks==r->ticks||(!r->active&&!r->returned))return 0;
 if(r->sweep_enabled&&r->sweep_ticks!=r->ticks)return 0;
 uint8_t*f=(uint8_t*)r->scratch;
 if(!yama_world_after_ground(f,q))return 0;
 for(int i=0;i<3;i++)s->xyz[i]=fuf(f,0x200+4*i);
 r->world_ticks=r->ticks;
 return 1;
}
typedef struct {Entry *entry;YamaRecoveryPlayer *player;} RecoveryContext;
static int recovery_slot(unsigned slot){
 for(unsigned i=0;i<M1_POSE_SLOT_COUNT;i++)if(recovery_slots[i]==slot)return i;
 return -1;
}
static void recovery_to_pose(Entry*s,uint8_t*f){
 for(int i=0;i<3;i++)s->xyz[i]=fuf(f,0x200+4*i);
 s->yaw=fu32(f,0x1f4);s->minor=f[0x299];s->step=f[0x1d5];
 s->speed_factor=fuf(f,0x4b0);s->pending=f[0x4b5];s->phase=f[0x790];
}
static void recovery_from_pose(Entry*s,uint8_t*f){
 for(int i=0;i<3;i++)wf(f,0x200+4*i,s->xyz[i]);
 wf(f,0x90,s->ch[0].pos);wf(f,0x94,s->ch[0].speed);
 *(uint16_t*)(f+0xbc)=(uint16_t)s->ch[0].flags;
 f[0xbe]=(uint8_t)s->ch[0].mode;
 *(uint16_t*)(f+0x324)=(uint16_t)(1000+recovery_slots[s->ch[0].slot]);
}
static int recovery_target(unsigned major,unsigned minor){
 return (major==0&&minor>=1&&minor<=4)||(major==2&&(minor==0||minor==1||minor==18))||
        (major==4&&(minor<=1||minor==8||minor==13||minor==14));
}
static int recovery_request(Entry*s,YamaRecoveryPlayer*r,unsigned major,unsigned minor,unsigned arg){
 uint8_t*f=(uint8_t*)r->scratch;
 if(!recovery_target(major,minor)||f[0x6db]>1||arg>4||f[0x4b8]){r->fault=2;return 0;}
 /* Accepted local-transition adapter, not the complete09d1ac28 gate.
  * Original09d1ac80..88 REJECTS arg3/4 with6db==0. Full native recovery
  * comparisons use6db==1,4b8==0 (09ad10a8 is then a no-op), followed by
  * context-bit0 route09ac88ac ->09ac88e8. The private live scratch keeps
  * 6db==0 and explicitly submits this accepted transition here; its bit
  * is not evidence that FU accepts arg4 under that same raw context. */
 if(!(major==4&&(minor==0||minor==14)))f[0x2b8]|=1;
 if(!((major==0&&minor==1)||(major==2&&minor==0)))f[0x7d8]=0;
 wf(f,0x4b0,1);
 if(major==0&&minor==2)f[0x2b8]=0;
 if((major==0&&minor==4)||(major==2&&minor==18))f[0x7d4]=2;
 /* Tested profile uses50c=0,542!=ff:2/1 is not redirected to2/0. */
 if(major==2&&minor==1&&*(uint16_t*)(f+0x50c)==0&&f[0x542]==255){r->fault=3;return 0;}
 *(uint16_t*)(f+0x322)=0x5321;f[0x769]=0;
 f[0x298]=major;f[0x299]=minor;f[0x1d5]=f[0x1d6]=f[0x1d7]=0;
 for(int i=0;i<4;i++){f[0x1a8+i]=0;*(uint16_t*)(f+0x1b0+2*i)=0;*(uint16_t*)(f+0x1b8+2*i)=0;}
 w32(f,0x3f4,(int16_t)s->starts[0]-(s->blends[0]<0?-s->blends[0]:s->blends[0]));
 w32(f,0x288,fu32(f,0x288)&0x100100);w32(f,0x28c,0);f[0x4b7]=1;
 r->transitions++;recovery_to_pose(s,f);s->decel=0;s->rng=0x5321;
 return 1;
}
static void recovery_event(void*opaque,const YamaFallEvent*e){
 RecoveryContext*c=opaque;Entry*s=c->entry;YamaRecoveryPlayer*r=c->player;uint8_t*f=(uint8_t*)r->scratch;
 if(r->fault)return;
 if(e->kind==FALL_ANIMATION){
  int slot=recovery_slot(e->a);if(slot<0){r->fault=4;return;}
  recovery_to_pose(s,f);anim(s,slot);recovery_from_pose(s,f);
 }else if(e->kind==FALL_RESET_SCRIPT){
  f[0x4b5]=0;w32(f,0x4cc,0x09d27648);f[0x520]=0;w32(f,0x4e8,0);
  s->pending=0;s->pc=0x09d27648;s->level=0;s->root_index=1;s->return_pc=0;r->resets++;
 }else if(e->kind==FALL_ACTION)recovery_request(s,r,e->a,e->b,e->c);
 else if(e->kind==FALL_IMPACT)r->impacts++;
 else r->fault=5;
}
static void recovery_dispatch(Entry*s,YamaRecoveryPlayer*r){
 uint8_t*f=(uint8_t*)r->scratch;
 if((f[0x298]==0&&f[0x299]==1)||(f[0x298]==2&&f[0x299]==0)){
  if(f[0x1d5]!=0){r->fault=6;return;}
  f[0x1d5]=1;w32(f,0x410,fu32(f,0x410)&~2u);f[0x280]=f[0x298];
  RecoveryContext c={s,r};YamaFallEvent e={FALL_ANIMATION,1,0,0};recovery_event(&c,&e);
  r->returned=1;return;
 }
 RecoveryContext c={s,r};YamaFallOutput q={0};q.context=&c;q.dispatch=recovery_event;
 if(!yama_fall_tick(f,&q))r->fault=7;
}
__attribute__((visibility("default"))) unsigned recovery_player_size(void){return sizeof(YamaRecoveryPlayer);}
__attribute__((visibility("default"))) int recovery_player_init(YamaRecoveryPlayer*r,const uint8_t*accepted){
 if(!r||!accepted||((uintptr_t)accepted&3)||accepted[0x298]!=4||(accepted[0x299]>1&&accepted[0x299]!=14)||
    accepted[0x1d5]!=0||accepted[0x6db]>1||accepted[0x4b8]||accepted[0x769]||
    (fu32((uint8_t*)accepted,0x638)&0x80)||(fu32((uint8_t*)accepted,0x288)&0x20000))return 0;
 *r=(YamaRecoveryPlayer){0};
 for(int i=0;i<0x800/4;i++)r->scratch[i]=((const uint32_t*)accepted)[i];
 r->active=1;return 1;
}
/* Normal local acceptance, translated09d1aa50 and existing09ac88e8 path.
 * Caller provides species58 private state, live clocks/position and source RNG.
 * Timer lookup is generated byte-for-byte from09bcf248 in the source image.
 */
#ifdef M1_LIVE_RECOVERY
#include "yama_m1_reaction_data.h"
__attribute__((visibility("default"))) int recovery_player_begin(Entry*s,YamaRecoveryPlayer*r,unsigned minor){
 if(!s||!r||!s->pose||s->fault||s->pose->fault||r->active||(minor>1&&minor!=14))return 0;
 uint8_t*f=(uint8_t*)r->scratch;
 if(f[0x1e8]!=58||f[0x1e9]!=1||f[0x6db]>1||f[0x4b8]||f[0x769])return 0;
 for(int k=0;k<3;k++)wf(f,0x200+4*k,s->xyz[k]);
 w32(f,0x1f4,s->yaw);f[0x790]=s->phase;
 if(!minor||minor==14){
  f[0x2b8]=0;f[0x790]=3;
  *(uint16_t*)(f+0x550)=(uint16_t)(1800+1800*m1_timer_variants[*(uint16_t*)(f+0x322)&31]);
  w32(f,0x414,600);
 }
 f[0x7d4]=0;f[0x7ce]=0;if(minor!=14)f[0x7d3]=10;
 r->returned=r->ticks=r->world_ticks=r->sweep_ticks=r->fault=0;
 if(!recovery_request(s,r,4,minor,2))return 0;
 r->active=1;r->sweep_enabled=1;s->halt=0;
 return 1;
}
#endif
__attribute__((visibility("default"))) int recovery_player_rehit(Entry*s,YamaRecoveryPlayer*r){
 if(!s||!s->pose||s->fault||s->pose->fault||!r||!r->active||r->fault||r->returned)return 0;
 uint8_t*f=(uint8_t*)r->scratch;
 /* Explicit admitted source event12 at a waiting state, not GU classification. */
 if(f[0x298]==0&&f[0x299]==2)return recovery_request(s,r,4,8,2);
 if(f[0x298]==2&&f[0x299]==1)return recovery_request(s,r,4,13,2);
 return 0;
}
__attribute__((visibility("default"))) int recovery_player_tick(Entry*s,YamaRecoveryPlayer*r){
 if(!s||!s->pose||s->fault||s->pose->fault||!r||!r->active||r->returned||r->fault||!pose_external_frames)return 0;
 uint8_t*f=(uint8_t*)r->scratch;
 /* A completed attack/air recoil can leave pending=1 when4/0 or4/1
  * is accepted. Their original step0 resets the script BEFORE animation;
  * let that handler consume pending, without pre-clearing it in request.
  * Later steps and other pending/context values retain the strict guard. */
 int pending_fall_entry=f[0x4b5]==1&&f[0x298]==4&&(f[0x299]<=1||f[0x299]==14)&&f[0x1d5]==0;
 if((f[0x4b5]&&!pending_fall_entry)||f[0x6db]>1||f[0x4b8]||f[0x769]||(fu32(f,0x638)&0x80)||(fu32(f,0x288)&0x20000)){r->fault=8;return 0;}
 if(r->sweep_enabled){
  if(r->ticks&&r->world_ticks!=r->ticks)return 0;
  if(!yama_sweep_previous(f)){r->fault=9;return 0;}
 }
 recovery_from_pose(s,f);recovery_dispatch(s,r);
 if(f[0x4b7]&&!r->fault){recovery_dispatch(s,r);f[0x4b7]=0;}
 if(r->fault)return 0;
 if(f[0x7d8])f[0x4c0]=2;
 unsigned slot=recovery_slots[s->ch[0].slot];f[0x480]=(slot==14||slot==66)?0:5;
 recovery_to_pose(s,f);
 for(int i=0;i<2;i++)s->ch[i].speed=2*s->speed_factor;
 whole(s);recovery_from_pose(s,f);r->ticks++;s->updates++;
 if(r->returned)r->active=0;
 return !s->fault&&!s->pose->fault;
}
