/* Independent FU paired3/{3,4,5,6,10,11} player, normal local context.
 * Include after binding/core with YAMA_PLAYERS_COMBINED defined, or compile
 * alone with a pose/root profile containing every requested slot. No GU pointers.
 *
 * Ownership: zero-initialize player; init consumes an ALREADY ACCEPTED paired
 * scratch (09d1ac28), never decides damage/action admission. Entry owns clocks,
 * pose, position and yaw. init does not resample/reset either pose bank.
 * tick runs control, synchronous anim preupdates, local whole, then supported
 * branches of vtable+80/09d20660. Outer source09ac49a4/09ac4a4c invokes that hook
 * AFTER its local update. Frame crossings are08864348 events, NOT hit windows.
 * Read attack_ids/effects once after each successful tick, before next tick.
 * cancel clears outputs and disables this owner without touching Entry/pose;
 * the outer damage owner must call it BEFORE starting its accepted reaction.
 *
 * Contact09d212d0/09d213c0 is implemented below. bone_world must return the
 * existing source-time world node (08865f24), including entity transform;
 * it must NOT reconstruct a newer pose merely because anim preupdated clocks.
 * Expanded slots require exported data; GU registration/damage remains external.
 * ground supplies09c3db00. Missing/failing providers latch fault, never skip.
 * Source queries even latched contacts. Effects represent09c6f5b8 at actor XYZ,
 * kind3, scale10*actor.scaleX; host rendering/damage are external consumers.
 * This player does not run body collision/world integration or09d20d78's
 * auxiliary shape interpolation: unhandled reports that explicit boundary.
 * Source09d21000 adds local scales on nodes6/4/35. None is an ancestor of
 * slot30 attackID2/3's twelve capsule bones (checker saves the topology proof).
 * Visible shape equality on those nodes remains outside this player.
 * Return-to-idle uses the existing Entry local RNG boundary0x5321; this is
 * a declared diagnostic profile, not an implementation of088900c4's RNG.
 * It cannot certify host world geometry, effects or hit registration.
 */
#ifndef YAMA_PLAYERS_COMBINED
#include "yama_m1_binding.c"
#endif
#include "yama_fu_attack.c"

typedef struct {
 uint32_t hunter_scene;
 void *context;
 int (*bone_world)(void *context,const Entry *entry,unsigned bone,float xyz[3]);
 int (*ground)(void *context,const float xyz[3],float *height);
} YamaAttackIO;
typedef struct {uint32_t kind,pair;float xyz[3],scale;} YamaAttackContactEffect;
typedef struct {
 uint32_t scratch[0x800/4];
 uint32_t active,returned,cancelled,ticks,fault,attack_count,effect_count,unhandled;
 uint32_t attack_ids[2];
 YamaAttackContactEffect effects[4];
} YamaAttackPlayer;
enum {YAMA_ATTACK_PLAYER_AUXILIARY=1};
enum {YAMA_ATTACK_PLAYER_CONTEXT=1,YAMA_ATTACK_PLAYER_ASSET=2,
      YAMA_ATTACK_PLAYER_PROVIDER=3,YAMA_ATTACK_PLAYER_CONTROL=4};
static float ap_float(const uint8_t*f,unsigned o){return *(const float*)(f+o);}
static uint32_t ap_word(const uint8_t*f,unsigned o){return *(const uint32_t*)(f+o);}
static void ap_wf(uint8_t*f,unsigned o,float v){*(float*)(f+o)=v;}
static int ap_slot(unsigned slot){
 for(unsigned i=0;i<M1_POSE_SLOT_COUNT;i++)if(recovery_slots[i]==slot)return (int)i;
 return -1;
}
static void ap_outputs(YamaAttackPlayer*r){
 r->attack_count=r->effect_count=0;
 for(unsigned i=0;i<2;i++)r->attack_ids[i]=0;
 for(unsigned i=0;i<4;i++)r->effects[i]=(YamaAttackContactEffect){0};
}
static int ap_fail(YamaAttackPlayer*r,unsigned fault){
 r->fault=fault;r->active=0;ap_outputs(r);return 0;
}
static void ap_sync(Entry*s,uint8_t*f){
 for(unsigned i=0;i<3;i++)ap_wf(f,0x200+4*i,s->xyz[i]);
 *(uint32_t*)(f+0x1f4)=s->yaw;f[0x299]=(uint8_t)s->minor;f[0x1d5]=(uint8_t)s->step;
 f[0x4b5]=(uint8_t)s->pending;ap_wf(f,0x4b0,s->speed_factor);
 for(unsigned i=0;i<2;i++){
  unsigned o=0x80+64*i;Clock*c=&s->ch[i];
  ap_wf(f,o+16,c->pos);ap_wf(f,o+20,c->speed);ap_wf(f,o+24,c->loop);ap_wf(f,o+28,c->end);
  *(uint16_t*)(f+o+60)=(uint16_t)c->flags;f[o+62]=(uint8_t)c->mode;
 }
 *(uint16_t*)(f+0x324)=(uint16_t)(1000+recovery_slots[s->ch[0].slot]);
}

