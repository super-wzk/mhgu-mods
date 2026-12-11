/* Opt-in owned40/6 handler. FU launch/air state is private, GU animation,
 * mode, floor query and recovery requests remain native. The outer engine
 * continues pose playback. Native539F4C is NOT called on owned updates.
 * No HP write. Nonlethal diagnostic only; native death remains a handoff.
 * Source target36 is supplied from the committed monster pose at contact.
 */
#define YAMA_SUCTION_FLIGHT_PRESENT 1
#include "yama_source_time.h"
#ifdef YAMA_FU_30HZ
#define YAMA_SUCTION_BLOW_PRESENT 1
#endif
#include "yama_gu_suction_live.c"
#include "yama_fu_hunter_launch.c"
typedef struct {
 uint32_t scratch[512];
 uint32_t hunter,invocation,active,ticks,landings,recoveries,exits,fault;
 float credit,target[4];
 uint32_t omitted_effects,input_checks;
} YamaGuSuctionFlight;
static YamaGuSuctionFlight suction_flight;
static float suction_target[4];
static uint32_t suction_target_owner,suction_target_generation;
YSL_EXPORT const YamaGuSuctionFlight*gu_suction_flight_state(void){return &suction_flight;}
YSL_EXPORT unsigned gu_suction_flight_size(void){return sizeof(suction_flight);}
YSL_EXPORT int gu_suction_flight_target(uint32_t owner,uint32_t generation,const float*p){
 if(!p||!owner||!generation)return 0;
 for(unsigned k=0;k<3;k++)if(!ycg_finite(p[k]))return 0;
 for(unsigned k=0;k<3;k++)suction_target[k]=p[k];suction_target[3]=1.f;
 suction_target_owner=owner;suction_target_generation=generation;return 1;
}
static float ysf_shift(unsigned k){return k==0?10110.f:k==2?9809.f:0.f;}
static void ysf_write(uint32_t address,float value){*(float*)(uintptr_t)address=value;}
static float ysf_read(uint32_t address){return *(float*)(uintptr_t)address;}
static void ysf_exit(unsigned reason){
 YamaGuSuctionFlight*f=&suction_flight;f->active=0;f->exits++;f->fault=reason;
 gu_suction_services_invalidate(&suction_live.services);
}
static void ysf_external_action(uint32_t hunter){
 /* This hook runs even when the outer dispatcher never calls40/6 again. */
 if(suction_flight.active&&suction_flight.hunter==hunter)ysf_exit(7);
}
static void ysf_immunity(uint32_t hunter,float ticks){
 /* FU directly assigns35E. Use GU's exact setter without skill scaling;
  * never renew launch protection during air phase1. Native timer owns decay. */
 ((void(*)(uint32_t,unsigned,float))(MAIN+0x2a6760))(hunter,1,yama_native_duration(ticks));
}
/* Once launched, the hunter no longer needs the monster pointer to stay
 * alive. Do not dereference a freed source when a completed capture expires. */
