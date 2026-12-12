/* FU09A8E0E0 (reaction2/minor5), post-initialization phases1..4.
 * Private FU scratch; initialization, source admission, bone2 and yaw/velocity
 * setup are separate gates. Do not pass a native GU hunter here.
 * Original16-update minimum-height guard is distinct from immunity: this
 * handler renews immunity2 even while airborne, unlike suction launch2/6.
 * Synchronous callback ordering is preserved, including snap BEFORE landing
 * effect/animation. Native GU integration is not enabled by this file.
 */
#include "yama_fu_hunter_air.c"
__attribute__((visibility("default"))) int yama_hunter_followup_tick(
 uint8_t*s,YamaHunterAirOutput*q){
 if(!q)return 0;
 void*ctx=q->context;unsigned local=q->local_slot;
 int(*dispatch)(void*,uint8_t*,YamaHunterAirEvent*)=q->dispatch;
 *q=(YamaHunterAirOutput){0};q->context=ctx;q->local_slot=local;q->dispatch=dispatch;
 if(!s||((uintptr_t)s&3)||s[0x298]!=2||s[0x299]!=5||s[0x1d5]<1||s[0x1d5]>4||local>255)return 0;
 if(!dispatch&&s[0x1d5]!=4){q->fault=1;return 0;}
 *(uint16_t*)(s+0x35e)=2;q->supported=1;
 unsigned phase=s[0x1d5];
 if(phase>=3)return yama_hunter_air_tick(s,q);
 if(phase==1){
  if(!(*(uint16_t*)(s+0xbc)&1)&&*(uint16_t*)(s+0x324)==0xd0)
   if(!yha_emit(s,q,YHA_ANIMATION,0xdc,0,0))return 0;
  yha_integrate(s);
  int32_t*timer=(int32_t*)(s+0x414);
  float floor=*(float*)(s+0x2cc),minimum=63.f+floor;
  if(*timer>0){
   --*timer;
   if(*(float*)(s+0x204)<minimum)*(float*)(s+0x204)=minimum;
   return 1;
  }
  if(!(*(float*)(s+0x244)<=0.f)||!(*(float*)(s+0x204)<=minimum))return 1;
  s[0x1d5]++;*(float*)(s+0x204)=floor;
  unsigned type=s[0x1e9];
  unsigned mask=(type==1||type==2?0x40u:type==0?0x20u:0xe0u)|s[0x1e4];
  if(!yha_emit(s,q,YHA_LANDING_EFFECT,0x42,mask,1))return 0;
  if(!yha_emit(s,q,YHA_LANDING_SERVICE,2,0,0))return 0;
  if(!yha_emit(s,q,YHA_ANIMATION,0xd1,0,0))return 0;
  s[0x280]=3;return 1;
 }
 if(*(uint16_t*)(s+0xbc)&1)return 1;
 if(*(int16_t*)(s+0x2e4)>0){
  s[0x1d5]++;return yha_emit(s,q,YHA_ANIMATION,0xd8,0,0);
 }
 if(*(uint16_t*)(s+0x1e6)==local)return yha_emit(s,q,YHA_LOCAL_DEATH,3,2,0);
 s[0x1d5]=4;return yha_emit(s,q,YHA_REMOTE_FLAG,0x20000,0,0);
}