/* Explicit paired diagnostic request3/minor/1, current midair2/0 only. This is the
 * original09d1ac28 ->09d1aa20 MAJOR3 initializer, NOT09d1aa50 (major4).
 * context_bit is global09ac8790's context bit, not actor6db. Only bit0/local
 * route is implemented; rng is the caller's actual088900c4 result. No RNG,
 * target choice, pending-script consumption or reaction policy is invented.
 * Input/output is private aligned FU scratch. On unsupported input no writes.
 * Caller owns script consumption before player_init (pending must then be0).
 * This does not prove that natural AI selects every pair at this position.
 * Original writes pending unchanged and leaves410/7ce/7d4/7d5 untouched.
 */
__attribute__((visibility("default"))) int attack_player_request_pair(
 uint8_t*f,unsigned context_bit,unsigned rng,unsigned minor){
 if(!f||((uintptr_t)f&3)||context_bit||f[0x6db]||f[0x4b8]||
    f[0x298]!=2||f[0x299]!=0||f[0x280]!=2||f[0x790]!=2||!ya_slot(minor))return 0;
 f[0x2b8]|=1;f[0x7d8]=0;ap_wf(f,0x4b0,1.f);
 *(uint16_t*)(f+0x322)=(uint16_t)rng;f[0x769]=0;
 f[0x298]=3;f[0x299]=(uint8_t)minor;f[0x1d5]=f[0x1d6]=f[0x1d7]=0;
 for(unsigned i=0;i<4;i++){
  f[0x1a8+i]=0;*(uint16_t*)(f+0x1b0+2*i)=0;*(uint16_t*)(f+0x1b8+2*i)=0;
 }
 /*08865cec: signed16 start - signed16(abs(blend)), including -32768. */
 int start=*(int16_t*)(f+0x32c),blend=*(int16_t*)(f+0x334);
 if(blend<0)blend=(int16_t)-blend;
 *(uint32_t*)(f+0x3f4)=(uint32_t)(start-blend);
 *(uint32_t*)(f+0x288)&=0x100100;*(uint32_t*)(f+0x28c)=0;f[0x4b7]=1;
 return 1;
}
__attribute__((visibility("default"))) int attack_player_request33(
 uint8_t*f,unsigned context_bit,unsigned rng){
 return attack_player_request_pair(f,context_bit,rng,3);
}

/* Public for a bounded original-helper oracle; init=1 or update=0.
 * Providers must be synchronous, read-only and non-reentrant. No retry after
 * failure: prior contact queries/control/pose preupdates may already exist. */
