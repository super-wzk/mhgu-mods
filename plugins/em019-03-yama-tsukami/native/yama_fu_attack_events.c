/* FU09D20660 outer animation-event pass, AFTER local animation update.
 * Private aligned FU actor (0x800 bytes); never pass a GU actor pointer.
 * Call once per source update, not once per render. This owns the resource
 * reset at798/79A. Do not also execute the player's older paired-event pass.
 * Consumer calls are synchronous and ordered. A successful callback means
 * consumed, including normal factory allocation failure, not object created.
 * A failed provider stops the pass: caller must revoke ownership, not retry.
 * This component does not implement rendering, hit lifetime or generic attack
 * data. Bone positions must be the existing source-time world cache. The final
 * AUXILIARY service is the original09D20D78, not an optional omitted effect.
 */
#include <stdint.h>
enum {YE_ATTACK=1,YE_GENERIC_ATTACK,YE_ATTACHED_EFFECT,YE_POSITION_EFFECT,
      YE_EFFECT_OBJECT,YE_AUXILIARY};
typedef struct {uint32_t kind,id;float scale,xyz[3];} YamaOuterEvent;
typedef struct {
 uint32_t scene;void*context;
 int(*bone)(void*,const uint8_t*,unsigned,float[3]);
 int(*consume)(void*,uint8_t*,const YamaOuterEvent*);
} YamaOuterIO;
typedef struct {uint32_t count,fault,unhandled;YamaOuterEvent events[8];} YamaOuterOutput;
static uint16_t ye_h(const uint8_t*f,unsigned o){return *(const uint16_t*)(f+o);}
static float ye_f(const uint8_t*f,unsigned o){return *(const float*)(f+o);}
static int ye_cross(const uint8_t*f,float t){
 if(f[0xbe])return 0;
 float current=ye_f(f,0x90),end=ye_f(f,0x9c),next=current+ye_f(f,0x94);int wrapped=0;
 if(next>end){if(ye_h(f,0xbc)&2){next=ye_f(f,0x98)+(next-end);wrapped=1;}else next=end;}
 if(!(t>=current))return 0;return wrapped?next<end:t<next;
}
static int ye_emit(uint8_t*f,const YamaOuterIO*io,YamaOuterOutput*q,
 unsigned kind,unsigned id,float scale,const float*xyz){
 if(q->count>=8){q->fault=2;return 0;}
 YamaOuterEvent*e=&q->events[q->count++];*e=(YamaOuterEvent){kind,id,scale,{0,0,0}};
 if(xyz)for(unsigned k=0;k<3;k++)e->xyz[k]=xyz[k];
 if(!io->consume||!io->consume(io->context,f,e)){q->fault=1;q->unhandled|=1u<<kind;return 0;}
 return 1;
}
#define YE_SEND(kind,id,scale,xyz) do{if(!ye_emit(f,io,q,kind,id,scale,xyz))return 0;}while(0)
#define YE_HIT(id) YE_SEND(YE_ATTACK,id,0.f,0)
#define YE_ATT(id) YE_SEND(YE_ATTACHED_EFFECT,id,4.f*ye_f(f,0x220),0)
#define YE_GENERIC(id) do{float p[3];for(unsigned k=0;k<3;k++)p[k]=ye_f(f,0x200+4*k);YE_SEND(YE_GENERIC_ATTACK,id,0.f,p);}while(0)
__attribute__((visibility("default"))) unsigned yama_outer_output_size(void){return sizeof(YamaOuterOutput);}
__attribute__((visibility("default"))) int yama_outer_events(uint8_t*f,const YamaOuterIO*io,YamaOuterOutput*q){
 if(!q)return 0;*q=(YamaOuterOutput){0};
 if(!f||((uintptr_t)f&3)||!io||io->scene>65535){q->fault=3;return 0;}
 unsigned resource=ye_h(f,0x324);
 if((int16_t)ye_h(f,0x798)!=(int)resource){f[0x79a]=0;*(uint16_t*)(f+0x798)=(uint16_t)resource;}
 int clip=(int16_t)ye_h(f,0x798)-1000;
 switch(clip){
 case 6:
  if(ye_cross(f,2.f*ye_f(f,0x4b0))){YE_GENERIC(10);}
  if(ye_cross(f,100.f)){YE_GENERIC(10);}break;
 case 9:if(ye_cross(f,36.f)){YE_ATT(0);YE_HIT(20);}break;
 case 21:if(ye_cross(f,74.f)){YE_ATT(19);}break;
 case 30:case 31:case 34:case 35:{
  unsigned id=clip==30?2:clip==31?4:clip==34?6:8;
  if(ye_cross(f,44.f)){YE_HIT(id);}
  if(ye_cross(f,clip<34?148.f:124.f)){YE_HIT(id+1);}break;
 }
 case 32:case 33:if(ye_cross(f,56.f)){YE_HIT(clip==32?12:13);}break;
 case 36:if(ye_cross(f,156.f)){YE_HIT(10);YE_HIT(21);}break;
 case 42:if(ye_cross(f,50.f)){YE_HIT(14);YE_HIT(21);}break;
 case 43:if(ye_cross(f,42.f)){YE_HIT(15);YE_HIT(21);}break;
 case 63:if(ye_cross(f,182.f)){YE_ATT(0);}break;
 case 52:
  if(ye_cross(f,70.f)){YE_HIT(22);}
  if(ye_cross(f,156.f)&&ye_h(f,0x29a)==io->scene){
   float p[3];
   if(!io->bone||!io->bone(io->context,f,2,p)){q->fault=4;return 0;}
   p[1]-=300.f*ye_f(f,0x224);
   YE_SEND(YE_POSITION_EFFECT,32,4.3f*ye_f(f,0x220),p);
   YE_SEND(YE_POSITION_EFFECT,33,4.3f*ye_f(f,0x220),p);
   YE_SEND(YE_EFFECT_OBJECT,0,0.f,0);YE_GENERIC(11);
  }break;
 case 53:
  if(ye_cross(f,86.f)){YE_HIT(11);}
  if(ye_cross(f,122.f)){YE_ATT(11);YE_HIT(19);}break;
 case 54:if(ye_cross(f,84.f)){YE_ATT(19);}break;
 default:break;
 }
 YE_SEND(YE_AUXILIARY,0,0.f,0);return 1;
}
#undef YE_SEND
#undef YE_HIT
#undef YE_ATT
#undef YE_GENERIC
