#ifndef YAMA_FU_HUNTER_AIR_C
#define YAMA_FU_HUNTER_AIR_C
/* FU09A8E680(param2), phases1..4 after launch initialization.
 * PRIVATE aligned 0x800-byte scratch only; never pass a GU hunter pointer.
 * Physics executes original08865E94 XYZ velocity-before-position additions.
 * Bone/target/yaw selection, initial launch and the outer collision scheduler
 * are not this entry. Animation, effects, landing, action requests and getup
 * helpers are synchronous services. Emitted requests are not accepted states.
 */
#include <stdint.h>

typedef struct {uint32_t kind,a,b,c,result;} YamaHunterAirEvent;
typedef struct YamaHunterAirOutput YamaHunterAirOutput;
struct YamaHunterAirOutput {
 uint32_t supported,count,fault,local_slot;
 YamaHunterAirEvent events[6];
 void *context;
 int (*dispatch)(void*,uint8_t*,YamaHunterAirEvent*);
};
enum {YHA_ANIMATION=1,YHA_LANDING_EFFECT=2,YHA_LANDING_SERVICE=3,
      YHA_LOCAL_DEATH=4,YHA_REMOTE_FLAG=5,YHA_RECOVERY_ACTION=6,
      YHA_RECOVERY_IMMUNITY=7,YHA_RECOVERY_INPUT=8};

static int yha_emit(uint8_t*s,YamaHunterAirOutput*q,unsigned kind,
                    unsigned a,unsigned b,unsigned c){
 if(q->count>=6){q->fault=2;return 0;}
 YamaHunterAirEvent*e=&q->events[q->count++];
 *e=(YamaHunterAirEvent){kind,a,b,c,0};
 if(!q->dispatch(q->context,s,e)){q->fault=1;return 0;}
 return 1;
}
static void yha_integrate(uint8_t*s){
 /* Original vadd.t preserves both fourth components, despite lv.q/sv.q. */
 for(unsigned i=0;i<3;i++){
  float v=*(float*)(s+0x240+4*i)+*(float*)(s+0x250+4*i);
  *(float*)(s+0x240+4*i)=v;
  *(float*)(s+0x200+4*i)=*(float*)(s+0x200+4*i)+v;
 }
}
__attribute__((visibility("default"))) unsigned yama_hunter_air_output_size(void){
 return sizeof(YamaHunterAirOutput);
}
__attribute__((visibility("default"))) int yama_hunter_air_tick(
 uint8_t*s,YamaHunterAirOutput*q){
 if(!q)return 0;
 void*ctx=q->context;unsigned local=q->local_slot;
 int(*dispatch)(void*,uint8_t*,YamaHunterAirEvent*)=q->dispatch;
 *q=(YamaHunterAirOutput){0};q->context=ctx;q->local_slot=local;q->dispatch=dispatch;
 if(!s||((uintptr_t)s&3)||s[0x1d5]<1||s[0x1d5]>4||local>255)return 0;
 if(s[0x1d5]==4){q->supported=1;return 1;}
 if(!dispatch){q->fault=1;return 0;}
 q->supported=1;
 unsigned phase=s[0x1d5];
 if(phase==1){
  if(!(*(uint16_t*)(s+0xbc)&1)){
   unsigned anim=*(uint16_t*)(s+0x324);
   if((anim==0xd5||anim==0xdb)&&!yha_emit(s,q,YHA_ANIMATION,0xd6,0,0))return 0;
  }
  yha_integrate(s);
  if(!(*(float*)(s+0x244)<=0.f))return 1;
  float floor=*(float*)(s+0x2cc);
  if(!(*(float*)(s+0x204)<=63.f+floor))return 1;
  *(uint16_t*)(s+0x35e)=2;s[0x1d5]++;
  /* Original08866284 reads these fields at the event, not at tick entry. */
  unsigned type=s[0x1e9];
  unsigned mask=(type==1||type==2?0x40u:type==0?0x20u:0xe0u)|s[0x1e4];
  if(!yha_emit(s,q,YHA_LANDING_EFFECT,0x42,mask,1))return 0;
  if(!yha_emit(s,q,YHA_LANDING_SERVICE,2,0,0))return 0;
  if(!yha_emit(s,q,YHA_ANIMATION,0xd7,0,0))return 0;
  *(float*)(s+0x204)=*(float*)(s+0x2cc);s[0x280]=3;
  return 1;
 }
 *(uint16_t*)(s+0x35e)=2;
 if(phase==2){
  if(*(uint16_t*)(s+0xbc)&1)return 1;
  if(*(int16_t*)(s+0x2e4)>0){
   s[0x1d5]++;
   unsigned yaw=*(uint32_t*)(s+0x1f4)+0x8000u;
   *(uint32_t*)(s+0x1f4)=yaw&65535u;*(uint16_t*)(s+0x320)=(uint16_t)yaw;
   return yha_emit(s,q,YHA_ANIMATION,0xd8,0,0);
  }
  if(*(uint16_t*)(s+0x1e6)==local)
   return yha_emit(s,q,YHA_LOCAL_DEATH,3,2,0);
  s[0x1d5]=4;
  return yha_emit(s,q,YHA_REMOTE_FLAG,0x20000,0,0);
 }
 if(!(*(uint16_t*)(s+0xbc)&1)){
  if(!yha_emit(s,q,YHA_RECOVERY_ACTION,0,8,0))return 0;
  return yha_emit(s,q,YHA_RECOVERY_IMMUNITY,0,0,0);
 }
 if(!yha_emit(s,q,YHA_RECOVERY_INPUT,s[0x1d6]!=0,0x42980000u,0))return 0;
 s[0x1d6]=(uint8_t)q->events[q->count-1].result;
 return 1;
}

#endif
