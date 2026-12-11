/* Summoned children only. Called by the existing generic action-dispatch hook
 * with each CHILD's EN_DT; independent of parent's attacks and reactions.
 * FU life/exit storage never aliases a GU actor. GU still owns live bug AI,
 * damage/death, resources and final removal. The contact adapter observes the
 * completed native dash (phase3), never a hunter-hit notification. */
#include "yama_fu_bug_lifetime.c"
#include "yama_fu_bug_exit.c"
#include "yama_fu_bug_emergence.c"
#include "yama_source_time.h"
typedef struct {
 uint32_t actor,body,identity,source_ticks,expired,exiting,exit_ticks,terminal;
 uint32_t positional_events,native_death;
 float credit;
 uint8_t source[0x800] __attribute__((aligned(4)));
 uint32_t contact,blast_armed,blast_fault,effect_attempts;
 float spawn_xyz[3];
 uint32_t spawn_yaw,spawn_anchor;
 float spawn_scale,emerge_credit;
 uint32_t emerge_ticks,emerge_cancelled;
} YamaGuBugLife;
typedef struct {uint32_t initialized,expired,terminal;} YamaGuBugLifeStats;

static void yama_gu_bug_life_init(YamaGuBugLife*s,uint32_t a,uint32_t b,uint32_t identity){
 *s=(YamaGuBugLife){0};s->actor=a;s->body=b;s->identity=identity;
 s->source[0x492]=1;s->source[0x230]=255;
 *(int16_t*)(s->source+0x4ae)=1; /* no ground marker for this airborne exit */
 YamaBugRequest q;yama_bug_lifetime_init(s->source,&q);
}

/* Called only after registry/body/identity ownership is checked. Return1 skips
 * GU's action selection during source exit; return0 runs the full native path. */
static int yama_gu_bug_life_dispatch(const YamaGuBugs*n,YamaGuBugLife*s,uint32_t pending,unsigned fu_owned){
 uint32_t a=s->actor,b=s->body;
 if((int32_t)ygb32(b+0x370)<=0||ygb8(a+0x73e0)==11||ygb8(b+0x5cbb)){
  s->native_death++;return 0;
 }
 float dt=*(const float*)(uintptr_t)(a+0x1c);
 if(!(dt>=0.f&&dt<=8.f))return 0;
 s->credit+=yama_source_delta(dt);
 while(s->credit>=1.f){
  s->credit-=1.f;
  if(!s->exiting){
   unsigned major=ygb8(a+0x73e0);
   /* GU10EA438 phase2 -> phase3 follows successful78C34 travel completion.
    * FU09B4FA18 likewise explodes at travel exhaustion, not on damage receipt.
    * Flight remains the already accepted GU AI/trajectory adaptation. */
   unsigned contact=s->contact||(major==7&&ygb8(a+0x73e1)<=3&&ygb8(b+0x1a1)==3&&
    !pending&&!ygb8(a+0x73e5)&&!ygb16(b+0x3ae)&&
    ygb8(a+0x1053)==YAMA_TOWER_CARRIER&&ygb8(a+0x1054)==7&&!(ygb8(a+0xba44)&2));
   /* GU0 initialization and3 ordinary movement may retire; GU7 attacks,
    * GU10 hit reactions, other special states and pending requests defer.
    * This mapping is explicit; FU major numbers are never copied onto GU. */
   unsigned ready=(major==0||major==3)&&!pending&&!ygb8(a+0x73e5)&&
    !ygb16(b+0x3ae)&&ygb8(a+0x1053)==YAMA_TOWER_CARRIER&&ygb8(a+0x1054)==7&&
    !(ygb8(a+0xba44)&2);
   if(!fu_owned)s->source[0x298]=ready?2:3;
   YamaBugRequest q;yama_bug_lifetime_tick(s->source,&q);s->source_ticks++;
   if(!q.requested&&!contact)continue;
   s->contact=contact;if(q.requested)s->expired++;
   s->exiting=1;s->source[0x1d5]=0;
   /* Disable collision/attacks and clear real velocity/acceleration.
    * BF590 is a float getter; BCA40(float) rebases the movement mode and
    * can change Y. Neither is a movement reset for this airborne FU exit. */
   ygb_w8(b+0x5bd,1);ygb_w8(b+0x528,1);
   ((void(*)(uint32_t))(YGB_MAIN+0xc0410))(a);
   ((void(*)(uint32_t))(YGB_MAIN+0x7fcbc))(a);
   ((void(*)(uint32_t,unsigned))(YGB_MAIN+0x7e048))(a,0);
   ((void(*)(uint32_t,unsigned))(YGB_MAIN+0x7e048))(a,1);
   ((void(*)(uint32_t))(YGB_MAIN+0x7bdd4))(a);
   if(contact){
    /* Native10E8BCC..10E8C6C: stop flight glows, copy the scene byte and
     * provide the actor's persistent effect context. A null context loses
     * the FD0 world transform attached by6FF74; hiding the insect then
     * looks like a bare disappearance. FU5/1 really does hide immediately. */
    uint32_t vt=ygb32(a),fn=vt?ygb32(vt+0x1d0):0;
    if(fn){
     for(unsigned off=0xcac0;off<=0xcac8;off+=4){
      uint32_t old=ygb32(a+off);
      if(old)((void(*)(uint32_t,unsigned))(YGB_MAIN+0x32a400))(old,1);
      *(uint32_t*)(uintptr_t)(a+off)=0;
     }
     ygb_w8(a+0xb64c,ygb8(a+0x1054));
     s->effect_attempts++;
     *(uint32_t*)(uintptr_t)(a+0xcac8)=((uint32_t(*)(uint32_t,unsigned,unsigned))fn)(a,1004,a+0xb640);
    }
   }
  }
  YamaBugExit q;yama_bug_exit_tick(s->source,s->contact,&q);s->exit_ticks++;
  if(s->contact&&s->exit_ticks==7){
   /* FU generic loader halves0A/0A, countdown enables ages6..10. An owned
    * native slot keeps one hit ID for that whole window, including misses. */
   if(ygb_arm_attack(n,a,1,2,5)){
    s->blast_armed=1;
    /* Native collision scheduler17CAA4/17CC60 excludes body528!=0.
     * Keep retirement's receive-damage disable3A2, but admit this owned
     * attack slot for the source blast window only. */
    ygb_w8(b+0x528,0);
   }
   else s->blast_fault=1;
  }
  if(s->contact&&s->exit_ticks==12&&s->blast_armed){
   ((void(*)(uint32_t,unsigned))(YGB_MAIN+0x7e048))(a,1);
   ygb_w8(b+0x528,1);
  }
  s->positional_events+=q.positional;
  /* GU BEF30(alpha,0) immediate alpha path, using verified body fields;
   * no float ABI conversion through a guessed integer function pointer. */
  *(float*)(uintptr_t)(b+0x5e00)=(float)s->source[0x230]/255.f;
  *(float*)(uintptr_t)(b+0x5e04)=0.f;
  *(float*)(uintptr_t)(b+0x5dfc)=(float)s->source[0x230];
  if(q.terminal&&!s->terminal){
   s->terminal=1;((void(*)(uint32_t))(YGB_MAIN+0xbc874))(a);break;
  }
 }
 return s->exiting!=0;
}
