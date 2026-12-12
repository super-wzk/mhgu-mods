/* FU3/0, original09d1d178: release scheduling for species56.
 * Scratch is an aligned PRIVATE FU0x800-byte actor, never a GU actor.
 * This controller does not create GU actors or claim native bug AI equivalence.
 * Animation, local-velocity motion09ac8df8, spawn09ada830 and return are APIs.
 * The spawn consumer must preserve scene gate, bone34 position, no-retry and
 * allocation failure semantics. A queued event is not a created bug.
 * Species provider observes original twenty manager slots AFTER animation.
 * -1 means absent, -2 means provider failure. Do not recount before each shot.
 */
#include <stdint.h>
typedef struct {uint32_t kind,a,b,c;} YamaBugEvent;
typedef struct YamaBugOutput YamaBugOutput;
struct YamaBugOutput {
 uint32_t supported,count,unhandled,fault,queries;
 YamaBugEvent events[3];
 void *context;
 int (*species)(void *context,unsigned index);
 void (*dispatch)(void *context,uint8_t *scratch,const YamaBugEvent *event);
};
enum {YAMA_BUG_ANIMATION=1,YAMA_BUG_MOTION=2,YAMA_BUG_SPAWN=3,YAMA_BUG_ACTION=4};
static int yb_emit(uint8_t*s,YamaBugOutput*q,unsigned kind,unsigned a,unsigned b,unsigned c){
 YamaBugEvent*e=&q->events[q->count++];*e=(YamaBugEvent){kind,a,b,c};
 if(q->dispatch)q->dispatch(q->context,s,e);else q->unhandled|=1u<<kind;
 return !q->fault;
}
static int yb_motion(uint8_t*s,YamaBugOutput*q){
 float frame=*(float*)(s+0x90);
 if(!s[0xbe]&&10.f<=frame&&!(80.f<=frame))
  return yb_emit(s,q,YAMA_BUG_MOTION,0,0,0);
 return 1;
}
__attribute__((visibility("default"))) unsigned yama_bug_output_size(void){return sizeof(YamaBugOutput);}
__attribute__((visibility("default"))) int yama_bug_tick(uint8_t*s,YamaBugOutput*q){
 if(!q)return 0;
 void*ctx=q->context;int(*species)(void*,unsigned)=q->species;
 void(*dispatch)(void*,uint8_t*,const YamaBugEvent*)=q->dispatch;
 *q=(YamaBugOutput){0};q->context=ctx;q->species=species;q->dispatch=dispatch;
 if(!s||((uintptr_t)s&3)||s[0x298]!=3||s[0x299])return 0;
 q->supported=1;
 if(s[0x1d5]==0){
  if(!species){q->fault=1;return 0;}
  s[0x1d5]=1;s[0x1d6]=s[0x1d7]=4;
  *(uint32_t*)(s+0x410)&=~2u;s[0x280]=2;*(uint32_t*)(s+0x414)=140;
  if(!yb_emit(s,q,YAMA_BUG_ANIMATION,49,0,0))return 0;
  for(unsigned n=0;n<20;n++){
   int kind=species(ctx,n);q->queries++;
   if(kind < -1 || kind > 255){q->fault=1;return 0;}
   if(kind==56&&s[0x1d6])s[0x1d6]--;
  }
  for(unsigned off=0x240;off<0x260;off+=4)*(uint32_t*)(s+off)=0;
  *(float*)(s+0x248)=20.f;
 }else if(s[0x1d5]==1){
  if(!yb_motion(s,q))return 0;
  uint32_t*t=(uint32_t*)(s+0x414);*t-=1u;
  if((int32_t)*t<0){
   if(s[0x1d6]){
    s[0x1d6]--;
    if(!yb_emit(s,q,YAMA_BUG_SPAWN,0,0,0))return 0;
   }
   if(s[0x1d7]){s[0x1d7]--;*t=20;}
   else{
    s[0x1d5]++;
    if(!yb_emit(s,q,YAMA_BUG_ANIMATION,50,0,0))return 0;
    *(float*)(s+0x248)*=-1.f;
   }
  }
 }else if(s[0x1d5]==2){
  if(!yb_motion(s,q))return 0;
  if(!(*(uint16_t*)(s+0xbc)&1)){
   s[0x1d5]++;*(float*)(s+0x4b0)=1.f;*(uint32_t*)(s+0x410)&=~2u;
   s[0x4b5]=1;s[0x280]=2;
   if(!yb_emit(s,q,YAMA_BUG_ACTION,2,0,0))return 0;
  }
 }
 return 1;
}
