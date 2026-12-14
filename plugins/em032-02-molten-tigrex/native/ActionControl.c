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
static ClState *vacant(U a){
 ClState*s=cl_lookup(a);
 if(!s)s=cl_lookup(0);
 if(s)return s;
 U mgr=WORD(g_main_base,0x1851fe0),live=0;
 if(!mgr)return 0;
 for(U i=0;i<10;i++){
   U owner=GU(U(*)(U,U),0x5ceb4)(mgr,i);
   for(U j=0;j<10;j++)if(actors[j].actor==owner)live|=1u<<j;
 }
 for(U j=0;j<10;j++)if(!(live&(1u<<j))&&(!s||actors[j].generation<s->generation))s=actors+j;
 return s;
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

_Static_assert(__builtin_offsetof(struct MoltenMotion,material)==0x30,"material");
extern void mt_created(U),mt_events(U),mt_clouds(ClState*);
extern void mt_parts_post(void*),mt_steam(void*);
// Apply the chosen GU row and the variant overlays in the original order.
// GU 72D3C explicitly skips a negative row. Leave no pending second write
// at 6F634. CommonLarge 105/106/107 are no-ops. GU 723D4 runs unchanged.
static void publish_parts(U a){
 U normal=2+(WORD(RECORD(a),0x5cfc)&1);
 GU(void(*)(U,U),0x72d34)(a,BYTE(RECORD(a),0x5d02)?4:normal);
 mt_parts_post((void*)a);
 GU(void(*)(U,int,int,int),0x71454)(a,-1,-1,-1);
}
// CB940/CC830 supply the packet's +0x84 extension, 20 bytes available.
// E376F0 stores three words and the low halfword; E37728 zero extends it.
static void send_pose(U a,U data,U capacity){
 ClState*s=cl_lookup(a);
 if(!s||capacity<14)return;
 for(U i=0;i<3;i++)GET(float,data,i*4)=s->motion->aim[i];
 GET(uint16_t,data,12)=(uint16_t)GET(U,(U)s->motion,0x10);
}
static void recv_pose(U a,U data,U capacity){
 ClState*s=cl_lookup(a);
 if(!s||capacity<14)return;
 for(U i=0;i<3;i++)s->motion->aim[i]=GET(float,data,i*4);
 GET(U,(U)s->motion,0x10)=GET(uint16_t,data,12);
}
void cl_release(U a){ClState*s=cl_lookup(a);if(s)s->actor=0;}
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
// Native EMC 5B reads two per-actor bytes. Selectors 3 and 6 only
// deviate from the default pair on disjoint maps (11 and 247).
extern U part_condition(U,U,U,U);
__attribute__((noinline)) static void publish_conditions(U a){
 if(!BYTE(a,0x7420))return;
 BYTE(a,0x7305)=!part_condition(a,0,0,0);
 BYTE(a,0x7306)=!part_condition(a,3,0,0)?1:part_condition(a,6,0,0)?2:0;
}
extern U part_ready(U a,U b,U c,U d);
static U on_ready(U a,U b,U c,U d){
 ClState*s=cl_lookup(a);if(!s)return 0;
 U *old=cl_offsets;cl_offsets=s->offsets;
 register_shells(s);
 s->motion->material=0;
 U result=part_ready(a,b,c,d);
 publish_conditions(a);
 publish_parts(a);
 cl_offsets=old;
 return result;
}
extern U part_arrival(U,U,U,U);
// B924C precedes the scheduler clear. SDK on_action_request is local only.
// Keep the original producer for a non-owner and the +75C8 special actor.
static U on_arrival(U a,U b,U c,U d){
 if(BYTE(a,0x7420)&&!BYTE(a,0x75c8))return 0;
 ClState*s=cl_lookup(a);if(!s)return 0;
 U *old=cl_offsets;cl_offsets=s->offsets;
 U result=part_arrival(a,b,c,d);
 publish_conditions(a);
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
 publish_conditions(a);
 cl_offsets=old;
 return plan_move(s,g,n);
}
#include "MoltenChoice.h"
extern U part_transition(U a,U group,U slot);
static U on_transition(U a,U group,U slot){
 ClState*s=cl_lookup(a);if(!s)return 0;
 U *old=cl_offsets;cl_offsets=s->offsets;
 U generation=s->generation,epoch=start_action(s,group,slot);
 U result=part_transition(a,group,slot);
 if(owns_action(s,a,generation,epoch))publish_conditions(a);
 cl_offsets=old;
 return result;
}
extern U part_events(U a,U b,U c,U d);
extern U part_parts(U a);
static U on_parts(U a){
 ClState*s=cl_lookup(a);if(!s)return 0;
 U *old=cl_offsets;cl_offsets=s->offsets;
 U generation=s->generation;
 register_shells(s);
 // AE81C and AF188 test the same byte. Both branches reach the parts
 // callback once, including when events were suppressed. The intervening
 // ambient effects do not advance motion or change the event gate.
 if(!BYTE(a,0x7426)){
  mt_steam((void*)a);
  part_events(a,0,0,0);
 }
 if(s->actor!=a||s->generation!=generation){cl_offsets=old;return 0;}
 U result=part_parts(a);
 if(s->actor==a&&s->generation==generation){
  publish_conditions(a);
  publish_parts(a);
 }
 cl_offsets=old;
 return result;
}
extern U part_part_gate(U a,U b,U c,U d);
// Reaction 3, mode 0: 9E690 and 9E8E8 use identical zero direction rows
// in em032_02. Both reach 76AFC. Resolve the variant at the SDK interrupt
// request, after GU's priority checks and before the target is committed.
__attribute__((noinline)) U mt_request(U a,U group,U slot,U mode){
 ClState*s=cl_lookup(a);
 if(!s||s->record!=RECORD(a))return (group<<8)|slot;
 s->intent.key=0;
 U entry=plan_arrival(s,group,slot,mode);
 if(entry)return entry;
 if(mode!=1&&BYTE(a,0x73e0)==11&&group!=14&&!(group==12&&slot==255))
  return (group<<8)|slot;
 if(needs_choice(group,slot)){
  U chosen=produce_move(s,group,slot,mode);
  if(chosen==0x10000u)return chosen;
  slot=chosen;
 }
 U r=s->record;
 if(group==10&&slot==7&&mode==5&&GET(uint16_t,r,0x3ae)==3&&
    !BYTE(r,0x1ba)&&!BYTE(r,0x525)){
  U *old=cl_offsets;cl_offsets=s->offsets;
  U replace=part_part_gate(a,BYTE(r,0x3b2),0,0);
  cl_offsets=old;
  if(replace==1)slot=20;
 }
 return plan_move(s,group,slot);
}
extern U part_allow_part(U a,U b,U c,U d);
static U on_allow_part(U a,U b,U c,U d){
 ClState*s=cl_lookup(a);if(!s)return 0;
 U *old=cl_offsets;cl_offsets=s->offsets;
 U result=part_allow_part(a,b,c,d);
 cl_offsets=old;
 return result;
}
extern U part_move_end(U a,U b,U c,U d);
static U on_move_end(U a,U b,U c,U d){
 ClState*s=cl_lookup(a);if(!s)return 0;
 U *old=cl_offsets;cl_offsets=s->offsets;
 U result=part_move_end(a,b,c,d);
 cl_offsets=old;
 return result;
}
extern U part_allow_skill(U a,U b,U c,U d);
static U on_allow_skill(U a,U b,U c,U d){
 ClState*s=cl_lookup(a);if(!s)return 0;
 U *old=cl_offsets;cl_offsets=s->offsets;
 U result=part_allow_skill(a,b,c,d);
 cl_offsets=old;
 return result;
}
// GU 31D140 stores the returned particle's per-bit link after slot 75.
// Keep the original five arguments, including the caller's stack output.
// Only the four unique-bank foreclaw IDs are rage-dependent.
static U on_claw_psl(U a,U list,U header,U bit,U out){
 if(list==1 && header && bit<32 && WORD(header,0x44+4*bit)==4){
  U id=GET(uint16_t,header,4+2*bit);
  if(id==2 || id==3 || id==27 || id==28){
   U rec=RECORD(a);
   U rage=rec?BYTE(rec,0x518):0;
   if(rage!=1 && rage!=2){
    if(out)WORD(out,8)=1;
    return 0;
   }
  }
 }
 return GU(U(*)(U,U,U,U,U),0x70028)(a,list,header,bit,out);
}
// Only the SDK-owned per-species table. Never write the parent or slot 286.
static int bind_callbacks(U a){
 U *parent=(U*)(g_main_base+0x1734d44),*table=*(U**)a;
 if(!table||parent==table||table[5]==parent[5])return 0;
 static const struct {U index,value;} methods[] __attribute__((used))={
  {171,(U)send_pose},
  {172,(U)recv_pose},
  {118,(U)on_ready},
  {129,(U)on_transition},
  {132,(U)on_parts},
  {137,(U)on_arrival},
  {144,(U)on_allow_part},
  {170,(U)on_move_end},
  {184,(U)on_allow_skill},
  {75,(U)on_claw_psl},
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
 mt_created(a);
 s->motion=&s->storage;
 s->blast_id=0xbe;s->rock_id=0xbd;
 GET(uint16_t,s->record,0xc4)=0xffff;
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
}
// The SDK drives exactly one action update. Request conversion and committed
// transitions run inside 76154/755B4. No second interpreter or time slicing.
U cl_tick(U a,U stamp,int roster,U local,U alive){
 ClState*s=cl_lookup(a);if(!s||!RECORD(a))return 0;
 if(s->record!=RECORD(a)||(roster>=0&&s->roster>=0&&stamp!=s->stamp)){
  if(!cl_birth(a,stamp,roster))return 0;
  s=cl_lookup(a);if(!s)return 0;
  on_ready(a,0,0,0);
 }
 if(roster>=0){s->roster=roster;s->stamp=stamp;}
 cl_area(a);
 if(!s->shells_registered){
  U *prev=cl_offsets;cl_offsets=s->offsets;register_shells(s);cl_offsets=prev;
 }
 if(!local||!(GET(float,a,0x1c)>0)){mt_clouds(s);return 0;}
 U g=BYTE(a,0x73e0),n=BYTE(a,0x73e1);
 if(BYTE(s->record,0x1a1)==255||(g==12&&n==255)){mt_clouds(s);return 0;}
 if(s->action_stage==EXECUTING||s->action_stage==FINISH_PENDING)return 0;
 // Initial attachment and direct writes (including GU B939C) bypass 129.
 if(s->action.key!=request_key(g,n))start_action(s,g,n);
 U *old=cl_offsets,epoch=s->epoch,generation=s->generation;
 cl_offsets=s->offsets;
 s->action_stage=EXECUTING;
 if(!BYTE(a,0xb736))part_motion_local(a);
 if(s->action_stage==EXECUTING&&current_step(s,a,generation,epoch)){
  if(alive)mt_events(a);
 }
 if(s->action_stage==EXECUTING&&current_step(s,a,generation,epoch)){
  if(s->action.step)s->action.step(a);
  else cl_finish(a);
 }
 cl_offsets=old;
 if(s->actor!=a||s->generation!=generation)return 0;
 mt_clouds(s);
 if(!owns_action(s,a,generation,epoch))return 0;
 U done=s->action_stage==FINISH_PENDING;
 s->action_stage=READY;
 if(!current_step(s,a,generation,epoch))return 0;
 if(BYTE(a,0xb736))part_motion_sync(a);
 if(!current_step(s,a,generation,epoch))return 0;
 publish_conditions(a);
 return done&&current_step(s,a,generation,epoch);
}
