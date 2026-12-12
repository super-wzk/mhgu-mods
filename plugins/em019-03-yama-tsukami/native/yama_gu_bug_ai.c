/* Same-scene local-hunter adapter for FU insect flight. GU's native 3/3
 * animation remains initialized beneath this controller; it does not choose
 * movement or attacks while owned. Hurt/death/pending transitions still run. */
#define YAMA_BUG_EXTERNAL_MATH 1
#include "yama_fu_bug_ai.c"
typedef struct {
 uint32_t active,initialized,ticks,decisions,requests,fault,pc,address;
 uint32_t normal_armed,interrupted,major,minor;
 float credit,distance,bias;
} YamaGuBugAi;
static YamaGuBugAi bug_ai_states[CAPACITY][4];
EXPORT const YamaGuBugAi*m2_bug_ai(void){return &bug_ai_states[0][0];}
EXPORT unsigned m2_bug_ai_size(void){return sizeof(YamaGuBugAi);}
/* FU088900C4 stream1. Private encounter stream: the recurrence is original,
 * but it does not reproduce the global stream consumed by a complete FU task. */
static uint32_t bug_ai_rng[CAPACITY];
#include "yama_gu_bug_render86.c"
static uint16_t bugs_random(unsigned owner){
 uint32_t x=bug_ai_rng[owner];if(!x)x=1;
 x=(x*176u)%65363u;bug_ai_rng[owner]=x;return (uint16_t)x;
}
static void bugs_ai_attack_clear(YamaGuBugLife*s,YamaGuBugAi*c){
 if(c->normal_armed){((void(*)(uint32_t,unsigned))(YGB_MAIN+0x7e048))(s->actor,0);c->normal_armed=0;}
}
static void bugs_ai_request(YamaGuBugLife*s,YamaGuBugAi*c,unsigned owner,const YamaBugMotionResult*q){
 uint8_t*f=s->source;
 f[0x460]=f[0x298];f[0x461]=f[0x299];f[0x298]=q->major;f[0x299]=q->minor;
 f[0x1d5]=f[0x1d6]=f[0x1d7]=0;f[0x7cb]=0;
 *(uint16_t*)(f+0x322)=bugs_random(owner);
 for(unsigned off=0x220;off<=0x228;off+=4)ye_w(f,off,ye_f(f,0x7ac));
 c->requests++;
}
static int bugs_ai_fail(YamaGuBugLife*s,YamaGuBugAi*c,const YamaBugMotionResult*q){
 bugs_ai_attack_clear(s,c);c->active=0;c->fault=q->fault?q->fault:105;c->pc=q->pc;c->address=q->address;return 1;
}
/* Native BE1E4..BE1F4 scales the local height by both size factors. */
static float bugs_ai_height(uint32_t b,float bias){
 return bias*(*(float*)(uintptr_t)(b+0x1ac)* *(float*)(uintptr_t)(b+0x1b0));
}
static void bugs_emerge_restore_scale(YamaGuBugLife*s){
 uint32_t b=s->body;
 if(s->spawn_anchor==1){s->spawn_scale=*(float*)(uintptr_t)(b+0x1ac);return;}
 uint32_t config=((uint32_t(*)(uint32_t))(YGB_MAIN+0x712a4))(s->actor);
 float bias=config?*(float*)(uintptr_t)(config+0x10):0.f;
 float root=*(float*)(uintptr_t)(b+0x44)+bugs_ai_height(b,bias);
 *(float*)(uintptr_t)(b+0x1ac)=s->spawn_scale;
 *(float*)(uintptr_t)(b+0x44)=root-bugs_ai_height(b,bias);
}
static int bugs_ai_dispatch(YamaGuBugs*n,YamaGuBugLife*s,YamaGuBugAi*c,unsigned owner,uint32_t pending){
 uint32_t a=s->actor,b=s->body;unsigned major=ygb8(a+0x73e0);
 if((s->spawn_anchor!=3&&s->spawn_anchor!=4)||s->exiting)return 0;
 if(pending||ygb8(a+0x73e5)||major==10||major==11||
    (int32_t)ygb32(b+0x370)<=0||ygb8(b+0x5cbb)||ygb16(b+0x3ae)||
    ygb8(a+0x1053)!=YAMA_TOWER_CARRIER||ygb8(a+0x1054)!=7||(ygb8(a+0xba44)&2)){
  if(c->active)c->interrupted++;
  bugs_ai_attack_clear(s,c);c->active=0;return 0;
 }
 if(c->fault){bugs_ai_attack_clear(s,c);return 1;}
 if(major!=3||ygb8(a+0x73e1)!=3){bugs_ai_attack_clear(s,c);c->active=0;return 0;}
 /* Cancelled emergence resumes only after GU finishes the reaction. Keep
  * its current position when finishing native airborne initialization. */
 if(s->spawn_anchor==4){
  float xyz[3];for(unsigned k=0;k<3;k++)xyz[k]=*(float*)(uintptr_t)(b+0x40+4*k);
  if(!ygb8(b+0x1a1)){
   ((void(*)(uint32_t))(YGB_MAIN+0x10e94bc))(a);
   if(!yama_gu_bugs_place(n,a,xyz,ygb32(b+0x54)))return 0;
  }
  if(ygb8(b+0x1ba)!=1||!ygb8(b+0x1a1))return 0;
  s->spawn_anchor=3;
 }
 uint8_t*f=s->source;YamaBugMotionResult q;
 if(!c->active){
  uint32_t config=((uint32_t(*)(uint32_t))(YGB_MAIN+0x712a4))(a);
  c->bias=config?*(float*)(uintptr_t)(config+0x10):0.f;
  ye_clear(f);f[0x280]=2;f[0x4b5]=1;f[0x4b9]=1;f[0x6db]=1;
  *(uint16_t*)(f+0x274)=100;ye_w(f,0x7ac,1.f);
  /* Preserve world/render height when replacing GU's bodyY+config10 hover.
   * FU's motion root has no corresponding GU resource-height offset. */
  for(unsigned k=0;k<3;k++)ye_w(f,0x200+4*k,*(float*)(uintptr_t)(b+0x40+4*k)+(k==1?bugs_ai_height(b,c->bias):0.f));
  ye_w(f,0x2cc,*(float*)(uintptr_t)(b+0x5b4));
  if(!c->initialized){
   if(!yama_bug_motion_entry(f,0x09b4e190,0,&q))return bugs_ai_fail(s,c,&q);
   c->initialized=1;
  }
  q=(YamaBugMotionResult){1,2,3,0};bugs_ai_request(s,c,owner,&q);c->active=1;
 }
 float dt=*(float*)(uintptr_t)(a+0x1c);if(!(dt>=0.f&&dt<=8.f))return 1;
 /* GU has already corrected the preceding frame's position against its map. */
 for(unsigned k=0;k<3;k++)ye_w(f,0x200+4*k,*(float*)(uintptr_t)(b+0x40+4*k)+(k==1?bugs_ai_height(b,c->bias):0.f));
 ye_w(f,0x2cc,*(float*)(uintptr_t)(b+0x5b4));
 uint32_t manager=ygb32(YGB_MAIN+0x2126f48),h=manager?ygb32(manager+0x58):0;
 unsigned sensed=h&&ygb8(h+0x1054)==7;
 if(sensed)for(unsigned k=0;k<3;k++)ye_w(f,0x5d0+4*k,*(float*)(uintptr_t)(h+0x40+4*k));
 *(uint16_t*)(f+0x50a)=sensed?1:0;*(uint16_t*)(f+0x50c)=0;f[0x542]=sensed?0:255;f[0x503]=sensed;
 c->credit+=yama_source_delta(dt);
 while(c->credit>=1.f){
  c->credit-=1.f;c->ticks++;
  bug_render86_capture(s);
  float dx=ye_f(f,0x200)-ye_f(f,0x5d0),dy=ye_f(f,0x204)-ye_f(f,0x5d4),dz=ye_f(f,0x208)-ye_f(f,0x5d8);
  c->distance=ysm_sqrt((dx*dx+dy*dy)+dz*dz);ye_w(f,0x658,c->distance);
  int16_t wait=*(int16_t*)(f+0x778);
  if(wait>0)*(int16_t*)(f+0x778)=wait-1;
  else if(f[0x4b5]){
   if(!yama_bug_decide(f,c->distance,sensed,&q))return bugs_ai_fail(s,c,&q);
   bugs_ai_request(s,c,owner,&q);f[0x4b5]=0;c->decisions++;
  }
  for(unsigned pass=0;pass<2;pass++){
   if(!yama_bug_motion_tick(f,&q))return bugs_ai_fail(s,c,&q);
   if(!q.requested)break;
   if(q.major==5&&q.minor==1){
    s->contact=1;bugs_ai_attack_clear(s,c);break;
   }
   bugs_ai_attack_clear(s,c);bugs_ai_request(s,c,owner,&q);
  }
  if(s->contact)break;
  if(!yama_bug_motion_entry(f,0x09b4e228,0,&q)||!yama_bug_motion_entry(f,0x09b4e360,0,&q))return bugs_ai_fail(s,c,&q);
  c->major=f[0x298];c->minor=f[0x299];
 }
 *(float*)(uintptr_t)(b+0x1ac)=s->spawn_scale*ye_f(f,0x220);
 float xyz[3];for(unsigned k=0;k<3;k++)xyz[k]=ye_f(f,0x200+4*k)-(k==1?bugs_ai_height(b,c->bias):0.f);
 if(!yama_gu_bugs_place(n,a,xyz,*(uint32_t*)(f+0x1f4))){q=(YamaBugMotionResult){0};q.fault=106;return bugs_ai_fail(s,c,&q);}
 /* Clear native velocity before the scheduler, preventing a second movement
  * integration. This does not erase the private FU velocity/acceleration. */
 ((void(*)(uint32_t))(YGB_MAIN+0xc0410))(a);
 ((void(*)(uint32_t))(YGB_MAIN+0x7bdd4))(a);
 unsigned normal=f[0x298]==3&&f[0x299]<2&&f[0x7cb]&&!s->contact;
 if(normal&&!c->normal_armed){
  if(!ygb_arm_attack(n,a,0,f[0x299]^1u,5)){
   q=(YamaBugMotionResult){0};q.fault=107;return bugs_ai_fail(s,c,&q);
  }
  c->normal_armed=1;
 }else if(!normal)bugs_ai_attack_clear(s,c);
 return 1;
}
static int bugs_ai_attack_lifetime(uint32_t slot){
 for(unsigned j=0;j<CAPACITY;j++)for(unsigned k=0;k<4;k++){
  YamaGuBugs*n=&bug_states[j].native;YamaGuBugLife*s=&bug_lives[j][k];YamaGuBugAi*c=&bug_ai_states[j][k];
  if(slot!=s->body+0x998||!c->active||!c->normal_armed||c->fault||s->exiting||!ygb_stable(n)||!ygb_actor(n,k))continue;
  uint32_t a=s->actor,b=s->body;
  if(s->source[0x298]==3&&s->source[0x299]<2&&s->source[0x7cb]&&
     !ygb8(a+0x73e5)&&ygb8(a+0x73e0)==3&&!ygb16(b+0x3ae)&&
     (int32_t)ygb32(b+0x370)>0&&!ygb8(b+0x5cbb))return 1;
 }
 return 0;
}
