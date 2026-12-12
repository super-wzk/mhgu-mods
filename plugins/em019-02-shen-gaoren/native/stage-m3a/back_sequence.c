/* Included after GuM1Runtime. Explicit one-shot boarding fixture, NOT FU AI.
 * Start: held14 -> first gather completed and local hunter idle -> source
 * substate2 -> substate3 -> idle1. Source completion flags select clips.
 * GU alone carries the hunter. No contact/position/HP writes here.
 */
typedef struct {
    u32 phase,updates,transitions,reason;
    struct State combo;
} BackSequence;
BackSequence shen_back_sequence;
extern int shen_back_dynamic_ready(void *);
static void back_sequence_begin(void) {
    BackSequence *s=&shen_back_sequence;
    rt_zero(s,sizeof(*s));s->phase=1;s->reason=1;
    s->combo.substate=2;s->combo.timer=1;s->combo.pose=1;
}
static int back_sequence_tick(GuM1Runtime *r,void *obj) {
    BackSequence *s=&shen_back_sequence;
    GuM1Driver *d=&r->driver;s->updates++;
    if(s->phase==1 && shen_back_dynamic_ready(obj)) {
        s->phase=2;s->reason=2;s->transitions++;
    }
    if(s->phase==2 || s->phase==3) {
        struct Input in;struct Output out;rt_zero(&in,sizeof(in));
        in.owned=in.alive=1;in.stage=30;in.play_flags=d->clock.flags;
        in.current=d->clock.current;in.increment=r->config.debug_fu_increment;
        in.end=d->clock.end;in.loop_start=d->clock.loop_start;
        /* This tests the deck motion, not acid/projectile consumers. Explicit
         * suppression uses the core's existing input, not a fake accepted hit. */
        in.suppress=1;
        shen_low_combo_step(&s->combo,&in,&out);
        if(out.released)return 0;
        if(out.clip>=0 || out.finished) {
            play(&d->control.gu,obj,out.finished?1u:(u32)out.clip);
            if(!driver_adopt(d))return 0;
            s->phase=out.finished?4u:3u;
            s->reason=out.finished?4u:3u;s->transitions++;
        }
    }
    d->clock.increment=s->phase==1?0.f:r->config.debug_fu_increment;
    return 1;
}
