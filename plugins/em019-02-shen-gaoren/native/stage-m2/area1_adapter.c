/* Included after the GU q3 adapter. Original FU XYZ in a developer fixture;
 * the installed map conversion and quest placement are separate work.
 * Geometry comes from the existing source evidence, not a redrawn map.
 * q3/q4 return to the selector even when outside. They must not be parked
 * permanently on OUTSIDE (e.g. collision used up the root-motion budget).
 * No natural hunter targeting, reaction recovery or area transfer implied. */
#include "runtime_geometry.h"
static int shen_gu_area1_resume(GuQ3 *s,void *obj,u32 q) {
    if(q!=3 && q!=4){release(s,BAD_INPUT);return RELEASED;}
#ifdef SHEN_HUNTER_SOURCES
    shen_ai_choose(obj,s->route.sequence);
#endif
    s->config.low=s->motion.pose!=0;
    s->config.target_x=q==3?RUNTIME_P2_X:RUNTIME_P3_X;
    s->config.target_z=q==3?RUNTIME_P2_Z:RUNTIME_P3_Z;
    /* Resume the same entity, not a new q3 context. Keep motion flags, the
     * current idle slot, sequence and cumulative diagnostic counters intact.
     * In particular an already-arrived target must not erase expected/starts. */
    if(!eligible(s,obj,1))return s->phase;
    s->route.q=q;
    FuQ3Input in={s->config.active,0,s->distance};FuQ3Decision out;
    if(!shen_area1_route_decide(&s->route,&in,&out)){release(s,BAD_INPUT);return RELEASED;}
    stop_host(s,obj);
    if(out.continuation!=FU_Q3_MOVE){s->phase=DONE;s->reason=ARRIVED;return DONE;}
    shen_q3_move_begin(&s->pair,s->motion.pose);
    request(s,obj);s->reason=BEGIN;
    return s->phase;
}
