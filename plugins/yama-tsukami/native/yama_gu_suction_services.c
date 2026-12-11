/* Development-only GU service adapter; NOT installed or an air controller.
 * A ready contact grants one native action request. All animation and mode
 * requests execute original GU services and verify the resulting state.
 * No raw action/animation stores, no HP or position writes, no movement tick.
 * Caller must invalidate this context on ANY external action request, foreign
 * contact, hunter/owner destruction or quest change before invoking services.
 * Equal action numbers alone do not establish ownership after such an event.
 */
#include "yama_gu_suction_admission.c"
#ifndef MAIN
#define MAIN yama_main
#endif
typedef struct {
 uint32_t hunter,owner,generation,invocation,stage,fault,animation,mode;
} YamaGuSuctionServices;
enum {YGS_EMPTY=0,YGS_ACTION_ACCEPTED=1,YGS_CLOSED=2};
enum {YGS_PREFLIGHT=1,YGS_ACTION_REJECTED=2,YGS_CHANGED=3,
      YGS_ANIMATION_REJECTED=4,YGS_MODE_REJECTED=5,YGS_INVALIDATED=6};
static int ygs_fail(YamaGuSuctionServices*s,unsigned reason){
 s->stage=YGS_CLOSED;s->fault=reason;return 0;
}
static int ygs_ready(uint32_t h){
 return h&&yga8(h+0x1054)==7&&(yga8(h+0x13cc)&1)&&
    (int16_t)yga16(h+0x13d6)>0&&
    ((unsigned(*)(uint32_t))(MAIN+0x27c664))(h)==1;
}
/* Use the hunter's original logical-number converter, not an assumed common
 * array index. B49E54 is the real loaded-resource slot lookup. */
static uint32_t ygs_resource(uint32_t h,unsigned animation){
 uint32_t fn=yga32(yga32(h)+0xbc);
 unsigned encoded=((unsigned(*)(uint32_t,unsigned))(uintptr_t)fn)(h,animation);
 if(encoded==65535)return 0;
 uint32_t resource=yga32(h+0xf04+4*((encoded>>8)&15));
 return resource?((uint32_t(*)(uint32_t,unsigned))(MAIN+0xb49e54))(resource,encoded&255):0;
}
static int ygs_current(YamaGuSuctionServices*s,uint32_t owner,uint32_t generation){
 if(!s||s->stage!=YGS_ACTION_ACCEPTED)return 0;
 if(s->owner!=owner||s->generation!=generation||!owner||!generation||
    yga8(owner+0x1054)!=7||!ygs_ready(s->hunter)||
    yga16(s->hunter+0x2506)!=0x40||yga16(s->hunter+0x250a)!=6)
  return ygs_fail(s,YGS_CHANGED);
 return 1;
}
__attribute__((visibility("default"))) unsigned gu_suction_services_size(void){return sizeof(YamaGuSuctionServices);}
__attribute__((visibility("default"))) int gu_suction_request_action(
 YamaGuSuctionServices*s,YamaGuSuctionAdmission*q,uint32_t owner,
 uint32_t generation,uint32_t invocation){
 if(!s||!q||s->stage==YGS_ACTION_ACCEPTED)return 0;
 *s=(YamaGuSuctionServices){0};
 /* All four common resources are necessary for this diagnostic. Reject
  * BEFORE changing the action when readiness or any resource is absent. */
 if(q->phase!=YGA_READY||!ygs_ready(q->hunter)){
  gu_suction_invalidate(q,YGA_CHANGED);return ygs_fail(s,YGS_PREFLIGHT);
 }
 for(unsigned anim=1013;anim<=1016;anim++)if(!ygs_resource(q->hunter,anim)){
  gu_suction_invalidate(q,YGA_CHANGED);return ygs_fail(s,YGS_PREFLIGHT);
 }
 if(!gu_suction_take_ready(q,owner,generation,invocation))return ygs_fail(s,YGS_CHANGED);
 s->hunter=q->hunter;s->owner=owner;s->generation=generation;s->invocation=invocation;
 ((void(*)(uint32_t,unsigned,unsigned,unsigned))(MAIN+0x2831e0))(s->hunter,0x40,6,0);
 if(yga16(s->hunter+0x2506)!=0x40||yga16(s->hunter+0x250a)!=6||yga8(s->hunter+5))
  return ygs_fail(s,YGS_ACTION_REJECTED);
 s->stage=YGS_ACTION_ACCEPTED;return 1;
}
static int ygs_animation(YamaGuSuctionServices*s,unsigned source_animation){
 /* Corresponding common GU sequence; visual equivalence to FU D5..D8 is
  * still a separate acceptance item. Do not generalize the +800 mapping. */
 if(source_animation<0xd5||source_animation>0xd8)return ygs_fail(s,YGS_ANIMATION_REJECTED);
 unsigned logical=1013+(source_animation-0xd5);
 uint32_t record=ygs_resource(s->hunter,logical);
 if(!record)return ygs_fail(s,YGS_ANIMATION_REJECTED);
 ((void(*)(uint32_t,unsigned,float,float))(MAIN+0x281998))(s->hunter,logical,0.f,0.f);
 unsigned actual=((unsigned(*)(uint32_t))(MAIN+0x53a058))(s->hunter);
 if(actual!=logical||*(const float*)(uintptr_t)(s->hunter+0x504)!=(float)(yga32(record+8)-1)||
    yga32(s->hunter+0x5b0)!=yga32(record+0x34))return ygs_fail(s,YGS_ANIMATION_REJECTED);
 s->animation=source_animation;return 1;
}
__attribute__((visibility("default"))) int gu_suction_request_animation(
 YamaGuSuctionServices*s,uint32_t owner,uint32_t generation,unsigned source_animation){
 if(!ygs_current(s,owner,generation))return 0;
 return ygs_animation(s,source_animation);
}
__attribute__((visibility("default"))) int gu_suction_launch_mode(
 YamaGuSuctionServices*s,uint32_t owner,uint32_t generation){
 if(!ygs_current(s,owner,generation))return 0;
 ((void(*)(uint32_t,unsigned,unsigned,unsigned))(MAIN+0x282fd8))(s->hunter,2,0,1);
 uint32_t flags=yga32(s->hunter+0x2510);
 if(yga8(s->hunter+0x2505)!=2||(flags&5)!=5||(flags&0x80100002)||
    (yga32(s->hunter+0x2514)&8))return ygs_fail(s,YGS_MODE_REJECTED);
 s->mode=2;return 1;
}
__attribute__((visibility("default"))) void gu_suction_services_invalidate(YamaGuSuctionServices*s){
 if(s)ygs_fail(s,YGS_INVALIDATED);
}
