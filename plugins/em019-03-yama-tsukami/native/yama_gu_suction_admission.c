/* Development-only identity bridge. Never writes a GU hunter or dispatches
 * an action. A native contact hook supplies the bound live slot, followed by
 * its pending-store checkpoint and the SAME hunter-consumer invocation.
 * Not a replacement for geometry, evasion, guard, HP or animation services.
 * A ready token permits an action request, NOT motion ownership.
 */
#include <stdint.h>
typedef struct {
 uint32_t hunter,owner,generation,slot,hit_id,serial,phase,reason;
 uint32_t history_before,history_after,consumer_serial;
 uint16_t flags,yaw;
 uint8_t reaction,strength;
 int16_t damage;
} YamaGuSuctionAdmission;
enum {YGA_EMPTY=0,YGA_CONTACT=1,YGA_PENDING=2,YGA_CONSUMING=3,YGA_READY=4,YGA_CLOSED=5};
enum {YGA_STALE=1,YGA_FOREIGN=2,YGA_GUARD=3,YGA_OTHER_PATH=4,YGA_CHANGED=5,YGA_TAKEN=6};
static uint8_t yga8(uint32_t p){return *(const uint8_t*)(uintptr_t)p;}
static uint16_t yga16(uint32_t p){return *(const uint16_t*)(uintptr_t)p;}
static uint32_t yga32(uint32_t p){return *(const uint32_t*)(uintptr_t)p;}
static int yga_close(YamaGuSuctionAdmission*q,unsigned reason){
 q->phase=YGA_CLOSED;q->reason=reason;return 0;
}
static int yga_live(const YamaGuSuctionAdmission*q,uint32_t owner,uint32_t generation){
 return owner&&generation&&q->owner==owner&&q->generation==generation&&q->hunter&&q->slot&&
   yga32(q->slot+0xc)==owner&&yga16(q->slot+0x34)==q->hit_id&&
   yga8(q->slot+5)&&yga8(q->hunter+0x1054)==7&&yga8(owner+0x1054)==7;
}
static int yga_packet(const YamaGuSuctionAdmission*q){
 uint32_t h=q->hunter;
 return yga8(h+0x31e0)==1&&yga8(h+0x31e8)==q->history_after&&
   yga16(h+0x31ea+2*q->history_before)==q->hit_id&&
   yga16(h+0x3214)==q->flags&&yga16(h+0x3218)==q->yaw&&
   yga8(h+0x3216)==q->reaction&&yga8(h+0x3217)==q->strength&&
   (int16_t)yga16(h+0x321c)==q->damage;
}
__attribute__((visibility("default"))) unsigned gu_suction_admission_size(void){return sizeof(YamaGuSuctionAdmission);}
__attribute__((visibility("default"))) int gu_suction_contact(
 YamaGuSuctionAdmission*q,uint32_t hunter,uint32_t owner,uint32_t generation,
 uint32_t slot,uint32_t serial){
 if(!q||!hunter||!owner||!generation||!slot||!serial)return 0;
 /* Every new contact invalidates earlier pending identity, including foreign
  * contact. Caller must invalidate on all native writes, not just our slot. */
 *q=(YamaGuSuctionAdmission){0};q->phase=YGA_CLOSED;
 if(yga8(hunter+0x31e0)||yga8(hunter+0x31e8)>=20||
    yga8(slot+0x3a)!=31||yga16(slot+0x36)!=0x20||yga8(slot+0x6d)!=2)return 0;
 q->hunter=hunter;q->owner=owner;q->generation=generation;q->slot=slot;
 q->hit_id=yga16(slot+0x34);q->serial=serial;q->history_before=yga8(hunter+0x31e8);
 if(!yga_live(q,owner,generation))return yga_close(q,YGA_STALE);
 q->phase=YGA_CONTACT;return 1;
}
__attribute__((visibility("default"))) int gu_suction_pending(
 YamaGuSuctionAdmission*q,uint32_t owner,uint32_t generation,uint32_t serial){
 if(!q||q->phase!=YGA_CONTACT)return 0;
 if(q->serial!=serial||!yga_live(q,owner,generation))return yga_close(q,YGA_STALE);
 uint32_t h=q->hunter;q->history_after=(q->history_before+1u)%20u;
 q->flags=yga16(h+0x3214);q->yaw=yga16(h+0x3218);q->reaction=yga8(h+0x3216);
 q->strength=yga8(h+0x3217);q->damage=(int16_t)yga16(h+0x321c);
 if(q->reaction!=31||q->flags!=0x20||q->damage<0||!yga_packet(q))return yga_close(q,YGA_CHANGED);
 q->phase=YGA_PENDING;return 1;
}
__attribute__((visibility("default"))) int gu_suction_consume_begin(
 YamaGuSuctionAdmission*q,uint32_t hunter,uint32_t owner,uint32_t generation,uint32_t invocation){
 if(!q||q->phase!=YGA_PENDING)return 0;
 if(!invocation||q->hunter!=hunter||!yga_live(q,owner,generation)||!yga_packet(q))return yga_close(q,YGA_STALE);
 q->consumer_serial=invocation;q->phase=YGA_CONSUMING;return 1;
}
/* outcome1 is observed ORIGINAL 2EF930 with r6=31; outcome2 is observed
 * original guard acceptance 2F0790. Other exits cannot admit suction.
 * HP>0 restricts this initial adapter to the low-damage diagnostic. Full
 * FU zero-HP capture requires independently audited deferred GU fainting. */
__attribute__((visibility("default"))) int gu_suction_consume_end(
 YamaGuSuctionAdmission*q,uint32_t owner,uint32_t generation,uint32_t invocation,
 uint32_t outcome,uint32_t effective_reaction){
 if(!q||q->phase!=YGA_CONSUMING)return 0;
 if(q->consumer_serial!=invocation||!yga_live(q,owner,generation)||!yga_packet(q))return yga_close(q,YGA_STALE);
 if(outcome==2)return yga_close(q,YGA_GUARD);
 if(outcome!=1||effective_reaction!=31||(int16_t)yga16(q->hunter+0x13d6)<=0)return yga_close(q,YGA_OTHER_PATH);
 q->phase=YGA_READY;return 1;
}
__attribute__((visibility("default"))) int gu_suction_take_ready(
 YamaGuSuctionAdmission*q,uint32_t owner,uint32_t generation,uint32_t invocation){
 if(!q||q->phase!=YGA_READY)return 0;
 if(q->consumer_serial!=invocation||!yga_live(q,owner,generation)||!yga_packet(q))return yga_close(q,YGA_STALE);
 q->phase=YGA_CLOSED;q->reason=YGA_TAKEN;return 1;
}
__attribute__((visibility("default"))) void gu_suction_invalidate(YamaGuSuctionAdmission*q,unsigned reason){
 if(q)yga_close(q,reason?reason:YGA_FOREIGN);
}
