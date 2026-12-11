/* Source16 followup admission. Native direction chooses40/25 or40/36 itself.
 * Only a registered source16 packet during owned suction may authorize it. Pending data
 * is copied while the slot is alive; subsequent consumers never dereference
 * that slot. End-of-response clears unused authorization synchronously. */
typedef struct {
 YamaGuSuctionAdmission packet;
 uint32_t owner,generation,slot,hit_id,armed,accepted,hunter,invocation;
 uint32_t contacts,admitted,rejected;
} YamaGuBlowAdmission;
static YamaGuBlowAdmission suction_blow_admission;
static int ysf_owned_by(uint32_t h,uint32_t owner,uint32_t generation);
static void ysb_external_action(uint32_t h);
YSL_EXPORT unsigned gu_suction_blow_admission_size(void){return sizeof(YamaGuBlowAdmission);}
YSL_EXPORT const YamaGuBlowAdmission*gu_suction_blow_admission_state(void){return &suction_blow_admission;}
YSL_EXPORT void gu_suction_blow_revoke(uint32_t owner,uint32_t generation){
 YamaGuBlowAdmission*b=&suction_blow_admission;
 if(b->owner!=owner||b->generation!=generation)return;
 b->owner=b->generation=b->slot=b->hit_id=b->armed=0;
 gu_suction_invalidate(&b->packet,YGA_STALE);
 /* A launched hunter owns its continuation even after the source expires. */
}
YSL_EXPORT int gu_suction_blow_bind(uint32_t owner,uint32_t generation,uint32_t slot){
 YamaGuBlowAdmission*b=&suction_blow_admission;
 if(!owner||!generation||!slot||!yga8(slot+5)||yga32(slot+0xc)!=owner||
    yga8(owner+0x1054)!=7||yga8(slot+0x3a)!=2||yga8(slot+0x6d)!=2)return 0;
 unsigned id=yga16(slot+0x34);
 if(b->owner==owner&&b->generation==generation&&b->slot==slot&&b->hit_id==id)return 1;
 if(b->owner)gu_suction_blow_revoke(b->owner,b->generation);
 b->owner=owner;b->generation=generation;b->slot=slot;b->hit_id=id;return 1;
}
static void ysb_contact(uint32_t h,uint32_t slot,unsigned serial){
 YamaGuBlowAdmission*b=&suction_blow_admission;YamaGuSuctionAdmission*q=&b->packet;
 b->contacts++;b->armed=0;gu_suction_invalidate(q,YGA_FOREIGN);
 if(!b->owner||!b->generation||slot!=b->slot||!ysf_owned_by(h,b->owner,b->generation)||
    yga8(h+0x31e0)||yga8(h+0x31e8)>=20||!yga8(slot+5)||
    yga32(slot+0xc)!=b->owner||yga16(slot+0x34)!=b->hit_id||yga8(slot+0x3a)!=2)return;
 *q=(YamaGuSuctionAdmission){0};q->hunter=h;q->owner=b->owner;q->generation=b->generation;
 q->slot=slot;q->hit_id=b->hit_id;q->serial=serial;q->history_before=yga8(h+0x31e8);q->phase=YGA_CONTACT;
}
static void ysb_pending(uint32_t h,uint32_t slot){
 YamaGuBlowAdmission*b=&suction_blow_admission;YamaGuSuctionAdmission*q=&b->packet;
 if(q->phase!=YGA_CONTACT||q->hunter!=h||q->slot!=slot)return;
 q->history_after=(q->history_before+1)%20;q->flags=yga16(h+0x3214);q->yaw=yga16(h+0x3218);
 q->reaction=yga8(h+0x3216);q->strength=yga8(h+0x3217);q->damage=(int16_t)yga16(h+0x321c);
 if(q->reaction!=2||q->damage<0||!yga_packet(q)){gu_suction_invalidate(q,YGA_CHANGED);return;}
 q->phase=YGA_PENDING;
}
static void ysb_consumer(uint32_t h,unsigned invocation){
 YamaGuBlowAdmission*b=&suction_blow_admission;YamaGuSuctionAdmission*q=&b->packet;b->armed=0;
 if(q->phase!=YGA_PENDING||q->hunter!=h||!yga_packet(q)||
    q->owner!=b->owner||q->generation!=b->generation||!ysf_owned_by(h,q->owner,q->generation)){
  gu_suction_invalidate(q,YGA_STALE);return;
 }
 q->phase=YGA_CONSUMING;q->consumer_serial=invocation;
}
static void ysb_reaction(uint32_t h,unsigned reaction,unsigned invocation){
 YamaGuBlowAdmission*b=&suction_blow_admission;YamaGuSuctionAdmission*q=&b->packet;
 b->armed=q->phase==YGA_CONSUMING&&q->hunter==h&&q->consumer_serial==invocation&&
  reaction==2&&yga_packet(q)&&ysf_owned_by(h,q->owner,q->generation)&&ygs_ready(h);
 if(b->armed){b->hunter=h;b->invocation=invocation;}
}
static void ysb_action(uint32_t h,unsigned major,unsigned minor,unsigned invocation){
 YamaGuBlowAdmission*b=&suction_blow_admission;
 int take=b->armed&&b->hunter==h&&b->invocation==invocation&&major==0x40&&(minor==25||minor==36)&&ygs_ready(h);
 /* Any external request, including an equal action, cancels older motion. */
 if(b->hunter==h){ysb_external_action(h);b->accepted=0;}
 b->armed=0;gu_suction_invalidate(&b->packet,YGA_CHANGED);
 if(take){b->accepted=1;b->admitted++;}else b->rejected++;
}
YSL_EXPORT void gu_suction_live_finish(uint32_t h){
 YamaGuBlowAdmission*b=&suction_blow_admission;
 if(b->packet.hunter==h){b->armed=0;gu_suction_invalidate(&b->packet,YGA_TAKEN);}
}
