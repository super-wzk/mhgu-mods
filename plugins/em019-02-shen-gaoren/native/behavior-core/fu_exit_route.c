/* FU stage14 -> stage30, REAL SINGLE-NODE route only (09D2A398/09D2A380).
 * No generic navigation, GU transfer, world-position write or timing inference.
 * Call only after call_spot has established kind9/route0/node0. Distances are
 * finite nonnegative float32 XZ scalars; VFPU length is an adapter boundary.
 */
typedef unsigned int ShenExitWord;
typedef struct { ShenExitWord part,low,near; } FuExitActions;
typedef struct { ShenExitWord request,main,sub,done; } FuExitRequest;
typedef struct { ShenExitWord retry,target_kind,saved_kind,return_pc; } FuExitState;
typedef struct { ShenExitWord active,flags,opcode; float distance; } FuExitInput;
/* RETURN resumes 4FC and clears targets, RETRY re-enters node script,
 * TRANSFER requests original area services before resuming/clearing targets.
 * No service is implemented or claimed successful by this rule core. */
enum { FU_EXIT_RETURN, FU_EXIT_RETRY, FU_EXIT_TRANSFER };
typedef struct { ShenExitWord continuation,within_radius,retry_limit; } FuExitDecision;

ShenExitWord shen_exit_species_flag(ShenExitWord flags,ShenExitWord parameter) {
    /* Exact bit1 slice of 09AC7550; other species flag bits handled elsewhere. */
    return (flags&~2u)|((parameter&1u)<<1);
}

void shen_exit_actions_begin(FuExitActions *s,ShenExitWord pose,float distance) {
    s->part=0;s->low=pose!=0;s->near=distance<=500.0f;
}

void shen_exit_actions_next(FuExitActions *s,ShenExitWord active,FuExitRequest *out) {
    out->request=out->main=out->sub=0;
    out->done=s->part>=(s->near?1u:2u);
    if(out->done)return;
    out->request=(active&255u)!=0;
    out->main=s->near?0u:1u;
    out->sub=s->near?(s->low?1u:2u):(s->part?(s->low?0u:2u):(s->low?5u:4u));
    s->part++;
}

int shen_exit_finish(FuExitState *s,const FuExitInput *in,FuExitDecision *out) {
    /* Reject unestablished/other routes and unrelated end opcodes unchanged. */
    if(s->saved_kind!=9 || (in->opcode!=4 && in->opcode!=5))return 0;
    out->continuation=FU_EXIT_RETRY;
    out->within_radius=out->retry_limit=0;
    if(!(in->active&255u))return 1; /* 09AB6954..90: re-enter node script. */
    out->within_radius=in->distance<=500.0f;
    if(!out->within_radius) {
        /* Original LB/addiu/SB/SEB: signed 8-bit comparison AFTER wrap.
         * Counts completed end.route attempts, never render frames/seconds. */
        s->retry=(s->retry+1u)&255u;
        int signed_retry=s->retry<128u?(int)s->retry:(int)s->retry-256;
        if(signed_retry<10)return 1;
        out->retry_limit=1;
    }
    /* On this real node0, either radius or retry limit reaches 09AB6B4C.
     * Original does not clear retry in either node0 path. */
    out->continuation=(in->opcode==4 && (in->flags&2u))?FU_EXIT_TRANSFER:FU_EXIT_RETURN;
    s->target_kind=s->saved_kind=s->return_pc=0;
    return 1;
}
