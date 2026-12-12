/* Single-channel, non-blended FU pose/cursor plan.
 * Literal supported path: 088638D4..08863B1C, sampler 0885FB54 external.
 * One call is one animation update, never an inferred second/video frame.
 * Pose queries and post-update cursor are distinct, especially at a wrap.
 * This emits a plan; it does NOT evaluate GU bones or write a GU object.
 */
typedef struct {
    float current, increment, loop_start, end;
    unsigned int flags;
} FuPoseClock;
typedef struct {
    float next, pose[2];
    unsigned int flags, count, wrapped, root_rebase;
} FuPosePlan;
int shen_fu_pose_plan(const FuPoseClock *in, FuPosePlan *out) {
    if(!__builtin_isfinite(in->current) || !__builtin_isfinite(in->increment)
       || !__builtin_isfinite(in->loop_start) || !__builtin_isfinite(in->end)
       || in->current<0 || in->current>in->end || in->increment<0
       || in->loop_start<0 || in->loop_start>in->end || !(in->end>0))return 0;
    float next=in->current+in->increment;
    if(!__builtin_isfinite(next))return 0;
    out->next=next;out->pose[0]=in->current;out->pose[1]=0;
    out->flags=in->flags|1u;out->count=1;out->wrapped=out->root_rebase=0;
    if(next>in->end) {
        out->flags=in->flags&~1u;
        if(in->flags&2u) {
            out->pose[0]=in->loop_start>=1?in->loop_start-1:in->loop_start;
            out->pose[1]=in->end;out->count=2;
            out->next=in->loop_start;out->wrapped=out->root_rebase=1;
        } else {
            out->next=out->pose[0]=in->end;
        }
    }
    return 1;
}
