/* PRIVATE aligned FU scratch only. Original3/12,13,14 and suction17,18.
 * Target yaw, animation/motion providers and action admission remain explicit
 * synchronous boundaries. Returned action requests are NOT accepted actions.
 * 3/13 and3/14 finish independently: do not force either into suction.
 */
#include "yama_fu_suction.c"
enum {YAMA_SUCTION_TARGET_YAW=3};
static int ysp_finish(uint8_t*s,YamaSuctionOutput*q){
 *(float*)(s+0x4b0)=1.f;*(uint32_t*)(s+0x410)&=~2u;
 s[0x4b5]=1;s[0x280]=2;
 return ys_emit(s,q,YAMA_SUCTION_ACTION,2,0,0);
}
__attribute__((visibility("default"))) int yama_suction_control_tick(
 uint8_t*s,YamaSuctionOutput*q){
 if(!q)return 0;
 if(s&&!((uintptr_t)s&3)&&s[0x298]==3&&(s[0x299]==17||s[0x299]==18))
  return yama_suction_tick(s,q);
 void*ctx=q->context;
 int(*pred)(void*,uint8_t*,unsigned,unsigned)=q->predicate;
 void(*dispatch)(void*,uint8_t*,const YamaSuctionEvent*)=q->dispatch;
 *q=(YamaSuctionOutput){0};q->context=ctx;q->predicate=pred;q->dispatch=dispatch;
 if(!s||((uintptr_t)s&3)||s[0x298]!=3||s[0x299]<12||s[0x299]>14)return 0;
 q->supported=1;
 unsigned minor=s[0x299],step=s[0x1d5];
 uint32_t*timer=(uint32_t*)(s+0x414);
 if(step==0){
  s[0x1d5]++;*(uint32_t*)(s+0x410)&=~2u;s[0x280]=2;
  if(minor==14){*timer=120;return ys_emit(s,q,YAMA_SUCTION_ANIMATION,43,0,0);}
  if(!ys_emit(s,q,YAMA_SUCTION_ANIMATION,42,0,0))return 0;
  *timer=minor==12?5:10;
  return ys_emit(s,q,YAMA_SUCTION_MOTION_BEGIN,0,45,0xc3160000u);
 }
 if(minor==14){
  if(step==1||step==2){
   *timer-=1u;
   if((int32_t)*timer<=0){
    s[0x1d5]++;
    if(step==1)*timer=200;
    return ys_emit(s,q,YAMA_SUCTION_ANIMATION,step==1?44:45,0,0);
   }
  }else if(step==3&&!(*(uint16_t*)(s+0xbc)&1)){
   s[0x1d5]++;return ysp_finish(s,q);
  }
  return 1;
 }
 if(step==1){
  if(!ys_emit(s,q,YAMA_SUCTION_MOTION_TICK,0,0,0))return 0;
  if(*(uint16_t*)(s+0xbc)&1)return 1;
  *timer-=1u;
  if((int32_t)*timer>0)return 1;
  s[0x1d5]++;
  if(minor==13){
   if(!ys_emit(s,q,YAMA_SUCTION_ANIMATION,45,0,0))return 0;
   return ys_emit(s,q,YAMA_SUCTION_MOTION_BEGIN,2,45,0x461c4000u);
  }
  if(!pred){q->fault=1;return 0;}
  q->queries++;
  unsigned target=(unsigned)pred(ctx,s,YAMA_SUCTION_TARGET_YAW,0);
  if(q->fault)return 0;
  unsigned delta=(target-*(uint32_t*)(s+0x1f4))&65535u;
  s[0x1d6]=(uint8_t)(delta>=0x8000);
  return ys_emit(s,q,YAMA_SUCTION_ACTION,3,s[0x1d6]?18:17,4);
 }
 if(step==2){
  if(minor==12){
   if(s[0x6db])return ys_emit(s,q,YAMA_SUCTION_ACTION,3,s[0x1d6]?18:17,4);
  }else{
   if(!ys_emit(s,q,YAMA_SUCTION_MOTION_TICK,0,0,0))return 0;
   if(!(*(uint16_t*)(s+0xbc)&1)){s[0x1d5]++;return ysp_finish(s,q);}
  }
 }
 return 1;
}

/*09D217F8: anchor comes from original09AD1E08 (missing => current Y).
 * Mode is signed low8, frames is full signed32 for division but stored low16.
 * Source caller uses mode0/2 and45. Do not interpret10000 as a target height
 * in mode2: that mode retains the anchor and ignores the supplied value.
 */
__attribute__((visibility("default"))) int yama_suction_motion_begin(
 uint8_t*s,int32_t mode,int32_t frames,float value,const float*anchor){
 if(!s||((uintptr_t)s&3)||(anchor&&((uintptr_t)anchor&3)))return 0;
 float y=*(float*)(s+0x204),target=anchor?*anchor:y;
 int actual=(int8_t)mode;
 if(actual==0)target=target+value;
 else if(actual==1)target=value;
 *(uint16_t*)(s+0x7e8)=(uint16_t)frames;
 *(float*)(s+0x7e4)=(target-y)/(float)frames;
 return 1;
}
__attribute__((visibility("default"))) int yama_suction_motion_tick(uint8_t*s){
 if(!s||((uintptr_t)s&3))return 0;
 int count=*(int16_t*)(s+0x7e8);
 if(count>0){
  *(uint16_t*)(s+0x7e8)=(uint16_t)(count-1);
  *(float*)(s+0x204)=*(float*)(s+0x204)+*(float*)(s+0x7e4);
 }
 return 1;
}
/* Scoped to original Tower scene197 and species58. Original anchor table
 * 09D28730 row09D28768 ->09D28468=(9674,2600,10182).
 * Scene197 has mapflag0 and therefore no alias remap. This is the FU scalar
 * anchor, not a GU world height or the hunter platform. No fallback scene.
 */
__attribute__((visibility("default"))) int yama_suction_tower_motion_begin(
 uint8_t*s,int32_t mode,int32_t frames,float value){
 if(!s||((uintptr_t)s&3)||s[0x1e8]!=58||*(uint16_t*)(s+0x29a)!=197)return 0;
 const float anchor=2600.f;
 return yama_suction_motion_begin(s,mode,frames,value,&anchor);
}
