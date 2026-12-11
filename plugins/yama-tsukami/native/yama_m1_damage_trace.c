/* Observe native damage passes BEFORE FU ownership dispatch. No actor/body
 * writes, no FU thresholds, no HP-delta reconstruction. A pass is not a hit.
 * Paired97ddc entry /9a828 pre-dispatch; early returns remain explicitly open.
 */
typedef struct {
 int32_t hp;
 int16_t parts[8];
 uint16_t event;
 uint8_t hit_pending,attack_type,mode,enabled,gate,major,minor,flags[4];
} DamageSnapshot;
typedef struct {
 uint32_t serial,pass,actor,generation,body,complete,status,phase,fu_minor,updates;
 DamageSnapshot before,after;
} DamageRecord;
#ifdef M1_LIVE_RECOVERY
#include "yama_m1_reactions.c"
#endif
typedef struct {
 uint32_t magic,version,revision,serial,passes,early_or_nested,unpaired,body_changed;
 DamageRecord active[CAPACITY],records[64];
} DamageTrace;
static DamageTrace damage_trace;
#ifdef YAMA_DAMAGE_DIAGNOSTICS
static void damage_lock(void){damage_trace.revision++;__asm__ volatile("dmb ish":::"memory");}
static void damage_unlock(void){__asm__ volatile("dmb ish":::"memory");damage_trace.revision++;}
#endif
static void damage_snapshot(uint32_t a,uint32_t b,DamageSnapshot*s){
 s->hp=(int32_t)read32(b+0x370);
 for(int k=0;k<8;k++)s->parts[k]=*(int16_t*)(uintptr_t)(b+0x488+2*k);
 s->event=*(uint16_t*)(uintptr_t)(b+0x3ae);s->hit_pending=byte(b+0x444);
 s->attack_type=byte(b+0x484);s->enabled=byte(a+0x7420);
 s->gate=byte(b+0x5ccc);s->major=byte(a+0x73e0);s->minor=byte(a+0x73e1);
 for(int k=0;k<4;k++)s->flags[k]=byte(b+0x3a2+k);
}
#ifdef YAMA_DAMAGE_DIAGNOSTICS
static int damage_interesting(const DamageSnapshot*s){
 if(s->hit_pending||s->event||s->hp<=0)return 1;
 for(int k=0;k<8;k++)if(s->parts[k])return 1;
 return 0;
}
static void damage_publish(DamageRecord*r,uint32_t complete){
 r->complete=complete;
 if(!damage_interesting(&r->before)&&(!complete||!damage_interesting(&r->after))&&
    (!complete||r->before.hp==r->after.hp))return;
 uint32_t id=++damage_trace.serial;DamageRecord*d=&damage_trace.records[(id-1)&63];
 r->serial=0;*d=*r;__asm__ volatile("dmb ish":::"memory");d->serial=id;
}
EXPORT DamageTrace*m1_damage_trace(void){return &damage_trace;}
EXPORT uint32_t m1_damage_trace_size(void){return sizeof(damage_trace);}
#endif
EXPORT void m1_damage_begin(uint32_t actor){
 Instance*i=find(actor);if(!i)return;
 DamageRecord*r=&damage_trace.active[i-runtime.instances];
 if(i->status!=RUNNING&&i->status!=HANDOFF){
#ifdef YAMA_DAMAGE_DIAGNOSTICS
  if(r->pass){damage_lock();damage_trace.unpaired++;damage_publish(r,0);damage_unlock();}
#endif
  r->pass=0;
  return;
 }
 uint32_t b=read32(actor+0x1428);if(!b)return;
#ifdef M2_NATURAL
 m74_filter_status(actor);
#endif
#ifdef YAMA_DAMAGE_DIAGNOSTICS
 damage_lock();damage_trace.magic=0x484d4159;damage_trace.version=1;
 if(r->pass){damage_trace.early_or_nested++;damage_publish(r,0);}
 zero(r,sizeof(*r));
 r->status=i->status;r->phase=i->entry.phase;r->fu_minor=i->entry.minor;r->updates=i->entry.updates;
#endif
 r->pass=++damage_trace.passes;r->actor=actor;r->generation=i->generation;r->body=b;
 damage_snapshot(actor,b,&r->before);
#ifdef YAMA_DAMAGE_DIAGNOSTICS
 r->before.mode=byte(b+0x1ba);
 damage_unlock();
#endif
}
EXPORT void m1_damage_end(uint32_t actor){
 Instance*i=find(actor);if(!i)return;
 DamageRecord*r=&damage_trace.active[i-runtime.instances];
 if(!r->pass||r->actor!=actor||r->generation!=i->generation)return;
#ifdef YAMA_DAMAGE_DIAGNOSTICS
 damage_lock();
#endif
 if(read32(actor+0x1428)==r->body){
#ifdef YAMA_DAMAGE_DIAGNOSTICS
  damage_snapshot(actor,r->body,&r->after);
  r->after.mode=byte(r->body+0x1ba);
  damage_publish(r,1);
#else
  /* The reaction consumes only HP and the event from the completed pass. */
  r->after.hp=(int32_t)read32(r->body+0x370);
  r->after.event=*(uint16_t*)(uintptr_t)(r->body+0x3ae);
  r->complete=1;
#endif
#ifdef M1_LIVE_RECOVERY
  reaction_damage(i,r);
#endif
 }
#ifdef YAMA_DAMAGE_DIAGNOSTICS
 else{damage_trace.body_changed++;damage_publish(r,0);}
 damage_unlock();
#endif
 r->pass=0;
}
static void damage_destroying(Instance*i){
 DamageRecord*r=&damage_trace.active[i-runtime.instances];if(!r->pass)return;
#ifdef YAMA_DAMAGE_DIAGNOSTICS
 damage_lock();damage_trace.unpaired++;damage_publish(r,0);damage_unlock();
#endif
 r->pass=0;
}
