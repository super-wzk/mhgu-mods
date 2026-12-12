/* Original FU09d1e5c0, main3/minor17,18. PRIVATE aligned FU actor[0x800].
 * Does not create a GU hit, move a hunter, reduce HP, or choose this attack.
 * Caller must supply original animation predicates and synchronous services.
 * Crossing94 creates source object09d25f40; do not call it a hunter-pull API.
 * At130 create generic capture type0 via09b659b8 BEFORE spawning em58 ID16.
 * That factory is NOT an attack reset. Generic table09c08f18 supplies reaction31.
 * Completion uses the
 * original movement helper then reads animation flags AFTER that callback.
 * Timer is signed comparison of a wrapping32-bit decrement, not wall time.
 */
#include <stdint.h>
typedef struct {uint32_t kind,a,b,c;} YamaSuctionEvent;
typedef struct YamaSuctionOutput YamaSuctionOutput;
struct YamaSuctionOutput {
 uint32_t supported,count,unhandled,fault,queries;
 YamaSuctionEvent events[3];
 void *context;
 int (*predicate)(void *context,uint8_t *scratch,unsigned kind,unsigned frame);
 void (*dispatch)(void *context,uint8_t *scratch,const YamaSuctionEvent *event);
};
enum {YAMA_SUCTION_ANIMATION=1,YAMA_SUCTION_OBJECT=2,YAMA_SUCTION_CAPTURE=3,
      YAMA_SUCTION_ATTACK=4,YAMA_SUCTION_MOTION_BEGIN=5,
      YAMA_SUCTION_MOTION_TICK=6,YAMA_SUCTION_ACTION=7};
enum {YAMA_SUCTION_CROSS=1,YAMA_SUCTION_REACHED=2};
static int ys_emit(uint8_t*s,YamaSuctionOutput*q,unsigned k,unsigned a,unsigned b,unsigned c){
 YamaSuctionEvent*e=&q->events[q->count++];*e=(YamaSuctionEvent){k,a,b,c};
 if(q->dispatch)q->dispatch(q->context,s,e);else q->unhandled|=1u<<k;
 return !q->fault;
}
__attribute__((visibility("default"))) unsigned yama_suction_output_size(void){return sizeof(YamaSuctionOutput);}
__attribute__((visibility("default"))) int yama_suction_tick(uint8_t*s,YamaSuctionOutput*q){
 if(!q)return 0;
 void*ctx=q->context;
 int(*pred)(void*,uint8_t*,unsigned,unsigned)=q->predicate;
 void(*dispatch)(void*,uint8_t*,const YamaSuctionEvent*)=q->dispatch;
 *q=(YamaSuctionOutput){0};q->context=ctx;q->predicate=pred;q->dispatch=dispatch;
 if(!s||((uintptr_t)s&3)||s[0x298]!=3||(s[0x299]!=17&&s[0x299]!=18))return 0;
 q->supported=1;
 if(s[0x1d5]==0){
  s[0x1d5]=1;*(uint32_t*)(s+0x414)=240;
  return ys_emit(s,q,YAMA_SUCTION_ANIMATION,40,0,0);
 }else if(s[0x1d5]==1){
  if(!pred){q->fault=1;return 0;}
  q->queries++;int cross=pred(ctx,s,YAMA_SUCTION_CROSS,94);
  if(q->fault)return 0;
  if((cross&255)==1&&!ys_emit(s,q,YAMA_SUCTION_OBJECT,0,0,0))return 0;
  q->queries++;int reached=pred(ctx,s,YAMA_SUCTION_REACHED,130);
  if(q->fault)return 0;
  if(reached){
   s[0x1d5]++;
   if(!ys_emit(s,q,YAMA_SUCTION_CAPTURE,0,0,0))return 0;
   if(!ys_emit(s,q,YAMA_SUCTION_ATTACK,16,0,0))return 0;
  }
 }else if(s[0x1d5]==2){
  uint32_t*yaw=(uint32_t*)(s+0x1f4),*timer=(uint32_t*)(s+0x414);
  *yaw+=s[0x299]==17?0x44u:0u-0x44u;
  *timer-=1u;
  if((int32_t)*timer<=0){
   s[0x1d5]++;
   if(!ys_emit(s,q,YAMA_SUCTION_ANIMATION,41,0,0))return 0;
   if(!ys_emit(s,q,YAMA_SUCTION_MOTION_BEGIN,2,45,0x461c4000))return 0;
  }
 }else if(s[0x1d5]==3){
  if(!ys_emit(s,q,YAMA_SUCTION_MOTION_TICK,0,0,0))return 0;
  if(!(*(uint16_t*)(s+0xbc)&1)){
   s[0x1d5]++;*(float*)(s+0x4b0)=1.f;*(uint32_t*)(s+0x410)&=~2u;
   s[0x4b5]=1;s[0x280]=2;
   if(!ys_emit(s,q,YAMA_SUCTION_ACTION,2,0,0))return 0;
  }
 }
 return 1;
}
