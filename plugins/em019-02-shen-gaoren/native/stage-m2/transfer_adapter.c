/* Development area1->2 service bridge, action phase BEFORE native C27CC.
 * Source end.route already chose TRANSFER; no distance-only teleport.
 * GU owns area setter/notifications, finish and subsequent physical/model
 * copy-in. Only arrival record/yaw and destination are supplied here, matching
 * original 96270..9628C. No host area choice/dive scripts are executed.
 * Default transfer build stops at arrival. SHEN_AREA2_ENTRY explicitly resumes
 * q0 as a developer continuation; full FU reset/auxiliary remain pending. */
enum { AREA2_RESET_PENDING=74 };
static int shen_gu_transfer_arrival(GuQ3 *s,void *obj) {
    GuAreaTransfer *t=&shen_m2_transfer;
    if(t->status || shen_m2_exit.owner!=(u32)obj || !shen_m2_exit.entered ||
       shen_m2_exit.decision.continuation!=FU_EXIT_TRANSFER || s->route.q!=5 ||
       FIELD(u8,obj,0x1054)!=1) {release(s,BAD_INPUT);return RELEASED;}
    if(!eligible(s,obj,1))return s->phase;
    t->owner=(u32)obj;t->status=1;t->count=1;
    t->old_area=1;t->new_area=2;t->old_q=s->route.q;t->pose=s->motion.pose;
#ifdef SHEN_QUEST_BACK
    extern void shen_back_suspend(void *);
    shen_back_suspend(obj);
#endif
    u32 rec=FIELD(u32,obj,0x1428),base=s->config.game_base;
    FIELD(float,rec,0x40)=RUNTIME_ARRIVAL_X;
    FIELD(float,rec,0x44)=RUNTIME_ARRIVAL_Y;
    FIELD(float,rec,0x48)=RUNTIME_ARRIVAL_Z;
    FIELD(u32,rec,0x54)=RUNTIME_ARRIVAL_YAW;
    FIELD(u8,obj,0x73f8)=2;
    ((void(*)(void *,u32))(base+0xb5d6c))(obj,0);
    t->status=2;
    ((void(*)(void *))(base+0x95ca0))(obj);
    t->status=3;
    if(!eligible(s,obj,1))return s->phase;
    /* Species09D1AC44 clears q. Below, the optional entry build records known
     * base scalars only. B5D6C already calls native GU BDF1C ground-cache
     * refresh; do not duplicate that call or copy its height into entity Y.
     * FU cache-consumer mapping, auxiliary services and timer consumers
     * remain unconnected; do not infer a new FU posture from this reset. */
    s->route.q=0;s->motion.remaining=0;s->root_delta=s->last_root=0;
#ifdef SHEN_AREA2_ENTRY
    /* Source reset values, kept separate from GU's unrelated stay timers.
     * No unverified timer decrement or seconds conversion is introduced. */
    shen_m2_area2.sequence=s->route.sequence;
    shen_m2_area2.field534=shen_m2_area2.field535=255;
    shen_m2_area2.field54e=1800;
    int timer=9000+1800*runtime_reset_factors[s->route.sequence&31u];
    shen_m2_area2.field550=(int)(short)timer;shen_m2_area2.post_state=1;
#endif
    s->config.cached_kind=0;
    s->config.target_x=RUNTIME_ARRIVAL_X;s->config.target_z=RUNTIME_ARRIVAL_Z;
    /* New native idle request resets the root cache on its next setup. Driver
     * adopts a fresh clock while preserving logic/root serial continuity.
     * Actual wrapper copies the new record before that motion sample. */
    play(s,obj,s->motion.pose?1:30);stop_host(s,obj);
    s->phase=DONE;s->reason=AREA2_RESET_PENDING;return DONE;
}
