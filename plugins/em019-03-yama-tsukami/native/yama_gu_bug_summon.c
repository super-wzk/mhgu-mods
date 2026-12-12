/* GU task-record registration and synchronous admission for FU release events.
 * 5FA14 is the same consumer used by GU's deferred summon queue. Calling it
 * after resource readiness preserves FU's synchronous factory boundary without
 * treating an enqueued request as an actor. Native manager owns every actor.
 * This file changes no native AI, timers, HP, attack records or resource data.
 */
#include <stdint.h>
#ifndef YGB_MAIN
#define YGB_MAIN yama_main
#endif
#define YGB_API __attribute__((visibility("default")))
/* Zero-based native/name row135 is GreatThunderbug. Row136 is Conga.
 * The editor CSV is one-based; its136 must not become native row136. */
#define YGB_SPECIES 0x1011u
typedef struct {
 uint32_t manager,resources,resource,requested,cro,cache_owned,cache_slot;
 uint32_t ready,fault,polls,requests,created,removed,missed;
 uint32_t attack_data,hit_size;
 uint32_t actors[4],records[4],identities[4],bodies[4];
} YamaGuBugs;
static uint32_t ygb32(uint32_t p){return *(const uint32_t*)(uintptr_t)p;}
static uint16_t ygb16(uint32_t p){return *(const uint16_t*)(uintptr_t)p;}
static uint8_t ygb8(uint32_t p){return *(const uint8_t*)(uintptr_t)p;}
static void ygb_w8(uint32_t p,uint8_t v){*(uint8_t*)(uintptr_t)p=v;}
static void ygb_w16(uint32_t p,uint16_t v){*(uint16_t*)(uintptr_t)p=v;}
static int ygb_stable(const YamaGuBugs*s){return s->manager&&s->manager==ygb32(YGB_MAIN+0x1851fe0)&&s->resources==ygb32(YGB_MAIN+0x18571e8);}
static int ygb_actor(const YamaGuBugs*s,unsigned k){
 uint32_t a=s->actors[k],b=s->bodies[k];if(!a||!b)return 0;
 /* Compare registry pointers before dereferencing a possibly retired actor. */
 unsigned slot=10;for(unsigned j=0;j<10;j++)if(ygb32(s->manager+0x1c+4*j)==a){slot=j;break;}
 return slot<10&&ygb16(a+0xb5f0)==YGB_SPECIES&&ygb32(a+0x1428)==b&&ygb16(b+0x1b6)==s->identities[k];
}
/* The distinct resource keys live in the owner's body ARC. The native
 * cache lookup returns the resource reference used by the attack slot.
 * Bind only across native attack construction, so the bug's destructor
 * still sees the original factory-owned resource fields. */
