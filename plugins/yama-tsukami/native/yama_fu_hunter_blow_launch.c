/* Original FU09A8E0E0 phase0; accepted reaction2/minor5 only.
 * Reuse the audited Euler/VFPU arithmetic and service ABI from suction launch.
 * No target search here: preserve the yaw selected by the damage dispatcher.
 * Private scratch only. Native GU followup admission is a separate requirement.
 */
#include "yama_fu_hunter_launch.c"
__attribute__((visibility("default"))) int yama_hunter_blow_launch(uint8_t*s,YamaLaunchOutput*q){
 if(!q)return 0;
 void*ctx=q->context;
 int(*dispatch)(void*,uint8_t*,YamaLaunchOutput*,YamaHunterAirEvent*)=q->dispatch;
 yhl_zero(q,sizeof(*q));q->context=ctx;q->dispatch=dispatch;
 if(!s||((uintptr_t)s&3)||s[0x298]!=2||s[0x299]!=5||s[0x1d5])return 0;
 for(unsigned k=0;k<3;k++)if(!ycg_finite(*(float*)(s+0x200+4*k)))return 0;
 if(!dispatch){q->fault=1;return 0;}q->supported=1;
 *(uint16_t*)(s+0x35e)=2;s[0x1d5]=1;s[0x1d6]=0;*(uint32_t*)(s+0x410)&=~0x10u;
 if(!yhl_emit(s,q,1,0xd0,0,0)||!yhl_emit(s,q,9,0xffffffffu,2,0))return 0;
 if(*(float*)(s+0x204)<q->bone[1])*(float*)(s+0x204)=q->bone[1];
 *(uint16_t*)(s+0x320)=(uint16_t)*(uint32_t*)(s+0x1f4);
 if(!yhl_emit(s,q,10,2,0,1))return 0;
 s[0x29c]=0;for(unsigned k=0;k<4;k++)*(uint32_t*)(s+0x250+4*k)=0;
 if(!yhl_horizontal(*(uint32_t*)(s+0x1f4),11.5f,(float*)(s+0x240))){q->fault=4;return 0;}
 *(float*)(s+0x244)=0.f;*(float*)(s+0x254)=-.25f;*(uint32_t*)(s+0x414)=16;
 return 1;
}
