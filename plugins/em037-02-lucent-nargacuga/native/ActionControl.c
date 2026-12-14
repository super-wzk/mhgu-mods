#include "ActionState.h"
#include "ActionPlan.h"
extern U g_main_base;
#define GET(T,a,o) (*(T*)((a)+(o)))
#define BYTE(a,o) GET(B,a,o)
#define WORD(a,o) GET(U,a,o)
#define GU(t,n) ((t)(g_main_base+(n)))
#define RECORD(a) WORD(a,0x1428)
static ClState actors[10];
static U births;
// GU's synchronous simulation callbacks can nest (reaction during an action).
// Each callback restores the calling actor's bindings on its way out.
U *cl_offsets;
ClState *cl_lookup(U a){
 for(U i=0;i<10;++i)if(actors[i].actor==a)return actors+i;
 return 0;
}
extern void lc_detach(U actor);
extern int lc_observing(void);
// Never read an address just because it occurs in a previous birth record.
// The current manager owns the sparse ten-entry roster (GU 5CEB4).
static int live_slot(U a){
 U mgr=WORD(g_main_base,0x1851fe0);
 if(mgr)for(int i=0;i<10;i++)if(WORD(mgr,28+4*i)==a)return i;
 return -1;
}
static void discard(ClState *s){
 U old=s->actor,unit=s->observed?s->effect:0;
 s->actor=0;
 s->effect=0;
 // PUR1 clears exactly the released unit before reuse. Drop the reference
 // before 32A400 can re-enter the observer. Preserve the native fade-out mode.
 if(unit && ((WORD(unit,12)&7)-1u)<2)GU(void(*)(U,U),0x32a400)(unit,0);
 lc_detach(old);
}
__attribute__((noinline)) static ClState *vacant(U a){
 ClState *free=0,*oldest=0;
 for(U i=0;i<10;i++){
  ClState *s=actors+i;
  if(s->actor==a || (s->actor && s->roster>=0 && live_slot(s->actor)<0))discard(s);
  if(!s->actor){if(!free)free=s;continue;}
  if(s->roster<0 && live_slot(s->actor)<0 && (!oldest||s->generation<oldest->generation))oldest=s;
 }
 if(free)return free;
 if(oldest)discard(oldest);
 return oldest;
}
// Event emission can nest into another actor or retire this generation.
// Check the serial and live address before touching either the record or bones.
int cl_current(ClState *s,U a,U token){
 if(s->actor!=a||s->generation!=token)return 0;
 int slot=live_slot(a);
 if(slot<0){
  if(s->roster>=0)discard(s);
  return 0;
 }
 if(GET(uint16_t,a,0xb5f0)!=0x225 || RECORD(a)!=s->record){
  discard(s);return 0;
 }
 if(s->roster>=0){
  U stamp=GET(uint16_t,s->record,438)|((U)BYTE(s->record,23744)<<16);
  if(stamp!=s->stamp)return 0; // cl_tick initializes the new generation
 }
 return 1;
}
void cl_unit_released(U unit){
 if(!unit)return;
 for(U i=0;i<10;i++)if(actors[i].effect==unit)actors[i].effect=0;
}
enum { UNBOUND, READY, EXECUTING, FINISH_PENDING };
static U request_key(U group,U slot){return 0x10000u|(group<<8)|slot;}
// Uncommitted plans contain no live event, motion or cleanup state.
// A rejected request cannot alter the running step. A new commitment,
// including a restart of exactly the same ID, always owns a fresh epoch.
static Action resolve_step(U g,U n){
 return g==17?GU(Action,0xaf598):select_action(g,n,1);
}
__attribute__((noinline)) static U plan_move(ClState*s,U g,U n){
 s->intent.key=request_key(g,n);
 s->intent.step=resolve_step(g,n);
 return (g<<8)|n;
}
__attribute__((noinline)) static U start_action(ClState*s,U g,U n){
 U key=request_key(g,n);
 if(s->intent.key==key)s->action=s->intent;
 else{
  // Remote commits, direct 17/2 and unplanned GU recovery have no intent.
  s->action.key=key;
  s->action.step=resolve_step(g,n);
 }
 s->intent.key=0;
 s->action_stage=READY;
 return ++s->epoch;
}
static int owns_action(ClState*s,U a,U generation,U epoch){
 return s->actor==a && s->generation==generation && s->epoch==epoch &&
        s->record==RECORD(a);
}
static int current_step(ClState*s,U a,U generation,U epoch){
 return owns_action(s,a,generation,epoch) &&
        s->action.key==request_key(BYTE(a,0x73e0),BYTE(a,0x73e1));
}
// A transition inside a kernel replaces EXECUTING with READY. The returning
// kernel cannot finish the incoming action, even if it has the same number.
void cl_finish(U a){
 ClState*s=cl_lookup(a);
 if(s&&s->action_stage==EXECUTING)s->action_stage=FINISH_PENDING;
}
U cl_accepts(U g,U n){
 return g==17||select_action(g,n,0)!=0;
}
extern void part_motion_local(U),part_motion_sync(U);