static uint32_t ygb_private_resource(uint32_t crc, uint32_t kind){
 uint32_t cache=ygb32(YGB_MAIN+0x2126a64);
 if(!cache)return 0;
 uint32_t lookup=ygb32(ygb32(cache)+14*4);
 return ((uint32_t(*)(uint32_t,uint32_t,uint32_t,uint32_t))lookup)(cache,lookup,crc,kind);
}
static unsigned ygb_arm_attack(const YamaGuBugs*s,uint32_t actor,unsigned slot,unsigned attack,unsigned ticks){
 uint32_t *attack_resource=(uint32_t*)(uintptr_t)(actor+0x75d4);
 uint32_t *shape_resource=(uint32_t*)(uintptr_t)(actor+0x75dc);
 uint32_t old_attack=*attack_resource,old_shape=*shape_resource;
 *attack_resource=s->attack_data;*shape_resource=s->hit_size;
 unsigned result=((unsigned(*)(uint32_t,unsigned,unsigned,unsigned))(YGB_MAIN+0x7dc2c))(actor,slot,attack,ticks);
 *attack_resource=old_attack;*shape_resource=old_shape;
 return result;
}
YGB_API unsigned yama_gu_bugs_size(void){return sizeof(YamaGuBugs);}
YGB_API int yama_gu_bugs_poll(YamaGuBugs*s){
 if(!s||s->fault)return -1;s->polls++;
 if(!s->manager){
  s->manager=ygb32(YGB_MAIN+0x1851fe0);s->resources=ygb32(YGB_MAIN+0x18571e8);
  if(!s->manager||!s->resources){s->manager=s->resources=0;return 0;}
 }
 if(!ygb_stable(s)){s->fault=1;return -1;}
 if(!s->requested){
  /* A private owner key prevents releasing a task manager's existing request. */
  s->resource=((uint32_t(*)(uint32_t,unsigned,unsigned,unsigned,void*))(YGB_MAIN+0x1529a8))(s->resources,0x30,YGB_SPECIES,0,s);
  s->requested=1;if(!s->resource){s->fault=2;return -1;}
  ((unsigned(*)(unsigned))(YGB_MAIN+0x4ed9c))(YGB_SPECIES);s->cro=1;
 }
 unsigned flags=ygb8(s->resource+0x50);
 if(flags&0x50){s->fault=3;return -1;}
 if(!(flags&1))return 0;
 uint32_t cm=ygb32(YGB_MAIN+0x188c258);
 static const char name[]="roEms017.cro";
 if(!cm||!((unsigned(*)(uint32_t,const char*))(YGB_MAIN+0x3cd4c8))(cm,name))return 0;
 uint32_t dti=YGB_MAIN+0x1851b38,vt=ygb32(dti);
 if(!vt||!ygb32(vt+8))return 0;
 unsigned slot=((unsigned(*)(uint32_t,unsigned))(YGB_MAIN+0x68984))(s->manager,YGB_SPECIES);
 if(slot==6){
  unsigned free_slot=6;for(unsigned k=0;k<6;k++)if(!ygb8(s->manager+0x2551+8*k)){free_slot=k;break;}
  if(free_slot==6){s->fault=4;return -1;}
  ((unsigned(*)(uint32_t,unsigned))(YGB_MAIN+0x68a70))(s->manager,YGB_SPECIES);
  slot=((unsigned(*)(uint32_t,unsigned))(YGB_MAIN+0x68984))(s->manager,YGB_SPECIES);
  s->cache_owned=1;
 }
 if(slot>=6||ygb32(s->manager+0x254c+8*slot)!=s->resource){s->fault=5;return -1;}
 if(!s->attack_data)s->attack_data=ygb_private_resource(0x7c968a36u,0x70bb64bau);
 if(!s->hit_size)s->hit_size=ygb_private_resource(0x0d514847u,0x5653c1b0u);
 if(!s->attack_data||!s->hit_size)return 0;
 uint32_t hd=ygb32(s->attack_data+0x64),hs=ygb32(s->hit_size+0x64);
 if(!hd||!hs||ygb32(hd+8)!=3||ygb32(hs+8)!=2){s->fault=7;return -1;}
 s->cache_slot=slot;s->ready=1;return 1;
}
/* Count all live same-species actors, independently of area/owner, like FU.
 * GU has ten manager slots; caller pads the remaining FU census slots empty. */
