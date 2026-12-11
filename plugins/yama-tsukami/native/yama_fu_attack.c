/* FU paired attack control:3/{3,4,5,6,10,11}, slots30..35.
 * Private aligned FU-layout scratch[0x800], NEVER a GU actor pointer.
 * Call AFTER original action acceptance. No request-admission, hit boxes,
 * hunter damage, targeting, clock advancement or pose sampling is invented.
 *
 * Player contract (same synchronous boundary pattern as recovery):
 * - Provide current primary clock90, blend modeBE and completion bitsBC.
 * - dispatch, if supplied, runs each event immediately against this scratch;
 *   animation MUST include the player's actual preupdates and sync back before
 *   contact initialization; contact update precedes clock/yaw/completion reads.
 * - CONTACT_INIT09d212d0 / CONTACT_UPDATE09d213c0 are the original eight bone
 *   ground probes and contact-effect logic, NOT body-floor snap or hit damage.
 * - ACTION is only request2/0/0. Its acceptance/redispatch belongs to caller.
 * - Without dispatch, events are unresolved boundaries (unhandled bitmask).
 *   This is useful for control diagnostics, NOT permission to skip helpers in
 *   a complete attack player. Do not replay events again when dispatch ran.
 * - Callback may signal fault in out->fault; execution stops at that boundary.
 *   Caller must suspend/handle it, not retry a partially executed tick.
 * - Callback may request an unsupported action only via its own owner. This
 *   slice never overwrites major/minor to pretend that completion was accepted.
 *
 * Each selected slot must exist in BOTH animation streams and root/pose assets.
 * The installed fixed3/3 player remains separately gated; control support here
 * does not imply that another attack's geometry/events/assets are installed.
 * Rotation windows below are NOT attack hit windows.
 */
#include <stdint.h>
typedef struct {uint32_t kind,a,b,c;} YamaAttackEvent;
typedef struct YamaAttackOutput YamaAttackOutput;
struct YamaAttackOutput {
 uint32_t supported,count,unhandled,fault;
 YamaAttackEvent events[3];
 void *context;
 void (*dispatch)(void *context,uint8_t *scratch,const YamaAttackEvent *event);
};
enum {YAMA_ATTACK_ANIMATION=1,YAMA_ATTACK_CONTACT_INIT=2,
      YAMA_ATTACK_CONTACT_UPDATE=3,YAMA_ATTACK_ACTION=4};
static unsigned ya_slot(unsigned minor){
 switch(minor){
 case 3:return 30;case 4:return 31;case 5:return 34;
 case 6:return 35;case 10:return 32;case 11:return 33;
 default:return 0;
 }
}
static int ya_emit(uint8_t*s,YamaAttackOutput*q,uint32_t kind,uint32_t a,uint32_t b,uint32_t c){
 YamaAttackEvent*e=&q->events[q->count++];*e=(YamaAttackEvent){kind,a,b,c};
 if(q->dispatch)q->dispatch(q->context,s,e);else q->unhandled|=1u<<kind;
 return !q->fault;
}
__attribute__((visibility("default"))) uint32_t yama_attack_output_size(void){return sizeof(YamaAttackOutput);}
__attribute__((visibility("default"))) int yama_attack_tick(uint8_t*s,YamaAttackOutput*q){
 if(!q)return 0;
 void*context=q->context;
 void(*dispatch)(void*,uint8_t*,const YamaAttackEvent*)=q->dispatch;
 *q=(YamaAttackOutput){0};q->context=context;q->dispatch=dispatch;
 if(!s||((uintptr_t)s&3)||s[0x298]!=3)return 0;
 unsigned minor=s[0x299],slot=ya_slot(minor);
 if(!slot)return 0;
 q->supported=1;
 if(s[0x1d5]==0){
  s[0x1d5]=1;*(uint32_t*)(s+0x410)&=~2u;s[0x280]=2;
  if(!ya_emit(s,q,YAMA_ATTACK_ANIMATION,slot,0,0))return 0;
  if(!ya_emit(s,q,YAMA_ATTACK_CONTACT_INIT,0,0,0))return 0;
 }else if(s[0x1d5]==1){
  if(!ya_emit(s,q,YAMA_ATTACK_CONTACT_UPDATE,0,0,0))return 0;
  /*09d21570 variants0..3. 3/5 and3/6 never call this helper.
   * Nonzero BE disables ALL frame tests; full32-bit stores preserve wrap. */
  if(minor!=5&&minor!=6&&!s[0xbe]){
   float frame=*(float*)(s+0x90);uint32_t*yaw=(uint32_t*)(s+0x1f4);
   unsigned positive=(minor==4||minor==11);
   if(2.f<=frame&&!(22.f<=frame))*yaw+=positive?0x222u:0u-0x222u;
   float lo=minor>=10?70.f:44.f,hi=minor>=10?110.f:74.f;
   unsigned delta=minor>=10?0x222u:0x25eu;
   if(lo<=frame&&!(hi<=frame))*yaw+=positive?0u-delta:delta;
  }
  if(!(*(uint16_t*)(s+0xbc)&1)){
   s[0x1d5]=(uint8_t)(s[0x1d5]+1);
   /*09d1b888 executes before its virtual action request. */
   *(float*)(s+0x4b0)=1.f;*(uint32_t*)(s+0x410)&=~2u;
   s[0x4b5]=1;s[0x280]=2;
   if(!ya_emit(s,q,YAMA_ATTACK_ACTION,2,0,0))return 0;
  }
 }
 return 1;
}
