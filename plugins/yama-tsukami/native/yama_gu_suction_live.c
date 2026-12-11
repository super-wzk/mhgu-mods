/* Opt-in native suction bridge. No global reaction-number replacement.
 * Registered capture slot + generation + one consumer invocation authorize
 * an action. Every native contact/action request is observed, including
 * foreign ones. The outer owner must revoke before resetting/freeing its slot.
 * This file does not install itself or create a monster attack object.
 */
#include "yama_gu_suction_services.c"
#define YSL_EXPORT __attribute__((visibility("default")))
typedef struct {
 YamaGuSuctionAdmission admission;
 YamaGuSuctionServices services;
 uint32_t owner,generation,slot,hit_id,serial,invocation,internal;
 uint32_t contacts,pending,consumers,accepted,guards,foreign,revoked;
} YamaGuSuctionLive;
static YamaGuSuctionLive suction_live;
/* Independent ABI: keep the published140-byte live layout unchanged.
 * Record the native boundary, not an inferred identity from polling counters. */
typedef struct {
 uint32_t serial,kind,hunter,slot,owner,hit_id,reaction,strength;
 uint32_t major,minor,flags,mode,hp,invocation;
 float xyz[3],velocity[3];
} YamaSuctionContactRecord;
typedef struct {
 uint32_t serial,last_slot,last_hunter;
 YamaSuctionContactRecord records[16];
} YamaSuctionContactTrace;
static YamaSuctionContactTrace suction_contact_trace;
YSL_EXPORT unsigned gu_suction_contact_trace_size(void){return sizeof(suction_contact_trace);}
YSL_EXPORT const YamaSuctionContactTrace*gu_suction_contact_trace_state(void){return &suction_contact_trace;}
static void ysl_record(unsigned kind,uint32_t hunter,uint32_t slot,unsigned major,unsigned minor,unsigned flags){
 if(!hunter)return;
 YamaSuctionContactTrace*t=&suction_contact_trace;unsigned serial=t->serial+1;if(!serial)serial++;
 YamaSuctionContactRecord*r=&t->records[(serial-1)&15];r->serial=0;
 r->kind=kind;r->hunter=hunter;r->slot=slot;r->owner=slot?yga32(slot+0xc):0;
 r->hit_id=slot?yga16(slot+0x34):0;r->reaction=slot?yga8(slot+0x3a):0;
 r->strength=slot?yga8(slot+0x3c):0;r->major=major;r->minor=minor;r->flags=flags;
 r->mode=yga8(hunter+0x2505);r->hp=yga16(hunter+0x13d6);r->invocation=suction_live.invocation;
 for(unsigned k=0;k<3;k++){
  r->xyz[k]=*(const float*)(uintptr_t)(hunter+0x40+4*k);
  r->velocity[k]=*(const float*)(uintptr_t)(hunter+0x1010+4*k);
 }
 __asm__ volatile("dmb ish":::"memory");r->serial=serial;t->serial=serial;
}
#ifdef YAMA_SUCTION_FLIGHT_PRESENT
static void ysf_external_action(uint32_t hunter);
#endif
#ifdef YAMA_SUCTION_BLOW_PRESENT
#include "yama_gu_suction_blow_admission.c"
#endif
YSL_EXPORT const YamaGuSuctionLive*gu_suction_live_state(void){return &suction_live;}
YSL_EXPORT unsigned gu_suction_live_size(void){return sizeof(suction_live);}
static int ysl_lease(void){
 YamaGuSuctionLive*l=&suction_live;
 return l->owner&&l->generation&&l->slot&&yga8(l->slot+5)&&
  yga32(l->slot+0xc)==l->owner&&yga16(l->slot+0x34)==l->hit_id&&
  yga8(l->owner+0x1054)==7;
}
YSL_EXPORT void gu_suction_live_revoke(uint32_t owner,uint32_t generation){
 YamaGuSuctionLive*l=&suction_live;
 if(l->owner!=owner||l->generation!=generation)return;
 gu_suction_invalidate(&l->admission,YGA_STALE);
 /* A launched hunter has independent flight ownership. Do not rewind its
  * phase to launch when the capture object expires. Hunter/quest/action
  * invalidation is handled separately by the motion controller. */
 l->owner=l->generation=l->slot=l->hit_id=0;l->revoked++;
}
YSL_EXPORT int gu_suction_live_bind(uint32_t owner,uint32_t generation,uint32_t slot){
 YamaGuSuctionLive*l=&suction_live;
 if(!owner||!generation||!slot||!yga8(slot+5)||yga32(slot+0xc)!=owner||
    yga8(owner+0x1054)!=7||yga8(slot+0x3a)!=31||yga16(slot+0x36)!=0x20||
    yga8(slot+0x6d)!=2)return 0;
 unsigned id=yga16(slot+0x34);
 if(l->owner==owner&&l->generation==generation&&l->slot==slot&&l->hit_id==id)return 1;
 if(l->owner)gu_suction_live_revoke(l->owner,l->generation);
 l->owner=owner;l->generation=generation;l->slot=slot;l->hit_id=id;return 1;
}
/* Original178B00 arguments: manager, native slot, hunter, contact point. */
YSL_EXPORT void gu_suction_live_contact(uint32_t manager,uint32_t slot,uint32_t hunter,uint32_t point){
 (void)manager;(void)point;YamaGuSuctionLive*l=&suction_live;
 /* Limit observations to an admitted hunter or a live bound capture. */
 if(l->services.hunter==hunter||slot==l->slot){
  suction_contact_trace.last_slot=slot;suction_contact_trace.last_hunter=hunter;
  ysl_record(1,hunter,slot,yga16(hunter+0x2506),yga16(hunter+0x250a),0);
 }
 l->contacts++;if(!++l->serial)++l->serial;
 #ifdef YAMA_SUCTION_BLOW_PRESENT
 ysb_contact(hunter,slot,l->serial);
#endif
 gu_suction_invalidate(&l->admission,YGA_FOREIGN);
 if(!ysl_lease()||slot!=l->slot){l->foreign++;return;}
 gu_suction_contact(&l->admission,hunter,l->owner,l->generation,slot,l->serial);
}
/* Native1796CC has committed ALL pending fields and the circular hit ID. */
YSL_EXPORT void gu_suction_live_pending(uint32_t hunter,uint32_t slot){
 YamaGuSuctionLive*l=&suction_live;
 if(suction_contact_trace.last_hunter==hunter&&suction_contact_trace.last_slot==slot)
  ysl_record(2,hunter,slot,yga16(hunter+0x2506),yga16(hunter+0x250a),0);
 #ifdef YAMA_SUCTION_BLOW_PRESENT
 ysb_pending(hunter,slot);
#endif
 if(l->admission.hunter!=hunter||l->slot!=slot)return;
 if(gu_suction_pending(&l->admission,l->owner,l->generation,l->serial))l->pending++;
}
YSL_EXPORT void gu_suction_live_consumer(uint32_t hunter){
 YamaGuSuctionLive*l=&suction_live;l->consumers++;
 if(!++l->invocation)++l->invocation;
#ifdef YAMA_SUCTION_BLOW_PRESENT
 ysb_consumer(hunter,l->invocation);
#endif
 if(!gu_suction_consume_begin(&l->admission,hunter,l->owner,l->generation,l->invocation))
  gu_suction_invalidate(&l->admission,YGA_STALE);
}
/* Called ONLY at original2EF930, after native defense/HP handling. A true
 * result skips just the ordinary response dispatch and resumes2EFBA8, so
 * native pending cleanup/notifications still execute. No damage writes. */
