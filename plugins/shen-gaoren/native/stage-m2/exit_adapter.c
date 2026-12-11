/* Included by the optional area1-exit build. Source-space DEVELOPER context,
 * single verified stage14 route0/node0. Original call_spot's world ray query
 * is not wired into GU: all tested outcomes select this same sole node, but
 * this does not establish live traversability or the full outer selector.
 * Never calls GU transfer or writes XYZ. Original end.route decision becomes
 * an explicit pending-service boundary until reset/synchronization is wired. */
static int shen_gu_exit_resume(GuQ3 *s,void *obj) {
    if(s->route.q!=5){release(s,BAD_INPUT);return RELEASED;}
    GuArea1Exit *e=&shen_m2_exit;
    if(e->owner && e->owner!=(u32)obj){release(s,BAD_INPUT);return RELEASED;}
    if(!e->entered) {
        e->owner=(u32)obj;e->entered=1;
        e->flags=shen_exit_species_flag(0,RUNTIME_EXIT_SPECIES_PARAMETER);
        e->state.retry=0;e->state.target_kind=e->state.saved_kind=9;
        e->state.return_pc=0x09d293c5u;
        e->decision.continuation=FU_EXIT_RETRY;
    }
    if(e->decision.continuation!=FU_EXIT_RETRY) {
        s->phase=DONE;return DONE;
    }
    s->config.cached_kind=9;s->config.low=s->motion.pose!=0;
    s->config.target_x=RUNTIME_EXIT_X;s->config.target_z=RUNTIME_EXIT_Z;
    if(!eligible(s,obj,1))return s->phase;
    /* Restart node actions, not call_spot. Its retry byte must survive. */
    shen_exit_actions_begin(&e->actions,s->motion.pose,s->distance);
    s->pair.pose=s->motion.pose;
    stop_host(s,obj);request(s,obj);return s->phase;
}
