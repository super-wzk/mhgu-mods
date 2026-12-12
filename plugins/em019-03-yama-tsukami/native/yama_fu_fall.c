/* FU fall/recovery handler slice. Input is private FU-layout scratch memory,
 * NEVER a GU actor pointer. Animation, interpreter reset, impact effect and
 * action submission are ordered outputs; submission is not automatic acceptance.
 * Profile11/12 motion here requires zero horizontal velocity/acceleration,
 * as established by their original initializer. No collision world is invented.
 * Caller supplies aligned 0x800-byte scratch, finite floats and animation speed
 * within signed-int range. This is an internal audited slice, not a public
 * validator for arbitrary packets. Original flags/clocks are caller inputs.
 */
#include <stdint.h>
typedef struct { uint32_t kind,a,b,c; } YamaFallEvent;
typedef struct { uint32_t supported,count; YamaFallEvent events[8];
#ifdef YAMA_FALL_LIVE_EVENTS
 void *context; void (*dispatch)(void*,const YamaFallEvent*);
#endif
} YamaFallOutput;
enum { FALL_ANIMATION=1,FALL_RESET_SCRIPT=2,FALL_ACTION=3,FALL_IMPACT=4 };
static uint32_t fu32(uint8_t*s,int o){return *(uint32_t*)(s+o);}
static float fuf(uint8_t*s,int o){return *(float*)(s+o);}
static void w32(uint8_t*s,int o,uint32_t v){*(uint32_t*)(s+o)=v;}
static void wf(uint8_t*s,int o,float v){*(float*)(s+o)=v;}
static void emit(YamaFallOutput*q,uint32_t k,uint32_t a,uint32_t b,uint32_t c){
 YamaFallEvent *e=&q->events[q->count++];*e=(YamaFallEvent){k,a,b,c};
#ifdef YAMA_FALL_LIVE_EVENTS
 if(q->dispatch)q->dispatch(q->context,e);
#endif
}
static void clip(YamaFallOutput*q,uint32_t slot){emit(q,FALL_ANIMATION,slot,0,0);}
static void request(YamaFallOutput*q,uint32_t major,uint32_t minor,uint32_t arg){emit(q,FALL_ACTION,major,minor,arg);}
static void clear_velocity(uint8_t*s){for(int i=0x240;i<0x260;i+=4)w32(s,i,0);}
static void falling_integrate(uint8_t*s){
 /* 08865e94: accelerate FIRST, then add updated velocity (unrotated xyz). */
 for(int i=0;i<3;i++)wf(s,0x240+4*i,fuf(s,0x240+4*i)+fuf(s,0x250+4*i));
 for(int i=0;i<3;i++)wf(s,0x200+4*i,fuf(s,0x200+4*i)+fuf(s,0x240+4*i));
}
static const float profile11[][2]={
 {0,0},{6,288},{12,427},{20,368},{28,166},{38,5},{50,-331},
 {60,-574},{70,-880},{78,-1162},{84,-1183},{96,-1146},
 {112,-1176},{126,-1146},{140,-1032},{146,-1028},{0,0}};
static const float profile12[][2]={
 {0,0},{26,-10},{56,-49},{90,-135},{120,-181},{140,-95},
 {160,221},{180,879},{200,1322},{220,1596},{242,1654},
 {266,1494},{288,1237},{300,1171},{320,1129},{336,1091},{0,0}};