YGB_API unsigned yama_gu_bugs_census(YamaGuBugs*s){
 if(!s||!ygb_stable(s))return 0;unsigned n=0;
 for(unsigned k=0;k<10;k++){uint32_t a=ygb32(s->manager+0x1c+4*k);if(a&&ygb16(a+0xb5f0)==YGB_SPECIES)n++;}return n;
}
YGB_API uint32_t yama_gu_bugs_allocate(YamaGuBugs*s,uint16_t owner,unsigned area){
 if(!s)return 0;s->requests++;
 if(!s->ready||s->fault||!ygb_stable(s)||area!=7){s->missed++;return 0;}
 unsigned k=4;for(unsigned j=0;j<4;j++)if(!ygb_actor(s,j)){k=j;break;}
 if(k==4){s->missed++;return 0;}
 unsigned free_actor=0;for(unsigned j=0;j<10;j++)if(!ygb32(s->manager+0x1c+4*j)){free_actor=1;break;}
 if(!free_actor){s->missed++;return 0;}
 uint32_t old=s->records[k];
 /* A dead native actor may leave a retained task record. Reuse only this
  * owner's record after it is no longer present in the actor registry. */
 if(old&&ygb8(old+8)&&ygb16(old+4)==YGB_SPECIES&&ygb16(old+6)==s->identities[k])ygb_w8(old+8,0);
 uint32_t identity=0xf100u;
 for(;;identity++){
  unsigned used=0;for(unsigned j=0;j<64;j++){uint32_t r=s->manager+0x1210+0x4c*j;if(ygb8(r+8)&&ygb16(r+6)==identity){used=1;break;}}
  if(!used)break;
 }
 uint8_t descriptor[7]={0,7,3,0,0,0,0};
 uint32_t r=((uint32_t(*)(uint32_t,unsigned,const uint8_t*,unsigned,unsigned))(YGB_MAIN+0x5ebb4))(s->manager,YGB_SPECIES,descriptor,identity,0);
 if(!r){s->missed++;return 0;}
 s->records[k]=r;s->identities[k]=identity;s->actors[k]=s->bodies[k]=0;
 ygb_w16(r+0x24,owner);
 ygb_w8(r+0xb,0); /* 6B190: leave dormant state before native admission. */
 uint32_t a=((uint32_t(*)(uint32_t,uint32_t))(YGB_MAIN+0x5fa14))(s->manager,r);
 if(!a){s->missed++;return 0;}
 uint32_t b=ygb32(a+0x1428);
 s->actors[k]=a;s->bodies[k]=b;
 if(!b||!ygb_actor(s,k)){s->fault=6;return 0;}
 ygb_w8(b+0x1a5,2);s->created++;return a;
}
YGB_API int yama_gu_bugs_place(YamaGuBugs*s,uint32_t actor,const float*xyz,uint32_t yaw){
 if(!s||!xyz||!ygb_stable(s))return 0;
 for(unsigned k=0;k<4;k++)if(s->actors[k]==actor&&ygb_actor(s,k)){
  uint32_t b=s->bodies[k];
  for(unsigned j=0;j<3;j++){
   union{float f;uint32_t u;}v={xyz[j]};if((v.u&0x7f800000u)==0x7f800000u)return 0;
  }
  for(unsigned j=0;j<3;j++){
   *(float*)(uintptr_t)(b+0x40+4*j)=xyz[j];*(float*)(uintptr_t)(actor+0x40+4*j)=xyz[j];
   uint32_t angle=j==1?(yaw&65535u):0u;
   *(uint32_t*)(uintptr_t)(b+0x50+4*j)=angle;*(uint32_t*)(uintptr_t)(actor+0x50+4*j)=angle;
  }
  return 1;
 }
 return 0;
}
YGB_API int yama_gu_bugs_close(YamaGuBugs*s){
 if(!s)return 1;if(!s->manager)return 1;if(!ygb_stable(s))return 0;
 for(unsigned k=0;k<4;k++){
  if(ygb_actor(s,k)){
   ((void(*)(uint32_t))(YGB_MAIN+0x7e084))(s->actors[k]);
   ((void(*)(uint32_t,uint32_t))(YGB_MAIN+0x5d4fc))(s->manager,s->actors[k]);
   s->removed++;
  }
  s->actors[k]=s->bodies[k]=0;
  uint32_t r=s->records[k];
  if(r&&ygb16(r+4)==YGB_SPECIES&&ygb16(r+6)==s->identities[k]){ygb_w8(r+8,0);ygb_w8(r+0xb,0);}
  s->records[k]=0;
 }
 /* Native cache is task-owned after registration, and task teardown releases
  * that retain. Only the private request and CRO reference are released here. */
 if(s->requested&&s->resource)((void(*)(uint32_t,unsigned,unsigned,unsigned,void*))(YGB_MAIN+0x152ef8))(s->resources,0x30,YGB_SPECIES,0,s);
 if(s->cro)((unsigned(*)(unsigned))(YGB_MAIN+0x4edec))(YGB_SPECIES);
 if(s->attack_data)((void(*)(uint32_t))(YGB_MAIN+0x887660))(s->attack_data);
 if(s->hit_size)((void(*)(uint32_t))(YGB_MAIN+0x887660))(s->hit_size);
 s->attack_data=s->hit_size=0;
 s->requested=s->cro=s->ready=0;s->resource=0;return 1;
}
