/* Single-local-hunter adapter. Exact FU selector/validity/remember
 * consume native GU eligibility and actual registry slot identity.
 * Without M2_SENSING acquisition uses the Tower66 same-area local policy.
 * With it, the species58 sensor/keep/expiry replaces that policy; unresolved
 * perception services remain documented in yama_m2_sensing.c.
 * Keep this separate so source sensing can replace that policy without
 * changing the verified selector or silently claiming multiplayer support.
 */
#include "yama_fu_target.c"
#include "yama_gu_target.c"
typedef struct {
 uint32_t actor,generation,checks,hunter,slot,eligible,candidate_mask,selected,policy;
} M2Target;
static M2Target target_states[CAPACITY];
static M2Target*target_for(Instance*i){return &target_states[i-runtime.instances];}
EXPORT const M2Target*m2_targets(void){return target_states;}
EXPORT unsigned m2_target_size(void){return sizeof(M2Target);}
static void target_created(Instance*i){*target_for(i)=(M2Target){.actor=i->actor,.generation=i->generation,.slot=255,.selected=255,.policy=1};}
static const float*target_hunter(Instance*i,M2Combat*c){
 M2Target*t=target_for(i);t->checks++;t->eligible=0;t->slot=255;
#ifndef M2_SENSING
 t->candidate_mask=0;
#endif
 uint32_t manager=read32(MAIN+0x2126f48),h=manager?read32(manager+0x58):0;
 uint32_t list=read32(MAIN+0x1885b58);t->hunter=h;c->hunter_scene=127;
 if(!h||!list)return 0;
 for(unsigned k=0;k<4;k++)if(read32(list+0x1c+4*k)==h){t->slot=k;break;}
 if(t->slot==255||!yama_gu_target_eligible(MAIN,h,7))return 0;
 for(unsigned k=0;k<3;k++)c->hunter[k]=*(float*)(uintptr_t)(h+0x40+4*k)+(k==0?10110.f:(k==2?9809.f:0.f));
 if(!finite3(c->hunter))return 0;
 t->eligible=1;
#ifndef M2_SENSING
 t->candidate_mask=1u<<t->slot;
#endif
 c->hunter_scene=197;return c->hunter;
}
#ifdef M2_SENSING
#include "yama_m2_sensing.c"
#endif
static int target_choose(Instance*i,M1Reaction*r,const float*h){
 M2Target*t=target_for(i);uint8_t*f=(uint8_t*)r->recovery.scratch;
 YamaTargetInput in={.candidate_mask=h?t->candidate_mask:0,.stage=197};
 if(h&&t->slot<4){
  in.hunters[t->slot]=(YamaTargetCandidate){.present=1,.stage=197,.flags=t->eligible};
#ifdef M2_SENSING
  in.hunters[t->slot].priority=sensing_for(i)->keep.priority[t->slot];
  in.hunters[t->slot].cached_distance=sensing_for(i)->sensor[t->slot].distance3d;
#endif
 }
 f[0x503]=(uint8_t)in.candidate_mask;
 t->selected=yama_target_select(&in);f[0x511]=(uint8_t)t->selected;
 if(!yama_target_usable(&in,t->selected))return 0;
 *(uint16_t*)(f+0x504)=(uint16_t)yama_target_remembered(t->selected);
 *(uint16_t*)(f+0x506)=1;*(uint16_t*)(f+0x508)=0;return 1;
}
