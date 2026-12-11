/* Isolated FU control for 3/{1,2,7,8,9,15,16}. Not a GU actor adapter.
 * scratch: aligned private 0x800-byte FU actor; callbacks are SYNCHRONOUS.
 * Services must update scratch before returning. No queued-only substitution.
 * Return 1 means this controller invocation completed, NOT gameplay complete.
 * incomplete always reports absent presentation/attack-event/object consumers.
 * Missing/failed service stops immediately with fault and unhandled; partial
 * writes remain visible and callers must not retry the same tick blindly.
 * finite initialized FU fields; unsigned arithmetic preserves MIPS wrap.
 */
#include <stdint.h>
typedef struct { uint32_t kind,a,b,c; float value; } YamaRemainingEvent;
typedef struct {
 uint32_t supported,count,unhandled,fault,incomplete;
 YamaRemainingEvent events[16];
 void *context;
 int (*dispatch)(void*,uint8_t*,const YamaRemainingEvent*);
} YamaRemainingOutput;
enum {
 YR_ANIMATION=1,YR_PROFILE_INIT,YR_PROFILE_UPDATE,YR_ROTATION_CURVE,
 YR_CONTACT_INIT,YR_CONTACT_UPDATE,YR_VARIANT_WORLD,YR_SERVICE_8813024,
 YR_SERVICE_8869564,YR_HEIGHT_INIT,YR_HEIGHT_UPDATE,YR_ACTION,
 YR_YAMA_ATTACK,YR_WORLD_COUNTER,YR_FALL
};
enum { YR_MISSING_PRESENTATION=1, YR_MISSING_ATTACK_EVENTS=2,
       YR_MISSING_EFFECT_OBJECT=4, YR_EXTERNAL_SERVICES=8 };