static int ysf_current(uint32_t h){
 YamaGuSuctionServices*s=&suction_live.services;
 return h&&s->hunter==h&&s->stage==YGS_ACTION_ACCEPTED&&ygs_ready(h)&&
  yga16(h+0x2506)==0x40&&yga16(h+0x250a)==6;
}
static int ysf_animation(uint8_t*scratch,unsigned source){
 if(!ysf_current(suction_flight.hunter)||!ygs_animation(&suction_live.services,source))return 0;
 *(uint16_t*)(scratch+0x324)=(uint16_t)source;*(uint16_t*)(scratch+0xbc)=1;return 1;
}
static int ysf_launch_event(void*context,uint8_t*s,YamaLaunchOutput*q,YamaHunterAirEvent*e){
 (void)context;uint32_t h=suction_flight.hunter;
 if(e->kind==YHA_ANIMATION)return ysf_animation(s,e->a);
 if(e->kind==10){
  ((void(*)(uint32_t,unsigned,unsigned,unsigned))(MAIN+0x282fd8))(h,2,0,1);
  return yga8(h+0x2505)==2;
 }
 if(e->kind==9){
  if(e->a==0xffffffffu){
   /* Native +D4 exposes the world-position vector (matrix+30), unlike
    * treating53AAD8's matrix start as a position. FU bone2 is explicit. */
   uint32_t fn=yga32(yga32(h)+0xd4);
   uint32_t p=((uint32_t(*)(uint32_t,unsigned))(uintptr_t)fn)(h,e->b);
   if(!p)return 0;
   for(unsigned k=0;k<3;k++)q->bone[k]=ysf_read(p+4*k)+ysf_shift(k);
   q->bone[3]=1.f;
  }else for(unsigned k=0;k<4;k++)q->bone[k]=suction_flight.target[k];
  return 1;
 }return 0;
}
static int ysf_air_event(void*context,uint8_t*s,YamaHunterAirEvent*e){
 (void)context;YamaGuSuctionFlight*f=&suction_flight;uint32_t h=f->hunter;
 switch(e->kind){
 case YHA_ANIMATION:return ysf_animation(s,e->a);
 case YHA_LANDING_EFFECT:
  /* Presentation is deliberately absent from this first motion diagnostic. */
  f->omitted_effects++;return 1;
 case YHA_LANDING_SERVICE:{
  *(uint8_t*)(uintptr_t)(h+0x2ed4)=1;
  uint32_t fn=yga32(yga32(h)+0x300);
  ((void(*)(uint32_t,unsigned))(uintptr_t)fn)(h,4);
  f->landings++;return yga8(h+0x2505)==4;
 }
 case YHA_RECOVERY_ACTION:{
  uint32_t fn=yga32(yga32(h)+0x7d4);suction_live.internal++;
  ((void(*)(uint32_t,unsigned,unsigned,unsigned))(uintptr_t)fn)(h,0,8,0);
  suction_live.internal--;
  if(yga16(h+0x2506)==0x40&&yga16(h+0x250a)==6)return 0;
  f->active=0;f->recoveries++;gu_suction_services_invalidate(&suction_live.services);return 1;
 }
 case YHA_RECOVERY_IMMUNITY:
  ((void(*)(uint32_t,float))(MAIN+0x2a6710))(h,yama_native_duration(12.f));return 1;
 case YHA_RECOVERY_INPUT:
  /* FU early-input helper has no audited GU mapping yet. Complete D8;
   * do not invent a native input buffer or change the animation clock. */
  f->input_checks++;e->result=0;return 1;
 default:return 0; /* lethal/remote rescue is outside the diagnostic */
 }
}
static void ysf_commit(uint8_t*s){
 uint32_t h=suction_flight.hunter;
 for(unsigned k=0;k<3;k++){
  ysf_write(h+0x40+4*k,*(float*)(s+0x200+4*k)-ysf_shift(k));
  ysf_write(h+0x1010+4*k,yama_native_velocity(*(float*)(s+0x240+4*k)));
  ysf_write(h+0x1020+4*k,yama_native_acceleration(*(float*)(s+0x250+4*k)));
 }
 *(uint32_t*)(uintptr_t)(h+0xfec)=*(uint32_t*)(s+0x1f4)&65535;
 *(uint32_t*)(uintptr_t)(h+0x14a0)=*(uint32_t*)(s+0x1f4)&65535;
 *(uint8_t*)(uintptr_t)(h+5)=s[0x1d5];
}
YSL_EXPORT int gu_suction_flight_tick(uint32_t hunter,unsigned native_parameter){
 YamaGuSuctionFlight*f=&suction_flight;YamaGuSuctionServices*service=&suction_live.services;
 if(native_parameter||!ysf_current(hunter)){
  if(f->active&&f->hunter==hunter)ysf_exit(1);
  return 0;
 }
 if(f->invocation!=service->invocation||!f->active){
  if(suction_target_owner!=service->owner||suction_target_generation!=service->generation){ysf_exit(2);return 0;}
  uint32_t landings=f->landings,recoveries=f->recoveries,exits=f->exits;
  *f=(YamaGuSuctionFlight){0};f->hunter=hunter;f->invocation=service->invocation;f->active=1;
  f->landings=landings;f->recoveries=recoveries;f->exits=exits;
  for(unsigned k=0;k<4;k++)f->target[k]=suction_target[k];
  uint8_t*s=(uint8_t*)f->scratch;
  for(unsigned k=0;k<3;k++)*(float*)(s+0x200+4*k)=ysf_read(hunter+0x40+4*k)+ysf_shift(k);
  *(uint32_t*)(s+0x1f4)=yga32(hunter+0xfec);s[0x1e9]=0;
  YamaLaunchInput input={0};input.scene=197;input.slots[0]=(YamaLaunchSlot){1,58,197};
  YamaLaunchOutput output={0};output.dispatch=ysf_launch_event;
  if(!yama_hunter_launch(s,&input,&output)){ysf_exit(3);return 0;}
  ysf_immunity(hunter,(float)*(uint16_t*)(s+0x35e));
  ysf_commit(s);return 1;
 }
 float dt=ysf_read(hunter+0x1c);
 uint32_t rate_fn=yga32(yga32(hunter)+0x90);
 dt*=((float(*)(uint32_t))(uintptr_t)rate_fn)(hunter);
 if(!ycg_finite(dt)||dt<0.f||dt>8.f){ysf_exit(4);return 0;}
 f->credit+=yama_source_delta(dt);
 while(f->credit>=1.f&&f->active){
  f->credit-=1.f;uint8_t*s=(uint8_t*)f->scratch;
  *(uint16_t*)(s+0xbc)=((unsigned(*)(uint32_t))(MAIN+0x950bcc))(hunter+0x4b0)?0:1;
  *(int16_t*)(s+0x2e4)=(int16_t)yga16(hunter+0x13d6);
  if(s[0x1d5]==1){
   /* Query the predicted position through the real GU map cache. Only its
    * successful landing response enables FU's63-unit landing predicate.
    * Unknown/outside floor must not silently become ground0. */
   for(unsigned k=0;k<3;k++){
    float p=*(float*)(s+0x200+4*k),v=*(float*)(s+0x240+4*k)+*(float*)(s+0x250+4*k);
    ysf_write(hunter+0x1000+4*k,p-ysf_shift(k));
    ysf_write(hunter+0x40+4*k,p+v-ysf_shift(k));
   }
   *(float*)(s+0x2cc)=-1.e30f;
   if(*(float*)(s+0x244)+*(float*)(s+0x254)<=0.f){
    float floor=0.f;
    if(((unsigned(*)(uint32_t,float*,float))(MAIN+0x2a84d8))(hunter,&floor,63.f)){
     if(!ycg_finite(floor)){ysf_exit(5);return 0;}
     *(float*)(s+0x2cc)=floor;
    }
   }
  }
  YamaHunterAirOutput out={0};out.dispatch=ysf_air_event;
  if(!yama_hunter_air_tick(s,&out)){ysf_exit(6);return 0;}
  f->ticks++;
  if(f->active){
   if(s[0x1d5]>=2)ysf_immunity(hunter,(float)*(uint16_t*)(s+0x35e));
   ysf_commit(s);
  }
 }
 return 1;
}

#ifdef YAMA_SUCTION_BLOW_PRESENT
#include "yama_gu_suction_blow.c"
#endif
