/* Source25A5F90 position transfer and25AE98C/25AE9CC publication.
 * These are separate frame boundaries: root -> record -> physics -> unit.
 * Native C27CC owns the GU position/angle caches; never guess those aliases
 * or call71A40 (which would consume a second clock/root update). */
#ifndef DIRE_ENGINE_POSITION_H
#define DIRE_ENGINE_POSITION_H
#include "dire_engine_playback.h"

static inline bool dire_engine_position_load(DireEnginePlayback *p) {
    unsigned args[]={p->native->actor},result;
    float position[4];
    /* C27CC transfers record40 into1370, clears137C, and transfers the
     * record50 angle triplet into both native angle caches. NativeA6AE8
     * then copies1370 back to unit40 before the matrix callback. */
    if(!p->native->call(p->native->context,0xc27cc,args,1,NULL,0,&result) ||
       !p->read(p->read_context,p->native->actor+0x1370,position,16))return dmcap_false(__FILE__,__func__,__LINE__);
    if(!p->native->write(p->native->context,p->native->actor+0x40,position,16))return dmcap_false(__FILE__,__func__,__LINE__);
    memcpy(p->actor->update.flow.battle.position,position,12);
    p->actor->update.flow.battle.phase.y=position[1];
    return true;
}
static inline bool dire_engine_position_store(DireEnginePlayback *p) {
    float position[4]={0,0,0,0};
    if(!p->read(p->read_context,p->native->actor+0x40,position,12) ||
       !p->native->write(p->native->context,p->native->record+0x40,position,16))return dmcap_false(__FILE__,__func__,__LINE__);
    /* The next capture reads this same authoritative record. Update the
     * current source view too, so provider publication cannot restore the
     * pre-animation position. Do not publish unrelated action state. */
    memcpy(p->actor->update.flow.battle.position,position,12);
    p->actor->update.flow.battle.phase.y=position[1];
    return true;
}
#endif