#define U(o) (*(uint32_t*)(s+(o)))
#define H(o) (*(uint16_t*)(s+(o)))
#define F(o) (*(float*)(s+(o)))
#define I(o) ((int32_t)U(o))
static int emit(uint8_t*s,YamaRemainingOutput*q,unsigned k,unsigned a,unsigned b,unsigned c,float f){
 if(q->count>=16){q->fault=2;return 0;}
 YamaRemainingEvent*e=&q->events[q->count++];*e=(YamaRemainingEvent){k,a,b,c,f};
 if(!q->dispatch||!q->dispatch(q->context,s,e)){
  q->unhandled|=1u<<k;q->fault=1;return 0;
 }
 return 1;
}
#define CALL(k,a,b,c,f) do{if(!emit(s,q,k,a,b,c,f))return 0;}while(0)
#define SERVICE(k) CALL(k,0,0,0,0.f)
#define ANIM(slot) CALL(YR_ANIMATION,slot,0,0,0.f)
static int playing(uint8_t*s){return H(0xbc)&1;}
static int crossing(uint8_t*s,float threshold){
 if(s[0xbe])return 0;
 float current=F(0x90), next=current+F(0x94),end=F(0x9c);
 if(next>end){
  if(H(0xbc)&2){next=F(0x98)+(next-end);return threshold>=current&&next<end;}
  next=end;
 }
 return threshold>=current&&threshold<next;
}
static void begin(uint8_t*s){s[0x1d5]++;U(0x410)&=~2u;s[0x280]=2;}
static int finish(uint8_t*s,YamaRemainingOutput*q,int ground){
 s[0x1d5]++;F(0x4b0)=1.f;U(0x410)&=~2u;s[0x4b5]=1;s[0x280]=ground?0:2;
 CALL(YR_ACTION,ground?0:2,ground?1:0,0,0.f);return 1;
}
static void clamp(uint8_t*s){if(F(0x204)<F(0x2cc))F(0x204)=F(0x2cc);}
static int rotation(uint8_t*s,YamaRemainingOutput*q,int variant){
 switch(s[0x1d5]){
 case 0:begin(s);ANIM(46);CALL(YR_PROFILE_INIT,6,0,0,0.f);break;
 case 1:
  SERVICE(YR_PROFILE_UPDATE);CALL(YR_ROTATION_CURVE,0,0,0,0.f);
  if(!playing(s)){
   s[0x1d5]++;ANIM(47);U(0x414)=10;U(0x7b4)=(uint32_t)-682;
   if(!variant)F(0x244)=(F(0x5d4)-F(0x204))/160.f;
   else {CALL(YR_HEIGHT_INIT,1,110,0,2580.f);}
   CALL(YR_YAMA_ATTACK,1,0,0,0.f);
  }break;
 case 2:
  U(0x1f4)+=U(0x7b4);
  if(!variant){
   float d=F(0x5d4)-F(0x204);
   if(F(0x244)>d)F(0x244)=d;
   F(0x204)=F(0x204)+F(0x244);
  }else {SERVICE(YR_HEIGHT_UPDATE);}
  if(!playing(s)&&I(0x414)>0){U(0x414)--;U(0x7b4)-=113u;}
  if(variant){
   if(I(0x414)<=0){s[0x1d5]++;U(0x414)=10;CALL(YR_HEIGHT_INIT,1,110,0,2930.f);}
  }else{
   float d=F(0x5d4)-F(0x204);if(d<0.f)d=-d;
   if(d<100.f&&I(0x414)<=0){s[0x1d5]++;U(0x414)=10;}
  }break;
 case 3:
  U(0x1f4)+=U(0x7b4);if(variant){SERVICE(YR_HEIGHT_UPDATE);}
  if(!playing(s)){
   U(0x414)--;
   if(I(0x414)<0){s[0x1d5]++;ANIM(48);CALL(YR_PROFILE_INIT,7,0,0,0.f);}
   else {U(0x7b4)+=113u;ANIM(47);}
  }break;
 case 4:
  SERVICE(YR_PROFILE_UPDATE);CALL(YR_ROTATION_CURVE,1,0,0,0.f);
  if(!playing(s)&&!finish(s,q,0))return 0;
 }
 clamp(s);return 1;
}
static int hold(uint8_t*s,YamaRemainingOutput*q,int variant){
 switch(s[0x1d5]){
 case 0:begin(s);ANIM(36);U(0x414)=450;SERVICE(YR_CONTACT_INIT);break;
 case 1:
  SERVICE(YR_CONTACT_UPDATE);
  if(crossing(s,170.f)){
   if(!variant){CALL(YR_SERVICE_8813024,2,2,0,0.f);}
   else {
    if(s[0x6db]&&(int8_t)s[0x791]<10){
     s[0x791]++;
     if((int8_t)s[0x791]>=10){SERVICE(YR_SERVICE_8869564);}
     CALL(YR_WORLD_COUNTER,s[0x791],0,0,0.f);
    }
    SERVICE(YR_VARIANT_WORLD);
   }
  }
  U(0x414)--;
  if(I(0x414)<=0){s[0x1d5]++;ANIM(37);}break;
 case 2:SERVICE(YR_CONTACT_UPDATE);if(!playing(s)&&!finish(s,q,0))return 0;
 }
 return 1;
}
static int ground(uint8_t*s,YamaRemainingOutput*q){
 s[0x4c0]=5;
 switch(s[0x1d5]){
 case 0:
  begin(s);ANIM(51);s[0x523]=1;
  if(F(0x244)>-50.f)F(0x244)=-50.f;
  F(0x250)=0.f;F(0x254)=-10.f;F(0x258)=0.f;break;
 case 1:
  SERVICE(YR_FALL);
  if(!s[0xbe]&&66.f<=F(0x90)&&F(0x204)<=F(0x2cc)){
   s[0x1d5]++;ANIM(53);F(0x204)=F(0x2cc);s[0x280]=0;
   for(unsigned o=0x240;o<0x260;o+=4)U(o)=0;
   U(0x414)=450;
  }break;
 case 2:
  if(crossing(s,124.f)){CALL(YR_SERVICE_8813024,2,2,0,0.f);}
  U(0x414)--;if(I(0x414)<=0){s[0x1d5]++;ANIM(54);}break;
 case 3:if(!playing(s)&&!finish(s,q,1))return 0;
 }
 clamp(s);return 1;
}
__attribute__((visibility("default"))) unsigned yama_remaining_output_size(void){return sizeof(YamaRemainingOutput);}
__attribute__((visibility("default"))) int yama_remaining_tick(uint8_t*s,YamaRemainingOutput*q){
 if(!q)return 0;
 q->supported=q->count=q->unhandled=q->fault=0;
 q->incomplete=YR_MISSING_PRESENTATION|YR_MISSING_ATTACK_EVENTS|YR_EXTERNAL_SERVICES;
 if(!s||((uintptr_t)s&3))return 0;
 /* Normal script successor09D278FC:2/9,09D1C860 with variant0.
  * This is profile0/animation2, not the hurt-rise18/profile12 path. */
 if(s[0x298]==2&&s[0x299]==9){
  q->supported=1;
  switch(s[0x1d5]){
  case 0:s[0x1d5]++;s[0x280]=2;ANIM(2);CALL(YR_PROFILE_INIT,0,0,0,0.f);break;
  case 1:SERVICE(YR_PROFILE_UPDATE);if(!playing(s)&&!finish(s,q,0))return 0;
  }
  clamp(s);return 1;
 }
 if(s[0x298]!=3)return 0;
 unsigned sub=s[0x299];
 if(sub!=1&&sub!=2&&sub!=7&&sub!=8&&sub!=9&&sub!=15&&sub!=16)return 0;
 q->supported=1;if(sub==8)q->incomplete|=YR_MISSING_EFFECT_OBJECT;
 if(sub==1||sub==15)return rotation(s,q,sub==15);
 if(sub==7||sub==16)return hold(s,q,sub==16);
 if(sub==9)return ground(s,q);
 if(sub==2){
  switch(s[0x1d5]){
  case 0:begin(s);ANIM(38);U(0x414)=200;break;
  case 1:U(0x414)--;if(I(0x414)<=0){s[0x1d5]++;ANIM(39);}break;
  case 2:if(!playing(s)&&!finish(s,q,0))return 0;
  }
 }else{
  switch(s[0x1d5]){
  case 0:begin(s);ANIM(52);CALL(YR_PROFILE_INIT,8,0,0,0.f);break;
  case 1:SERVICE(YR_PROFILE_UPDATE);if(!playing(s)&&!finish(s,q,0))return 0;
  }
 }
 return 1;
}