static void profile_init(uint8_t*s,uint8_t id){
 s[0x7d0]=0;s[0x7d1]=1;s[0x7d2]=0;s[0x7cf]=id;
 *(int16_t*)(s+0x7cc)=0;clear_velocity(s);
}
static int profile_supported(uint8_t*s){
 return (s[0x7cf]==11||s[0x7cf]==12)&&!s[0x7d2]&&
 fuf(s,0x240)==0&&fuf(s,0x248)==0&&fuf(s,0x250)==0&&fuf(s,0x258)==0;
}
static void profile_update(uint8_t*s){
 int counter=*(int16_t*)(s+0x7cc);
 float speed=fuf(s,0x94);
 const float(*p)[2]=s[0x7cf]==11?profile11:profile12;
 if(s[0x7d1]&&counter!=0&&counter!=1){
  for(int i=1;i<17;i++){
   float t=p[i][0];
   if(counter<=t||t<=0){
    if(t==0){if(fuf(s,0x244)>-50)wf(s,0x244,fuf(s,0x244)-1);}
    else {float duration=(t-p[i-1][0])/speed;wf(s,0x244,(p[i][1]-p[i-1][1])/duration);}
    break;
   }
  }
 }
 *(int16_t*)(s+0x7cc)=(int16_t)(counter+(int)speed);
 if(s[0x280]==2){
  w32(s,0x7a0,0);w32(s,0x7a4,fu32(s,0x1f4));w32(s,0x7a8,0);
  /* 09ac8ee0: position FIRST, then acceleration. Profiles are vertical. */
  wf(s,0x204,fuf(s,0x204)+fuf(s,0x244));
  wf(s,0x244,fuf(s,0x244)+fuf(s,0x254));
 }
}
static void finish(uint8_t*s,YamaFallOutput*q,int air){
 wf(s,0x4b0,1);w32(s,0x410,fu32(s,0x410)&~2u);s[0x4b5]=1;
 s[0x280]=air?2:0;request(q,air?2:0,air?0:1,0);
}
__attribute__((visibility("default"))) int yama_fall_tick(uint8_t*s,YamaFallOutput*q){
#ifdef YAMA_FALL_LIVE_EVENTS
 void *context=q->context;void (*notify)(void*,const YamaFallEvent*)=q->dispatch;
#endif
 *q=(YamaFallOutput){0};
#ifdef YAMA_FALL_LIVE_EVENTS
 q->context=context;q->dispatch=notify;
#endif
 unsigned major=s[0x298],minor=s[0x299],step=s[0x1d5];
 int playing=(*(uint16_t*)(s+0xbc)&1)!=0;
 if(!((major==4&&(minor<=1||minor==8||minor==13||minor==14))||(major==0&&minor>=2&&minor<=4)||
      (major==2&&(minor==1||minor==18))))return 0;
 if(((major==4&&minor==1&&step==2)||(major==2&&minor==18&&step==1))&&!profile_supported(s))return 0;
 q->supported=1;
 if(major==4&&(minor==8||minor==13)){
  /* Re-hit while grounded waiting0/2 or airborne holding2/1.
   * Neither initializer09d1aa50 nor these handlers reset414/7d3.
   * Return to the interrupted wait, not to a fresh full fall sequence. */
  unsigned next_major=minor==8?0:2,next_minor=minor==8?2:1;
  if(step==0){
   s[0x1d5]=1;w32(s,0x410,fu32(s,0x410)&~2u);s[0x280]=next_major;
   clip(q,minor==8?62:66);emit(q,FALL_RESET_SCRIPT,0,0,0);
  }else if(step==1&&!playing){s[0x1d5]=2;request(q,next_major,next_minor,4);}
  else if(step==2&&s[0x6db])request(q,next_major,next_minor,4);
  return 1;
 }
 if(major==4){
  if(step==0){
   s[0x1d5]=1;s[0x280]=2;w32(s,0x410,fu32(s,0x410)&~2u);
   emit(q,FALL_RESET_SCRIPT,0,0,0);clip(q,8);
   if(fuf(s,0x244)>-50)wf(s,0x244,-50);
   if(minor==1)wf(s,0x76c,1000);
   wf(s,0x250,0);wf(s,0x254,-10);wf(s,0x258,0);
  }else if(minor==0||minor==14){
   if(step==1){if((int8_t)s[0xbe]==0&&fuf(s,0x90)>=54)s[0x1d5]=2;}
   else if(step==2){
    falling_integrate(s);
    if(fuf(s,0x204)<=fuf(s,0x2cc)){
     s[0x1d5]=3;wf(s,0x204,fuf(s,0x2cc));s[0x280]=0;
     clip(q,9);clear_velocity(s);emit(q,FALL_IMPACT,0,0,0);
    }
   }else if(step==3&&!playing){s[0x1d5]=4;clear_velocity(s);request(q,0,2,4);}
   else if(step==4&&s[0x6db])request(q,0,2,4);
  }else{
   if(step==1){
    falling_integrate(s);wf(s,0x76c,fuf(s,0x76c)-fuf(s,0x244));
    if(fuf(s,0x76c)<=0||fuf(s,0x204)<=fuf(s,0x2cc)){
     s[0x1d5]=2;s[0x280]=0;clip(q,10);clear_velocity(s);profile_init(s,11);
    }
   }else if(step==2){
    profile_update(s);
    if(!playing){s[0x1d5]=3;clear_velocity(s);request(q,2,1,4);}
   }else if(step==3&&s[0x6db])request(q,2,1,4);
  }
  if(minor==1&&fuf(s,0x204)<fuf(s,0x2cc))wf(s,0x204,fuf(s,0x2cc));
 }else if(major==0){
  if(minor==3){s[0x4c0]=5;s[0x523]=5;}
  if(step==0){
   s[0x1d5]=1;w32(s,0x410,fu32(s,0x410)&~2u);s[0x280]=0;
   clip(q,minor==2?20:(minor==3?21:7));
  }else if(step==1){
   if(minor==2){
    uint32_t timer=fu32(s,0x414)-1;w32(s,0x414,timer);
    if((int32_t)timer<=0){s[0x1d5]=2;request(q,0,3,4);}
   }else if(!playing){
    s[0x1d5]=2;
    if(minor==3)request(q,0,4,4);else finish(s,q,0);
   }
  }else if(step==2&&s[0x6db]&&minor!=4)request(q,0,minor+1,4);
 }else if(minor==1){
  if(step==0){s[0x1d5]=1;w32(s,0x410,fu32(s,0x410)&~2u);s[0x280]=2;clip(q,14);}
  else if(step==1&&!playing){
   s[0x7d3]=(uint8_t)(s[0x7d3]-1);
   if((int8_t)s[0x7d3]<=0){s[0x1d5]=2;request(q,2,18,4);}
  }else if(step==2&&s[0x6db])request(q,2,18,4);
 }else{
  if(step==0){
   s[0x1d5]=1;w32(s,0x410,fu32(s,0x410)&~2u);s[0x280]=2;
   clip(q,12);profile_init(s,12);w32(s,0x414,5);
  }else if(step==1){profile_update(s);if(!playing)finish(s,q,1);}
 }
 return 1;
}