_Static_assert(__builtin_offsetof(ClState,movement.weights)-__builtin_offsetof(ClState,movement)==128,"movement");
_Static_assert(sizeof(((ClState*)0)->tuning)==72,"tuning");
extern void lc_area_change(U),part_effect_area(U);
extern void part_reset_tail(U),lc_attack7(U);
extern void lc_begin_frame(U),lc_end_frame(U),lc_restore_frame(U);
extern void lc_display(U),lc_overlay(U),lc_transition(U,U);
// Macro 188 (5A 00 01) sets GU variable 0. Consume it once before
// any test, countdown or request, including re-entry within the same script.
__attribute__((noinline)) static void take_macro_wait(ClState*s,U a){
 if(!BYTE(a,0x7420)||BYTE(a,0x7305)!=1)return;
 BYTE(a,0x7305)=2;
 s->macro_wait=(float)GU(int(*)(U,U),0x6f6e8)(a,0);
 BYTE(a,0x7305)=s->macro_wait>0.f?2:0;
}
// +7305: 0 ready, 1 written by 5A in macro 188, 2 counting down.
// +7306: bit 0 = open spikes, bit 1 = GU area/position test.
// GU 5B uses exact byte matches, so each of the two true values gets
// its own native case. No custom opcodes or additional interpreter.
__attribute__((noinline)) static void publish_conditions(ClState*s,U a){
 if(!BYTE(a,0x7420))return;
 take_macro_wait(s,a);
 U area=GU(U(*)(U,U,U,U),0x49858)(BYTE(a,0x1054),s->record+0x40,0,0);
 BYTE(a,0x7306)=(BYTE(s->record,0x5df3)!=0)|(area<<1);
}
 // Slot 119 runs immediately before A59FC, including the 10/76 special.
