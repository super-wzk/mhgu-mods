/* Live native spatial inputs already established by the retained GU root,
 * yaw and area paths. Source-private state is never imported from Fatalis.
 * Publication, source time and all other producers retain explicit owners. */
#ifndef DIRE_ENGINE_INPUTS_H
#define DIRE_ENGINE_INPUTS_H
#include <string.h>
#include "dire_combat_owner.h"
typedef bool (*DireEngineRead)(void *,unsigned,void *,unsigned);

static inline bool dire_engine_inputs_capture(DireCombatOwner *s,const DireCombatNative *n,
        DireEngineRead read,void *context) {
    float position[3];uint32_t yaw;uint8_t area;
    /* GU common physics/root uses record40 XYZ and record54 integer yaw;
     * GU6BBF4 writes actor1054 area. These correspond to SOURCE record40,
     * record94 and recordEB. Source EC/EE/EA and private2124 are NOT copied. */
    if(!read(context,n->record+0x40,position,sizeof position) ||
       !read(context,n->record+0x54,&yaw,sizeof yaw) ||
       !read(context,n->actor+0x1054,&area,sizeof area))return dmcap_false(__FILE__,__func__,__LINE__);
    DireBattleState *b=&s->update.flow.battle;
    memcpy(b->position,position,sizeof position);b->phase.y=position[1];
    b->direction=yaw;b->area=area;
    return true;
}
#endif