YSL_EXPORT int gu_suction_live_reaction(uint32_t hunter,uint32_t reaction){
 YamaGuSuctionLive*l=&suction_live;
 if(l->services.hunter==hunter||l->admission.hunter==hunter)
  /* No slot dereference here: a producer may already have reclaimed it. */
  ysl_record(3,hunter,0,yga16(hunter+0x2506),yga16(hunter+0x250a),reaction);
 #ifdef YAMA_SUCTION_BLOW_PRESENT
 ysb_reaction(hunter,reaction,l->invocation);
#endif
 if(l->admission.hunter!=hunter||!ysl_lease()||l->services.stage==YGS_ACTION_ACCEPTED)return 0;
 if(!gu_suction_consume_end(&l->admission,l->owner,l->generation,l->invocation,1,reaction))return 0;
 l->internal++;
 int accepted=gu_suction_request_action(&l->services,&l->admission,l->owner,l->generation,l->invocation);
 l->internal--;if(accepted)l->accepted++;return accepted;
}
YSL_EXPORT void gu_suction_live_guard(uint32_t hunter){
 YamaGuSuctionLive*l=&suction_live;
 #ifdef YAMA_SUCTION_BLOW_PRESENT
 gu_suction_live_finish(hunter);
#endif
 if(l->admission.hunter!=hunter)return;
 if(l->admission.phase==YGA_CONSUMING){
  gu_suction_consume_end(&l->admission,l->owner,l->generation,l->invocation,2,0);l->guards++;
 }
}
/* Hook the virtual request implementation, not just2831E0: callers can
 * invoke vtable+2F8 directly. Even an equal40/6 request loses ownership. */
YSL_EXPORT void gu_suction_live_action(uint32_t hunter,unsigned major,unsigned minor,unsigned flags){
 YamaGuSuctionLive*l=&suction_live;if(l->internal)return;
#ifdef YAMA_SUCTION_BLOW_PRESENT
 ysb_action(hunter,major,minor,l->invocation);
#endif
 if(l->services.hunter==hunter){
  ysl_record(4,hunter,0,major,minor,flags);
#ifdef YAMA_SUCTION_FLIGHT_PRESENT
  ysf_external_action(hunter);
#endif
 }
 if(l->admission.hunter==hunter)gu_suction_invalidate(&l->admission,YGA_CHANGED);
 if(l->services.hunter==hunter)gu_suction_services_invalidate(&l->services);
}
