/* Additive observation only. No writes to actor/body/native state. */
typedef struct {
 uint32_t major,minor,previous_major,previous_minor,gate,body,mode,step,hp,reaction;
 float actor_xyz[3],body_xyz[3],ground_y;
 uint32_t status,phase,updates,dispatches;
} HostSnapshot;
typedef struct {
 uint32_t id,depth,caller,entry_sp,requested_major,requested_minor,requested_mode,complete;
 uint32_t stack[16];
 HostSnapshot before,after;
} ActionTrace;
typedef struct {
 uint32_t actor,generation,calls,depth,overflow,unpaired,completed,handoff_seen;
 HostSnapshot armed,handoff;
 ActionTrace active[4],recent[4],first_change;
} DiagnosticSlot;
typedef struct {
 uint32_t valid,actor,generation,reason,depth;
 HostSnapshot observed;
 ActionTrace last_completed,first_change,active[4];
} FirstIncident;
typedef struct {
 uint32_t magic,version,revision,next_id;
 DiagnosticSlot slots[CAPACITY];
 FirstIncident first;
} Diagnostic;
static Diagnostic diagnostic;
static void diag_begin(void){diagnostic.revision++;__asm__ volatile("dmb ish":::"memory");}
static void diag_end(void){__asm__ volatile("dmb ish":::"memory");diagnostic.revision++;}
static DiagnosticSlot*diag_slot(Instance*i){return &diagnostic.slots[i-runtime.instances];}
static void snapshot(Instance*i,HostSnapshot*s){
 uint32_t a=i->actor,b=read32(a+0x1428);zero(s,sizeof(*s));
 s->major=byte(a+0x73e0);s->minor=byte(a+0x73e1);
 s->previous_major=byte(a+0x73e2);s->previous_minor=byte(a+0x73e3);
 s->gate=byte(a+0x73e5);s->body=b;
 for(int k=0;k<3;k++)s->actor_xyz[k]=*(float*)(uintptr_t)(a+0x40+k*4);
 if(b){
  s->mode=byte(b+0x1ba);s->step=byte(b+0x1a1);s->hp=read32(b+0x370);
  s->reaction=*(uint16_t*)(uintptr_t)(b+0x3ae);
  for(int k=0;k<3;k++)s->body_xyz[k]=*(float*)(uintptr_t)(b+0x40+k*4);
  s->ground_y=*(float*)(uintptr_t)(b+0x5b4);
 }
 s->status=i->status;s->phase=i->entry.phase;s->updates=i->entry.updates;s->dispatches=i->dispatches;
}
static void diag_created(Instance*i){
 diag_begin();diagnostic.magic=0x444d4159;diagnostic.version=1;
 DiagnosticSlot*d=diag_slot(i);zero(d,sizeof(*d));d->actor=i->actor;d->generation=i->generation;
 diag_end();
}
static void diag_armed(Instance*i){diag_begin();snapshot(i,&diag_slot(i)->armed);diag_end();}
static void diag_handoff(Instance*i){
 DiagnosticSlot*d=diag_slot(i);if(d->handoff_seen)return;
 diag_begin();snapshot(i,&d->handoff);d->handoff_seen=1;diag_end();
}
static void diag_incident(Instance*i,uint32_t reason){
 if(diagnostic.first.valid)return;
 diag_begin();FirstIncident*f=&diagnostic.first;DiagnosticSlot*d=diag_slot(i);
 f->actor=i->actor;f->generation=i->generation;f->reason=reason;f->depth=d->depth;
 snapshot(i,&f->observed);f->first_change=d->first_change;
 if(d->completed)f->last_completed=d->recent[(d->completed-1)&3];
 for(int k=0;k<4;k++)if(k<(int)d->depth)f->active[k]=d->active[k];
 f->valid=1;diag_end();
}
EXPORT Diagnostic*m1_diagnostic(void){return &diagnostic;}
EXPORT uint32_t m1_diagnostic_size(void){return sizeof(diagnostic);}
/* ctx contains the real incoming LR and SP. Stack words are raw evidence;
 * only a verified wrapper frame layout may identify a higher caller. */
EXPORT uint32_t m1_action_begin(uint32_t actor,uint32_t major,uint32_t minor,uint32_t mode,const uint32_t*ctx){
 Instance*i=find(actor);if(!i||(i->status!=RUNNING&&i->status!=HANDOFF))return 0;
 DiagnosticSlot*d=diag_slot(i);diag_begin();d->calls++;
 if(d->depth==4){d->overflow++;diag_end();return 0;}
 ActionTrace*t=&d->active[d->depth++];zero(t,sizeof(*t));
 if(!++diagnostic.next_id)diagnostic.next_id++;
 t->id=diagnostic.next_id;t->depth=d->depth;t->caller=ctx[0];t->entry_sp=ctx[1];
 t->requested_major=major;t->requested_minor=minor;t->requested_mode=mode;
 for(int k=0;k<16;k++)t->stack[k]=read32(ctx[1]+4*k);
 snapshot(i,&t->before);uint32_t id=t->id;diag_end();return id;
}
EXPORT void m1_action_end(uint32_t actor,uint32_t id){
 if(!id)return;Instance*i=find(actor);if(!i)return;
 DiagnosticSlot*d=diag_slot(i);diag_begin();
 if(!d->depth||d->active[d->depth-1].id!=id){d->unpaired++;diag_end();return;}
 ActionTrace*t=&d->active[d->depth-1];snapshot(i,&t->after);t->complete=1;
 if(!d->first_change.id&&(t->before.major!=t->after.major||t->before.minor!=t->after.minor))d->first_change=*t;
 d->recent[d->completed++&3]=*t;
 /* An observer may run inside setAction callbacks. Complete that retained
  * in-flight record on return, without replacing the incident snapshot. */
 FirstIncident*f=&diagnostic.first;
 if(f->valid&&f->actor==actor&&f->generation==i->generation)
  for(int k=0;k<4;k++)if(f->active[k].id==id)f->active[k]=*t;
 d->depth--;diag_end();
}
