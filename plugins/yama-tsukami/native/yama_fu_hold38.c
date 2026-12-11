/* Original 09D1D898, 3/2. Neutral name until visual/event identity is proven.
 * PRIVATE FU scratch only; no claim this is the player's gas observation.
 * Reuse the release event ABI for synchronous animation and idle admission. */
#include "yama_fu_bug_release.c"
__attribute__((visibility("default"))) int yama_hold38_tick(uint8_t*s,YamaBugOutput*q){
 if(!q)return 0;
 void*ctx=q->context;void(*dispatch)(void*,uint8_t*,const YamaBugEvent*)=q->dispatch;
 *q=(YamaBugOutput){0};q->context=ctx;q->dispatch=dispatch;
 if(!s||((uintptr_t)s&3)||s[0x298]!=3||s[0x299]!=2)return 0;
 q->supported=1;
 if(s[0x1d5]==0){
  s[0x1d5]=1;*(uint32_t*)(s+0x410)&=~2u;s[0x280]=2;
  if(!yb_emit(s,q,YAMA_BUG_ANIMATION,38,0,0))return 0;
  *(uint32_t*)(s+0x414)=200;
 }else if(s[0x1d5]==1){
  uint32_t*t=(uint32_t*)(s+0x414);*t-=1u;
  if((int32_t)*t<=0){s[0x1d5]++;return yb_emit(s,q,YAMA_BUG_ANIMATION,39,0,0);}
 }else if(s[0x1d5]==2&&!(*(uint16_t*)(s+0xbc)&1)){
  s[0x1d5]++;*(float*)(s+0x4b0)=1.f;*(uint32_t*)(s+0x410)&=~2u;
  s[0x4b5]=1;s[0x280]=2;return yb_emit(s,q,YAMA_BUG_ACTION,2,0,0);
 }
 return 1;
}
