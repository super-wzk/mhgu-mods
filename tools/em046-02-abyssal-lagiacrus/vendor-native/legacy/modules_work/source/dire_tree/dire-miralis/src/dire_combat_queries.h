/* Source2598024 species predicates on the single combat actor. Capture
 * completed native WORLD poses before entering an EMC interpreter: its
 * synchronous condition callback must never invoke the guest recursively.
 * The engine owner supplies source record94 yaw and recordA0/A4 scale. */
#ifndef DIRE_COMBAT_QUERIES_H
#define DIRE_COMBAT_QUERIES_H
#include "dire_combat_owner.h"
#include "dire_reaction_geometry.h"

typedef struct {unsigned valid,value[2];} DireCombatQueryPose;

static inline bool dire_combat_queries_capture(const DireCombatOwner *s,
        DireCombatQueryPose *pose,unsigned mask,const DireReactionScale *scale,
        unsigned yaw,DireReactionMatrix matrix,void *context) {
    DireCombatQueryPose next={0,{0,0}};
    pose->valid=0;
    unsigned ee=s->update.flow.battle.phase.flag_ee;
    if((mask&(1u<<4)) && !dire_reaction_query4(ee,scale,matrix,context,next.value))return dmcap_false(__FILE__,__func__,__LINE__);
    if((mask&(1u<<5)) && !dire_reaction_query5(ee,scale,yaw,matrix,context,next.value+1))return dmcap_false(__FILE__,__func__,__LINE__);
    next.valid=mask&((1u<<4)|(1u<<5));*pose=next;return true;
}
/* No native invocation: geometry is from this update's explicit capture;
 * flags, burst, area, root position and phase timer are the live SAME flow. */
static inline bool dire_combat_queries_read(const DireCombatOwner *s,
        const DireCombatQueryPose *pose,unsigned query,unsigned *result) {
    const DireBattleFlow *flow=&s->update.flow;
    if(query==4 || query==5) {
        if(!(pose->valid&(1u<<query)))return dmcap_false(__FILE__,__func__,__LINE__);
        *result=pose->value[query-4];return true;
    }
    return dire_flow_query(flow,query,flow->battle.area,flow->battle.position,result);
}
#endif
