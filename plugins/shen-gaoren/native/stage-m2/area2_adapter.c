/* Optional DEVELOPER continuation from the known arrival. Missing auxiliary
 * objects/environment are explicit build assumptions; not full FU reset. */
static int shen_gu_area2_resume(GuQ3 *s,void *obj) {
    if(s->route.q==1){s->phase=DONE;s->reason=AREA2_ENTRY_DONE;return DONE;}
    if(s->route.q!=0){release(s,BAD_INPUT);return RELEASED;}
#ifdef SHEN_HUNTER_SOURCES
    shen_ai_choose(obj,s->route.sequence);
#endif
    s->config.cached_kind=2;s->config.low=s->motion.pose!=0;
    s->config.target_x=RUNTIME_AREA2_P0_X;s->config.target_z=RUNTIME_AREA2_P0_Z;
    if(!eligible(s,obj,1))return s->phase;
    FuQ3Input in={s->config.active,0,s->distance};FuQ3Decision out;
    shen_area2_decide(&s->route,&in,&out);stop_host(s,obj);
    if(out.continuation!=FU_Q3_MOVE){s->phase=DONE;s->reason=AREA2_ENTRY_DONE;return DONE;}
    shen_q3_move_begin(&s->pair,s->motion.pose);request(s,obj);return s->phase;
}
