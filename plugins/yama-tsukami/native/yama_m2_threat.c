/* Ordinary-player contribution and source decay. The ledger consumes the
 * pre-part incoming damage, never9D6F8's return after GU part multipliers.
 * GU hunter weapon/style damage remains the native engine input; this does
 * not convert GU weapon motion values to FU weapon balancing.
 * Source identity uses the two ordinary-player sites and the shared effect's
 * explicit real-player parent branch. Monsters/companions do not earn player
 * credit, in accordance with FU09C44E5C's attacker-kind exclusion.
 * Alert requests are suppressed in FU mode1; other modes remain deferred
 * until player-category/skill/status and interrupt consumers are mapped.
 */
#include "threat-core/gu_hit_source.c"
#include "threat-core/gu_hit_identity.c"
typedef struct {
 uint32_t actor,generation,ticks,contacts,admitted,rejected,consumed;
 uint32_t near_mask,alert_suppressed,alert_deferred,unresolved,last_site,last_slot;
 int32_t last_effective;
 int16_t ledger[4],mirror[4];
} M2Threat;
static M2Threat threat_states[CAPACITY];
static M2Threat*threat_for(Instance*i){return &threat_states[i-runtime.instances];}
EXPORT const M2Threat*m2_threat(void){return threat_states;}
EXPORT unsigned m2_threat_size(void){return sizeof(M2Threat);}
static void threat_created(Instance*i){
 M2Threat*t=threat_for(i);zero(t,sizeof(*t));t->actor=i->actor;t->generation=i->generation;
 /* bit0 FU amount/eligibility,1 skill/status category mapping,2 alert/VM
  * outside mode1,3 shared/elemental/companion source families. */
 t->unresolved=15;t->last_slot=255;
}
static void threat_forget(Instance*i,unsigned slot){
 M2Threat*t=threat_for(i);t->ledger[slot]=t->mirror[slot]=0;
}
typedef struct {
 uint32_t actor, part, amount, mode, attack, site;
} YamaThreatHit;
_Static_assert(sizeof(YamaThreatHit)==24,"ARM damage return payload");

EXPORT void m2_threat_contact(const YamaThreatHit*hit,int effective){
 Instance*i=find(hit->actor);
 if(!i||(i->status!=RUNNING&&i->status!=HANDOFF)||i->reason||!i->body||
    read32(i->actor+0x1428)!=i->body||(int32_t)read32(i->body+0x370)<=0||
    !owner_ok(&i->binding,i->actor,i->generation))return;
 M2Threat*t=threat_for(i);t->contacts++;
 t->last_site=hit->site;t->last_slot=255;t->last_effective=effective;
 if(hit->part>=8||(hit->mode!=0&&hit->mode!=1)||effective<=0){t->rejected++;return;}
 /* Unknown call sites must return before reading their R6 as an attack. */
 if(t->last_site!=0x174208&&t->last_site!=0x17777c&&t->last_site!=0x171b70){t->rejected++;return;}
 int amount=(int16_t)hit->amount;
 if(amount<=0){t->rejected++;return;}
 GuHitSource src;GuHitIdentity id;
 shen_gu_hit_source(MAIN,hit->site,hit->attack,hit->amount,hit->mode,&src);
 shen_gu_hit_identity(MAIN,src.site,src.attack,src.object,src.resolution,&id);
 if(id.identity!=3||src.slot>=4){t->rejected++;return;}
 M2Sensing*s=sensing_for(i);
 if(s->object[src.slot]&&s->object[src.slot]!=src.object)sensing_forget_slot(s,src.slot);
 s->object[src.slot]=src.object;t->last_slot=src.slot;
 FuHunterContributionHit contribution={src.slot,0,src.slot,amount};
 shen_hunter_contribution_hit(t->ledger,&contribution);t->admitted++;
}
static void threat_tick(Instance*i,M1Reaction*r){
 M2Sensing*s=sensing_for(i);M2Threat*t=threat_for(i);M2Target*target=target_for(i);
 uint8_t*f=(uint8_t*)r->recovery.scratch;t->ticks++;t->near_mask=0;
 t->alert_suppressed=t->alert_deferred=0;
 FuHunterContributions c={.stage=197,.mask=s->keep.mask,.table_timer=yama_sense_timer};
 for(unsigned k=0;k<4;k++){
  unsigned h=k==target->slot?target->hunter:0;
  unsigned area=h?byte(h+0x1054):0;
  c.players[k]=(FuPriorityPlayer){h!=0,h?yama_gu_target_eligible(MAIN,h,area):0,area==7?197:127,0,0,0};
  c.players[k].action=yama_gu_source_action(h);
  c.priority[k]=s->keep.priority[k];c.timer[k]=s->keep.timer[k];
  c.contribution[k]=t->ledger[k];c.mirror[k]=t->mirror[k];
  unsigned category=skills_category(i,k,1);
  c.parameter[k]=(FuPriorityParameter){yama_sense_parameters[category][0],yama_sense_parameters[category][1]};
  if(h&&t->ledger[k]!=t->mirror[k])t->consumed++;
  t->near_mask|=s->sensor[k].near_mask&(1u<<k);
  if(s->sensor[k].alert_request>=0){
   if(f[0x4b9])t->alert_suppressed|=1u<<k;else t->alert_deferred|=1u<<k;
  }
 }
 shen_hunter_contributions(&c);
 FuPriorityUpdate d={.stage=197,.selected=target->selected,.target_kind=f[0x4b9],
  .near_mask=t->near_mask,.field542=f[0x542],.mask=c.mask,.species=58,.map=0,
  .table_timer=yama_sense_timer};
 /* species58 +153 ->09BCE3C0[0] ->09BCE3A0 */
 d.decay[0]=d.decay[2]=70;d.decay[1]=d.decay[3]=5;
 d.category2=(FuPriorityParameter){yama_sense_parameters[2][0],yama_sense_parameters[2][1]};
 d.category8=(FuPriorityParameter){yama_sense_parameters[8][0],yama_sense_parameters[8][1]};
 for(unsigned k=0;k<4;k++){
  d.players[k]=c.players[k];d.priority[k]=c.priority[k];d.timer[k]=c.timer[k];
  t->mirror[k]=(int16_t)c.mirror[k];
 }
 shen_hunter_priority_update(&d);s->keep.mask=d.mask;
 for(unsigned k=0;k<4;k++){
  s->keep.priority[k]=d.priority[k];s->keep.timer[k]=d.timer[k];
  *(int16_t*)(f+0x482+2*k)=t->ledger[k];*(int16_t*)(f+0x48a+2*k)=t->mirror[k];
 }
 f[0x6d8]=(uint8_t)t->near_mask;
}