__attribute__((visibility("default"))) int attack_player_contacts(
 const Entry*s,YamaAttackPlayer*r,const YamaAttackIO*io,unsigned init){
 static const uint8_t bones[8]={9,10,14,15,25,26,31,32};
 if(!s||!r||!io||r->fault||init>1)return 0;
 uint8_t*f=(uint8_t*)r->scratch;
 if(io->hunter_scene!=*(uint16_t*)(f+0x29a)){
  if(init)for(unsigned i=0;i<8;i++)f[0x7dc+i]=0;
  return 1;
 }
 if(!io->bone_world||!io->ground)return ap_fail(r,YAMA_ATTACK_PLAYER_PROVIDER);
 for(unsigned i=0;i<8;i++){
  float xyz[3],height;
  if(!io->bone_world(io->context,s,bones[i],xyz)||!io->ground(io->context,xyz,&height))
   return ap_fail(r,YAMA_ATTACK_PLAYER_PROVIDER);
  float y=xyz[1];int state=(int8_t)f[0x7dc+i];
  if(init){f[0x7dc+i]=(uint8_t)(y<=height?0:1);continue;}
  if(state==0){if(y>height)f[0x7dc+i]=1;}
  else if(state==1){
   if(y>height){
    xyz[1]=ap_float(f,0x204)+1000.f;
    if(!io->ground(io->context,xyz,&height))return ap_fail(r,YAMA_ATTACK_PLAYER_PROVIDER);
   }
   if(y<=height){
    if(r->effect_count>=4)return ap_fail(r,YAMA_ATTACK_PLAYER_CONTROL);
    YamaAttackContactEffect*e=&r->effects[r->effect_count++];
    e->kind=3;e->pair=i/2;e->scale=10.f*ap_float(f,0x220);
    for(unsigned j=0;j<3;j++)e->xyz[j]=ap_float(f,0x200+4*j);
    f[0x7dc+(i&~1u)]=f[0x7dd+(i&~1u)]=2;
   }
  }
 }
 return 1;
}
/*08864348, channel0. Kept separate from rotation08864408. */
static int ap_crosses(const Clock*c,float threshold){
 if(c->mode)return 0;
 float next=c->pos+c->speed;int wrapped=0;
 if(next>c->end){
  if(c->flags&2){next=c->loop+(next-c->end);wrapped=1;}else next=c->end;
 }
 if(!(threshold>=c->pos))return 0;
 return wrapped?next<c->end:threshold<next;
}
typedef struct {Entry*s;YamaAttackPlayer*r;const YamaAttackIO*io;YamaAttackOutput*q;} AttackPlayerContext;
static void ap_event(void*opaque,uint8_t*f,const YamaAttackEvent*e){
 AttackPlayerContext*c=opaque;Entry*s=c->s;YamaAttackPlayer*r=c->r;
 if(e->kind==YAMA_ATTACK_ANIMATION){
  int slot=ap_slot(e->a);
  if(slot<0){ap_fail(r,YAMA_ATTACK_PLAYER_ASSET);c->q->fault=1;return;}
  s->step=f[0x1d5];anim(s,slot);ap_sync(s,f);
 }else if(e->kind==YAMA_ATTACK_CONTACT_INIT||e->kind==YAMA_ATTACK_CONTACT_UPDATE){
  if(!attack_player_contacts(s,r,c->io,e->kind==YAMA_ATTACK_CONTACT_INIT))c->q->fault=1;
 }else if(e->kind==YAMA_ATTACK_ACTION){
  if(e->a!=2||e->b||e->c){ap_fail(r,YAMA_ATTACK_PLAYER_CONTROL);c->q->fault=1;return;}
  /* Accepted normal-context2/0 request; not a generic09d1ac28 admission gate.
   * Source09ac88e8 initializer + immediate idle redispatch09d20540. */
  f[0x2b8]|=1;f[0x298]=2;f[0x299]=0;f[0x1d5]=f[0x1d6]=f[0x1d7]=0;
  for(unsigned i=0;i<4;i++){
   f[0x1a8+i]=0;*(uint16_t*)(f+0x1b0+2*i)=0;*(uint16_t*)(f+0x1b8+2*i)=0;
  }
  *(uint16_t*)(f+0x322)=0x5321;f[0x769]=0;
#ifdef YAMA_ACTION_ELAPSED
  *(uint32_t*)(f+0x3f4)=YAMA_ACTION_ELAPSED(s);
#else
  *(uint32_t*)(f+0x3f4)=(uint32_t)((int16_t)s->starts[0]-ab((float)s->blends[0]));
#endif
  *(uint32_t*)(f+0x288)&=0x100100;*(uint32_t*)(f+0x28c)=0;
  s->pending=1;action(s,0);dispatch(s,1);s->redispatch=0;
  ap_sync(s,f);r->returned=1;
 }else{ap_fail(r,YAMA_ATTACK_PLAYER_CONTROL);c->q->fault=1;}
}
__attribute__((visibility("default"))) unsigned attack_player_size(void){return sizeof(YamaAttackPlayer);}
__attribute__((visibility("default"))) int attack_player_init(Entry*s,YamaAttackPlayer*r,const uint8_t*accepted){
 if(!s||!s->pose||s->fault||s->pose->fault||!r||r->active||!accepted||((uintptr_t)accepted&3)||
    accepted==(const uint8_t*)r||accepted[0x298]!=3||!ya_slot(accepted[0x299])||accepted[0x1d5]||
    accepted[0x4b5]||accepted[0x6db]>1||accepted[0x4b8]||accepted[0x769]||
    (ap_word(accepted,0x638)&0x80)||(ap_word(accepted,0x288)&0x20000))return 0;
 if(ap_slot(1)!=0||ap_slot(ya_slot(accepted[0x299]))<0)return 0;
 *r=(YamaAttackPlayer){0};
 for(unsigned i=0;i<0x800/4;i++)r->scratch[i]=((const uint32_t*)accepted)[i];
 r->active=1;r->unhandled=YAMA_ATTACK_PLAYER_AUXILIARY;
 s->minor=accepted[0x299];s->step=0;s->speed_factor=ap_float(accepted,0x4b0);s->pending=0;s->decel=0;
 s->rng=*(const uint16_t*)(accepted+0x322);s->variant=accepted[0x7d8];
 return 1;
}
__attribute__((visibility("default"))) void attack_player_cancel(YamaAttackPlayer*r){
 if(!r)return;r->active=0;r->returned=0;r->cancelled=1;ap_outputs(r);
}
__attribute__((visibility("default"))) int attack_player_tick(Entry*s,YamaAttackPlayer*r,const YamaAttackIO*io){
 if(!s||!s->pose||s->fault||s->pose->fault||!r||!r->active||r->fault||!io||!pose_external_frames)return 0;
 ap_outputs(r);uint8_t*f=(uint8_t*)r->scratch;
 if(f[0x298]!=3||!ya_slot(s->minor)||f[0x299]!=s->minor||s->pending||f[0x4b8]||f[0x769])return ap_fail(r,YAMA_ATTACK_PLAYER_CONTEXT);
 ap_sync(s,f);
 YamaAttackOutput q={0};AttackPlayerContext context={s,r,io,&q};q.context=&context;q.dispatch=ap_event;
 if(!yama_attack_tick(f,&q))return ap_fail(r,r->fault?r->fault:YAMA_ATTACK_PLAYER_CONTROL);
 /* The initial accepted request has4b7 set: original calls handler twice. */
 if(f[0x4b7]&&!r->returned){
  if(!yama_attack_tick(f,&q))return ap_fail(r,r->fault?r->fault:YAMA_ATTACK_PLAYER_CONTROL);
 }
 f[0x4b7]=0;
 s->yaw=ap_word(f,0x1f4)&65535u;s->step=f[0x1d5];s->speed_factor=ap_float(f,0x4b0);
 for(unsigned i=0;i<2;i++)s->ch[i].speed=2.f*s->speed_factor;
 whole(s);ap_sync(s,f);r->ticks++;s->updates++;
 if(s->fault||s->pose->fault)return ap_fail(r,YAMA_ATTACK_PLAYER_CONTROL);
 /* Source outer virtual hook is after the local update, not inside anim's
  * preupdates. Resource change resets79a; helper09d20d78 is explicit above. */
 uint16_t resource=*(uint16_t*)(f+0x324);
 if((int16_t)*(uint16_t*)(f+0x798)!=(int)resource){f[0x79a]=0;*(uint16_t*)(f+0x798)=resource;}
 /* Original09d20660 per-resource branches, after whole(). These are event
  * crossings, not GU damage durations. Each consumer must register its own
  * FU attack shape/profile; unsupported IDs cannot be silently discarded. */
 if(resource==1030||resource==1031||resource==1034||resource==1035){
  unsigned first=resource==1030?2:resource==1031?4:resource==1034?6:8;
  if(ap_crosses(&s->ch[0],44.f))r->attack_ids[r->attack_count++]=first;
  if(ap_crosses(&s->ch[0],resource<1034?148.f:124.f))r->attack_ids[r->attack_count++]=first+1;
 }else if(resource==1032||resource==1033){
  if(ap_crosses(&s->ch[0],56.f))r->attack_ids[r->attack_count++]=resource==1032?12:13;
 }
 if(r->returned)r->active=0;
 return 1;
}
