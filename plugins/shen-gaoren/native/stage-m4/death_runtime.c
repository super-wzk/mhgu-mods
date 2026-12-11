/* Included only by the opt-in M4 bridge after rt_release/rt_owned.
 * Native GU has already selected category11/sub0. This does NOT select death
 * from HP alone, alter HP, or map FU's unresolved natural sub1 producer.
 * GU755B4(11,0) already calls499B8->3A6108 before this action callback.
 * FD_REGISTER therefore preserves native entry registration, never repeats it.
 * Native GU registration also owns virtual+1C0 -> delayed virtual+1C4.
 * Current private DTP flag2 selects its donor LCM/id40. FU demo21 framing
 * remains pending; do not send a second camera request from FD_CAMERA.
 */
#include "fu_death.c"
#include "gu_death_tail.c"
typedef struct {
    unsigned version,owner,generation,phase,reason,token,have_token;
    unsigned source_calls,plays,motions,unmapped_services,clip,start_tick;
    FuDeath source;
    GuM1Driver driver;
    unsigned native_services;
} ShenDeathRuntime;
ShenDeathRuntime shen_death_runtime;
extern void shen_module_death_retire(void *);
static int death_owned(GuM1Runtime *r,void *obj) {
    ShenDeathRuntime *s=&shen_death_runtime;
    return obj && s->owner==(unsigned)obj && r->owner==(unsigned)obj &&
        s->generation==r->generation && (s->phase==1 || s->phase==2) &&
        dt_scope(r->config.game_base,obj) && FIELD(u16,obj,0x73e0)==11;
}
static void death_fail(unsigned reason) {
    shen_death_runtime.reason=reason;shen_death_runtime.phase=3;
}
static int death_action(GuM1Runtime *r,void *obj,const RuntimeInput *input) {
    ShenDeathRuntime *s=&shen_death_runtime;
    if(!s->owner) {
        if(r->owner!=(unsigned)obj || !dt_scope(r->config.game_base,obj) ||
           FIELD(u16,obj,0x73e0)!=11 || FIELD(u8,FIELD(u32,obj,0x1428),0x1a1)!=0)return 0;
        /* A prior adaptation failure cannot be disguised as successful death. */
        if(r->life==RT_RELEASED && r->driver.control.gu.reason!=DEAD &&
           r->driver.control.gu.reason!=NATIVE_ACTION)return 0;
        rt_release(r,obj,DEAD);shen_module_death_retire(obj);
        rt_zero(s,sizeof(*s));s->version=1;s->owner=(unsigned)obj;s->generation=r->generation;s->phase=1;
        s->driver.control.gu.owner=(unsigned)obj;
        s->driver.control.gu.config=r->driver.control.gu.config;
        s->driver.increment=r->config.debug_fu_increment;
        s->driver.status=DRIVER_READY;
    }
    if(!death_owned(r,obj))return 0;
    if(!input || !__builtin_isfinite(FIELD(float,obj,0x1c)) || FIELD(float,obj,0x1c)<0) {
        death_fail(RT_CLOCK);return 0;
    }
    if(FIELD(float,obj,0x1c)==0 || (s->have_token && s->token==input->token))return 1;
    if(s->driver.pending){death_fail(DRIVER_MISSING_MOTION);return 0;}
    s->token=input->token;s->have_token=1;
    if(s->phase==1) {
        FuDeathOutput out;shen_fu_death(&s->source,s->driver.clock.flags,0,&out);s->source_calls++;
        for(unsigned i=0;i<out.count;i++) {
            const FuDeathCall *c=out.calls+i;
            if(c->kind==FD_PLAY) {
                if(!clip_for_fu(c->a)){death_fail(M1_BAD_CLOCK);return 0;}
                play(&s->driver.control.gu,obj,c->a);
                if(!driver_adopt(&s->driver) || (float)c->c>s->driver.clock.end){death_fail(M1_BAD_CLOCK);return 0;}
                s->driver.clock.current=(float)c->c;
                s->plays++;s->clip=c->a;s->start_tick=c->c;
            } else if(c->kind==FD_CARVE_CREATE) {
                if(!shen_gu_death_tail_begin(r->config.game_base,obj,1)){death_fail(201);return 0;}
                s->phase=2;
            } else if(c->kind==FD_REGISTER) {
                /* Native category entry owns tally/size/objective updates.
                 * This marks the service mapping, not an observed save/write. */
                s->native_services|=1u<<FD_REGISTER;
            } else if(c->kind==FD_CAMERA) {
                /* Unmapped SOURCE framing, not a missing native GU request. */
                s->unmapped_services|=1u<<c->kind;
            } else if(c->kind!=FD_DISABLE) {
                death_fail(202);return 0;
            }
        }
    }
    if(s->phase==2) {
        if(!shen_gu_death_tail_step(obj)){s->phase=4;return 0;}
    }
    s->driver.clock.increment=s->phase==1?s->driver.increment:0;
    s->driver.pending=1;s->driver.serial++;s->driver.have_serial=1;
    return 1;
}
static int death_motion(GuM1Runtime *r,void *obj) {
    ShenDeathRuntime *s=&shen_death_runtime;
    if(!death_owned(r,obj))return 0;
    if(FIELD(float,obj,0x1c)==0 || !s->driver.pending)return 1;
    if(FIELD(u16,obj,0x4b4)!=s->driver.slot){death_fail(UNEXPECTED_CLIP);return 0;}
    /* Only this separately checked dead owner can bypass the ALIVE guard.
     * All cache/channel/root preconditions remain the ordinary adapter's. */
    int result=shen_m1_driver_engine_motion_owned(&s->driver,obj,1);
    if(result==DRIVER_RELEASED){death_fail(s->driver.control.gu.reason);return 0;}
    if(result==DRIVER_MOVED)s->motions++;
    return 1;
}
static void death_reset(void *obj) {
    if(shen_death_runtime.owner!=(unsigned)obj)return;
    shen_gu_death_tail_reset(obj);rt_zero(&shen_death_runtime,sizeof(shen_death_runtime));
}