static void before_ai(U a){
 ClState*s=cl_lookup(a);if(!s)return;
 take_macro_wait(s,a);
 if(BYTE(RECORD(a),0x5df3))s->tuning.opened-=GET(float,a,0x1c);
 GU(void(*)(U,U),0x9ce28)(a,4);
 if(BYTE(a,0x73e0)==10&&BYTE(a,0x73e1)==76){
  GU(void(*)(U),0x7fcbc)(a);GU(void(*)(U),0xc0410)(a);
  GU(void(*)(U,U),0x9ce40)(a,4);
 }
 GU(void(*)(U,float*,float),0x72128)(a,&s->macro_wait,1.f);
 if(BYTE(a,0x7420))BYTE(a,0x7305)=s->macro_wait>0.f?2:0;
 publish_conditions(s,a);
}
extern U part_load_shells(U a,U b,U c,U d);
// GU 48C388 registers the owner, then resolves the definition via 152960.
// The FILES Shell archive is already available on the first active frame.
// Both SDK action and display paths can be first. Bind once per birth, under
// this actor's offsets. 48C388 returns zero also for an existing definition.
__attribute__((noinline)) static void register_shells(ClState *s){
 if(s->shells_registered)return;
 s->shells_registered=1;
 part_load_shells(s->actor,0,0,0);
}
extern U part_ready(U a,U b,U c,U d);
extern U part_arrival(U,U,U,U);
// B924C precedes the scheduler clear. SDK on_action_request is local only.
// Keep the original producer for a non-owner and the +75C8 special actor.
static U on_arrival(U a,U b,U c,U d){
 if(BYTE(a,0x7420)&&!BYTE(a,0x75c8))return 0;
 ClState*s=cl_lookup(a);if(!s)return 0;
 U *old=cl_offsets;cl_offsets=s->offsets;
 U result=part_arrival(a,b,c,d);
 cl_offsets=old;
 return result;
}
// B8FF8 sets the schedule. Only B9258 clears it before Force 0/0.
// B92AC is Sync, CD6B0 requires the special actor. B9020/24 and B9030
// are reset on every entry, including same-area rebuilds. No stamp latch.
__attribute__((noinline)) static int plan_arrival(ClState*s,U group,U slot,U mode){
 U a=s->actor;
 if(mode!=1||group||slot||BYTE(a,0x75c8)||BYTE(a,0x72f0)||
    BYTE(a,0x73f8)!=255||BYTE(a,0x73f9)!=255||GET(uint16_t,a,0x73f0)!=0x100)return 0;
 B g=0,n=0;
 U *old=cl_offsets;cl_offsets=s->offsets;
 part_arrival(a,(U)&g,(U)&n,0);
 cl_offsets=old;
 return plan_move(s,g,n);
}
extern U part_request(U a,U group,U slot);
// SDK action_dispatch owns 76154. Arrival can replace both bytes. The
// 76328 fatigue check must still see the old open-spike flag.
__attribute__((noinline)) U lc_request(U a,U group,U slot,U mode){
 ClState*s=cl_lookup(a);
 if(!s||s->record!=RECORD(a))return (group<<8)|slot;
 s->intent.key=0;
 U entry=plan_arrival(s,group,slot,mode);
 if(entry){group=entry>>8;slot=entry&255;}
 take_macro_wait(s,a);
 // 76178 bypasses the death filter on force. At 7647C force also
 // falls through to conversion (CMPNE is skipped with Z set).
 if(mode!=1&&BYTE(a,0x73e0)==11&&group!=14&&!(group==12&&slot==255))return (group<<8)|slot;
 U *old=cl_offsets;cl_offsets=s->offsets;
 B g=group,n=slot,prior;
 do{prior=n;part_request(a,(U)&g,(U)&n);}while(n!=prior);
 cl_offsets=old;
 return entry?entry:plan_move(s,g,n);
}
extern U part_transition(U a,U group,U slot);
static U on_transition(U a,U group,U slot){
 ClState*s=cl_lookup(a);if(!s)return 0;
 U *old=cl_offsets;cl_offsets=s->offsets;
 U pending=s->intent.key;
 if(pending==request_key(group,slot)&&BYTE(a,0x7420)&&s->tuning.opened<=0.f){
  BYTE(RECORD(a),0x5df3)=0;
  s->tuning.opened=0.f;
 }
 U generation=s->generation,epoch=start_action(s,group,slot);
 U result=part_transition(a,group,slot);
 if(owns_action(s,a,generation,epoch))lc_transition(a,group);
 if(owns_action(s,a,generation,epoch))publish_conditions(s,a);
 cl_offsets=old;
 return result;
}
extern U part_events(U a,U b,U c,U d);
extern U part_parts(U a);
static U on_parts(U a){
 ClState*s=cl_lookup(a);if(!s)return 0;
 U *old=cl_offsets;cl_offsets=s->offsets;
 U generation=s->generation;
 take_macro_wait(s,a);
 lc_restore_frame(a);
 register_shells(s);
 // AE81C and AF188 test the same byte. Both branches reach the parts
 // callback once, including when events were suppressed. The intervening
 // ambient effects do not advance motion or change the event gate.
 if(!BYTE(a,0x7426)){
  part_events(a,0,0,0);
 }
 if(s->actor!=a||s->generation!=generation){cl_offsets=old;return 0;}
 lc_display(a);
 U result=part_parts(a);
 if(cl_current(s,a,generation)){
  lc_overlay(a);
  lc_end_frame(a);
 }
 cl_offsets=old;
 return result;
}
extern U part_reaction(U a,U b,U c,U d);
static U on_reaction(U a,U b,U c,U d){
 ClState*s=cl_lookup(a);if(!s)return 0;
 U *old=cl_offsets;cl_offsets=s->offsets;
 U result=part_reaction(a,b,c,d);
 cl_offsets=old;
 return result;
}
extern U part_flinch(U a,U b,U c,U d);
static U on_flinch(U a,U b,U c,U d){
 ClState*s=cl_lookup(a);if(!s)return 0;
 U *old=cl_offsets;cl_offsets=s->offsets;
 U result=part_flinch(a,b,c,d);
 cl_offsets=old;
 return result;
}
extern U part_rage_gate(U a,U b,U c,U d);
static U on_rage_gate(U a,U b,U c,U d){
 ClState*s=cl_lookup(a);if(!s)return 0;
 U *old=cl_offsets;cl_offsets=s->offsets;
 U result=part_rage_gate(a,b,c,d);
 cl_offsets=old;
 return result;
}
extern U part_can_change(U a,U b,U c,U d);
static U on_can_change(U a,U b,U c,U d){
 ClState*s=cl_lookup(a);if(!s)return 0;
 U *old=cl_offsets;cl_offsets=s->offsets;
 U result=part_can_change(a,b,c,d);
 cl_offsets=old;
 return result;
}
// Only the SDK-owned per-species table. Never write the parent or slot 286.
extern U on_camera(U actor);
static int bind_callbacks(U a){
 U *parent=(U*)(g_main_base+0x1734d44),*table=*(U**)a;
 if(!table||parent==table||table[5]==parent[5])return 0;
 static const struct {U index,value;} methods[] __attribute__((used))={
  {119,(U)before_ai},
  {129,(U)on_transition},
  {132,(U)on_parts},
  {137,(U)on_arrival},
  {140,(U)on_reaction},
  {145,(U)on_flinch},
  {146,(U)on_rage_gate},
  {175,(U)on_can_change},
  {241,(U)on_camera},
 };
 for(U i=0;i<sizeof methods/sizeof *methods;++i){
  U slot=methods[i].index;
  if(table[slot]!=parent[slot]&&table[slot]!=methods[i].value)return 0;
 }
 for(U i=0;i<sizeof methods/sizeof *methods;++i)
  if(table[methods[i].index]!=methods[i].value)
   __atomic_store_n(table+methods[i].index,methods[i].value,__ATOMIC_RELEASE);
 return 1;
}
int cl_birth(U a,U stamp,int roster){
 ClState*s=vacant(a);
 if(!s||!RECORD(a))return 0;
 for(U i=0;i<sizeof(*s)/4;i++)((volatile U*)s)[i]=0;
 s->actor=a;s->record=RECORD(a);s->stamp=stamp;s->roster=roster;
 s->generation=++births;s->area=BYTE(a,0x1054);
 bind_fields(s,a);
 s->observed=lc_observing();
 s->family=0xc8;s->tail_family=0xc9;
 s->tuning=(typeof(s->tuning)){{20,15,15,100,15,100},0x1.aaaaaap-1f,141,{35,25,15,11,5},0,0,3,0,50};
 U*old=cl_offsets;cl_offsets=s->offsets;
 // E4A5F0 sets two scalar flags, the 71454 row IDs and private fields.
 // No model, particle bank or shell pointer is read by this initialization.
 part_reset_tail(a);
 part_ready(a,0,0,0);
 cl_offsets=old;
 return bind_callbacks(a);
}
void cl_area(U a){
 ClState*s=cl_lookup(a);
 if(!s||s->area==BYTE(a,0x1054))return;
 s->area=BYTE(a,0x1054);
 // Discard the old frame. Reattach without repeating transition effects
 // if GU already committed the arrival before the area notification.
 ++s->epoch;
 s->action_stage=UNBOUND;
 s->intent.key=0;
 s->action.key=0;
 s->action.step=0;
 U *previous=cl_offsets;cl_offsets=s->offsets;part_effect_area(a);cl_offsets=previous;lc_area_change(a);
}
// The SDK drives exactly one action update. Request conversion and committed
// transitions run inside 76154/755B4. No second interpreter or time slicing.
U cl_tick(U a,U stamp,int roster,U local,U alive){
 ClState*s=cl_lookup(a);if(!s||!RECORD(a))return 0;
 if(s->record!=RECORD(a)||(roster>=0&&s->roster>=0&&stamp!=s->stamp)){
  if(!cl_birth(a,stamp,roster))return 0;
  s=cl_lookup(a);if(!s)return 0;
 }
 if(roster>=0){s->roster=roster;s->stamp=stamp;}
 cl_area(a);
 if(!s->shells_registered){
  U *prev=cl_offsets;cl_offsets=s->offsets;register_shells(s);cl_offsets=prev;
 }
 lc_begin_frame(a);
 if(!alive||!local)lc_area_change(a);
 if(!local||!(GET(float,a,0x1c)>0))return 0;
 U g=BYTE(a,0x73e0),n=BYTE(a,0x73e1);
 if(BYTE(s->record,0x1a1)==255||(g==12&&n==255))return 0;
 if(s->action_stage==EXECUTING||s->action_stage==FINISH_PENDING)return 0;
 // Initial attachment and direct writes (including GU B939C) bypass 129.
 if(s->action.key!=request_key(g,n))start_action(s,g,n);
 U *old=cl_offsets,epoch=s->epoch,generation=s->generation;
 cl_offsets=s->offsets;
 s->action_stage=EXECUTING;
 if(!BYTE(a,0xb736))part_motion_local(a);
 if(s->action_stage==EXECUTING&&current_step(s,a,generation,epoch)){
  if(alive&&g==7)lc_attack7(a);
 }
 if(s->action_stage==EXECUTING&&current_step(s,a,generation,epoch)){
  if(s->action.step)s->action.step(a);
  else if(g!=15)cl_finish(a); // group 15 waits for the common transition
 }
 cl_offsets=old;
 if(!owns_action(s,a,generation,epoch))return 0;
 U done=s->action_stage==FINISH_PENDING;
 s->action_stage=READY;
 if(!current_step(s,a,generation,epoch))return 0;
 if(BYTE(a,0xb736))part_motion_sync(a);
 if(!current_step(s,a,generation,epoch))return 0;
 publish_conditions(s,a);
 return done&&current_step(s,a,generation,epoch);
}
