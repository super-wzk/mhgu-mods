/* FU09A8D830: reaction2/minor2, the other direction after suction damage16.
 * Private FU scratch and the existing synchronous hunter service ABI only.
 * Keep original CD start16, -11.17*2 motion, gravity -1/3,16-tick floor guard,
 * CE/CF recovery and common6 exit. No changes to ordinary GU damage.
 */
#include "yama_fu_hunter_blow_launch.c"
__attribute__((visibility("default"))) int yama_hunter_front_launch(uint8_t*s,YamaLaunchOutput*q){
 if(!q)return 0;
 void*ctx=q->context;
 int(*dispatch)(void*,uint8_t*,YamaLaunchOutput*,YamaHunterAirEvent*)=q->dispatch;
 yhl_zero(q,sizeof(*q));q->context=ctx;q->dispatch=dispatch;
 if(!s||((uintptr_t)s&3)||s[0x298]!=2||s[0x299]!=2||s[0x1d5])return 0;
 for(unsigned k=0;k<3;k++)if(!ycg_finite(*(float*)(s+0x200+4*k)))return 0;
 if(!dispatch){q->fault=1;return 0;}q->supported=1;
 *(uint16_t*)(s+0x35e)=2;s[0x1d5]=1;s[0x1d6]=0;*(uint32_t*)(s+0x410)&=~0x10u;
 if(!yhl_emit(s,q,1,0xcd,0,16)||!yhl_emit(s,q,9,0xffffffffu,2,0))return 0;
 if(*(float*)(s+0x204)<q->bone[1])*(float*)(s+0x204)=q->bone[1];
 if(!yhl_emit(s,q,10,2,0,1))return 0;
 s[0x29c]=0;for(unsigned k=0;k<4;k++)*(uint32_t*)(s+0x250+4*k)=0;
 /* Exact single-precision literal0xc132b852, not a rounded decimal tuning. */
 union{uint32_t u;float f;}speed={0xc132b852u};
 if(!yhl_horizontal(*(uint32_t*)(s+0x1f4),speed.f,(float*)(s+0x240))){q->fault=4;return 0;}
 /*08865DD4's temporary gravity from vy6 is overwritten before return. */
 *(float*)(s+0x244)=0.f;*(uint32_t*)(s+0x254)=0xbeaaaaabu;
 *(uint32_t*)(s+0x414)=16;return 1;
}
__attribute__((visibility("default"))) int yama_hunter_front_tick(uint8_t*s,YamaHunterAirOutput*q){
 if(!q)return 0;
 void*ctx=q->context;unsigned local=q->local_slot;
 int(*dispatch)(void*,uint8_t*,YamaHunterAirEvent*)=q->dispatch;
 *q=(YamaHunterAirOutput){0};q->context=ctx;q->local_slot=local;q->dispatch=dispatch;
 if(!s||((uintptr_t)s&3)||s[0x298]!=2||s[0x299]!=2||s[0x1d5]<1||s[0x1d5]>4||local>255)return 0;
 if(!dispatch&&s[0x1d5]!=4){q->fault=1;return 0;}
 *(uint16_t*)(s+0x35e)=2;q->supported=1;unsigned phase=s[0x1d5];
 if(phase==4)return 1;
 if(phase==1){
  if(!(*(uint16_t*)(s+0xbc)&1)&&*(uint16_t*)(s+0x324)==0xcd)
   if(!yha_emit(s,q,YHA_ANIMATION,0xd6,0,0))return 0;
  yha_integrate(s);int32_t*timer=(int32_t*)(s+0x414);
  float floor=*(float*)(s+0x2cc),minimum=63.f+floor;
  if(*timer>0){--*timer;if(*(float*)(s+0x204)<minimum)*(float*)(s+0x204)=minimum;return 1;}
  if(!(*(float*)(s+0x244)<=0.f)||!(*(float*)(s+0x204)<=minimum))return 1;
  s[0x1d5]++;*(float*)(s+0x204)=floor;
  unsigned type=s[0x1e9];unsigned mask=(type==1||type==2?0x40u:type==0?0x20u:0xe0u)|s[0x1e4];
  if(!yha_emit(s,q,YHA_LANDING_EFFECT,0x42,mask,1)||
     !yha_emit(s,q,YHA_LANDING_SERVICE,2,0,0)||
     !yha_emit(s,q,YHA_ANIMATION,0xce,0,0))return 0;
  s[0x280]=3;return 1;
 }
 if(phase==2){
  if(*(uint16_t*)(s+0xbc)&1)return 1;
  if(*(int16_t*)(s+0x2e4)>0){s[0x1d5]++;return yha_emit(s,q,YHA_ANIMATION,0xcf,2,0);}
  if(*(uint16_t*)(s+0x1e6)==local)return yha_emit(s,q,YHA_LOCAL_DEATH,1,0,0);
  s[0x1d5]=4;return yha_emit(s,q,YHA_REMOTE_FLAG,0x20000,0,0);
 }
 if(!(*(uint16_t*)(s+0xbc)&1)){
  if(!yha_emit(s,q,YHA_RECOVERY_ACTION,0,6,0))return 0;
  return yha_emit(s,q,YHA_RECOVERY_IMMUNITY,0,0,0);
 }
 if(!yha_emit(s,q,YHA_RECOVERY_INPUT,s[0x1d6]!=0,0x42b80000u,0))return 0;
 s[0x1d6]=(uint8_t)q->events[q->count-1].result;return 1;
}
