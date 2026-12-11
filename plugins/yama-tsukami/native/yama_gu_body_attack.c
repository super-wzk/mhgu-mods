/* GU native body attack slot ownership. No guessed FU->HDE conversion here:
 * caller supplies validated immutable appended HDE bytes and exact HTS index.
 * Only private owner context may bind; this helper never selects a hunter,
 * edits player HP, drives attack duration or resets an unowned native slot.
 */
#include <stdint.h>
#ifndef MAIN
#define MAIN yama_main
#endif
typedef struct {
 uint32_t actor,generation,body,hde,hts;
 uint32_t owned,slot,hit_id,source_id,index,arms,resets,replaced,fault;
} YamaGuBodyAttack;
static uint32_t gba32(uint32_t p){return *(const uint32_t*)(uintptr_t)p;}
static uint16_t gba16(uint32_t p){return *(const uint16_t*)(uintptr_t)p;}
static uint8_t gba8(uint32_t p){return *(const uint8_t*)(uintptr_t)p;}
/* FU09D25AB4..B8 captures owner+1F4 in attack+66 at construction.
 * Separate storage keeps the published 56-byte slot ABI unchanged. Each
 * live body has two descriptors; eight entries cover the four owners.
 */
typedef struct {const YamaGuBodyAttack*slot;uint32_t hit_id,yaw;} GbaHeading75;
static GbaHeading75 gba_headings75[8];
static void gba_capture75(const YamaGuBodyAttack*b){
 unsigned free=8;
 for(unsigned k=0;k<8;k++){
  if(gba_headings75[k].slot==b){free=k;break;}
  if(!gba_headings75[k].slot)free=k;
 }
 if(free<8)gba_headings75[free]=(GbaHeading75){b,b->hit_id,gba32(b->body+0x54)&65535u};
}
__attribute__((visibility("default"))) unsigned gu_body_attack_size(void){return sizeof(YamaGuBodyAttack);}
static int gba_owner(const YamaGuBodyAttack*b,uint32_t actor,uint32_t generation){
 return b&&actor&&generation&&b->actor==actor&&b->generation==generation&&
        gba32(actor+0x1428)==b->body&&gba32(actor+0x75d4)==b->hde&&gba32(actor+0x75dc)==b->hts;
}
__attribute__((visibility("default"))) int gu_body_attack_bind(
 YamaGuBodyAttack*b,uint32_t actor,uint32_t generation,unsigned slot){
 if(!b||!actor||!generation||slot>1||b->owned||b->actor)return 0;
 uint32_t body=gba32(actor+0x1428),hde=gba32(actor+0x75d4),hts=gba32(actor+0x75dc);
 if(!body||!hde||!hts)return 0;
 uint32_t hd=gba32(hde+0x64),hs=gba32(hts+0x64);
 if(!hd||!hs||gba32(hd)!=0x00454448||gba32(hd+4)!=0x20160121||
    gba32(hs)!=0x00535448||gba32(hs+4)!=0x20131015||
    !gba32(hde+0x68)||!gba32(hts+0x68))return 0;
 *b=(YamaGuBodyAttack){0};b->actor=actor;b->generation=generation;b->body=body;
 b->hde=hde;b->hts=hts;b->slot=slot;return 1;
}
__attribute__((visibility("default"))) int gu_body_attack_end(
 YamaGuBodyAttack*b,uint32_t actor,uint32_t generation){
 if(!b||!b->owned)return 1;
 if(!gba_owner(b,actor,generation)){b->fault=1;return 0;}
 uint32_t slot=b->body+0x998+0xb8*b->slot;
 /* If native code superseded our hit ID, its new attack owns the slot. */
 if(gba16(slot+0x34)!=b->hit_id){b->replaced++;b->owned=0;return 1;}
 ((void(*)(uint32_t,uint32_t))(MAIN+0x7e048))(actor,b->slot);
 if(gba8(slot+5)){b->fault=2;return 0;}
 b->owned=0;b->resets++;return 1;
}
__attribute__((visibility("default"))) int gu_body_attack_begin(
 YamaGuBodyAttack*b,uint32_t actor,uint32_t generation,unsigned source_id,
 unsigned index,const uint8_t*expected){
 if(!expected||!gba_owner(b,actor,generation)||b->fault||index>=1000)return 0;
 if((int32_t)gba32(b->body+0x370)<=0||gba16(b->body+0x3ae)||
    gba8(actor+0x73e0)||gba8(actor+0x73e1)||gba8(actor+0x73e5)||
    gba8(actor+0x1053)!=YAMA_TOWER_CARRIER||gba8(actor+0x1054)!=7||(gba8(actor+0xba44)&2))return 0;
 uint32_t hd=gba32(b->hde+0x64),hs=gba32(b->hts+0x64);
 if(index>=gba32(hd+8))return 0;
 uint32_t rec=gba32(b->hde+0x68)+32*index;
 for(unsigned k=0;k<32;k++)if(gba8(rec+k)!=expected[k])return 0;
 unsigned shape=expected[0x19];if(shape>=gba32(hs+8))return 0;
 uint32_t group=gba32(gba32(b->hts+0x68)+4*shape);
 if(!group||!gba32(group+4)||!gba32(group+8))return 0;
 uint32_t slot=b->body+0x998+0xb8*b->slot;
 if(b->owned&&!gu_body_attack_end(b,actor,generation))return 0;
 if(gba8(slot+5))return 0;
 if(!((int(*)(uint32_t,uint32_t,uint32_t,uint32_t))(MAIN+0x7dc2c))(actor,b->slot,index,0)){
  b->fault=3;return 0;
 }
 b->owned=1;b->hit_id=gba16(slot+0x34);b->source_id=source_id;b->index=index;b->arms++;
 if(!gba8(slot+5)||gba32(slot+0xc)!=actor||gba32(slot+0x84)!=b->hts||gba32(slot+0x88)!=shape){
  gu_body_attack_end(b,actor,generation);b->fault=4;return 0;
 }
 gba_capture75(b);
 /* FU records19/21 carry bit10 at+05;09C42FA0 selects the radial
  * branch before reading the captured owner heading. GU16DA90 tests
  * that same direction flag at native slot+36. Keep immutable HDE
  * records intact; apply it only to this newly owned live slot. */
 if(source_id==19||source_id==21)*(uint8_t*)(uintptr_t)(slot+0x36)|=0x10u;
 return 1;
}
