/* Resumable FU stage12 fortress final-area deep scripts. Generated PCs retain source identity.
 * This is a script consumer, not a movement/animation implementation. Caller
 * must complete each requested action before resuming, or reset on interruption.
 * LOCAL requests execute original ret2 separately; they are never skipped.
 */
#ifdef SHEN_FULL_QUEST
#include "../stage-m4/full-route/route_program.h"
#else
#include "route_program.h"
#endif
typedef struct {
    unsigned stage,q,sequence,pc,depth,stack[4],running,waiting,failed;
    unsigned target_kind,target_table,target_point;
} MarchState;
typedef struct {unsigned active,pose;float distance;} MarchInput;
enum {MARCH_DONE=0,MARCH_ACTION=1,MARCH_TARGET=2,MARCH_REFRESH=3,MARCH_LOCAL=4,MARCH_ERROR=5};
typedef struct {unsigned kind,source_pc,main,sub,requested;} MarchOutput;
int shen_march_begin(MarchState *s,unsigned stage,unsigned q) {
    for(unsigned n=0;n<MARCH_ENTRY_COUNT;n++) {
        if(march_entries[n].stage!=stage || march_entries[n].q!=q)continue;
        s->stage=stage;s->q=q;s->pc=march_entries[n].index;s->depth=0;
        s->running=1;s->waiting=s->failed=0;return 1;
    }
    s->running=0;s->failed=1;return 0;
}
int shen_march_next(MarchState *s,const MarchInput *in,MarchOutput *out) {
    out->kind=MARCH_DONE;out->source_pc=out->main=out->sub=out->requested=0;
    if(s->failed){out->kind=MARCH_ERROR;return MARCH_ERROR;}
    if(!s->running)return MARCH_DONE;
    s->waiting=0;
    for(unsigned n=0;n<MARCH_PROGRAM_COUNT;n++) {
        if(s->pc>=MARCH_PROGRAM_COUNT)break;
        const MarchInstruction *i=march_program+s->pc++;
        out->source_pc=i->pc;
        switch(i->op) {
        case MR_NOP:break;
        case MR_TARGET:
            s->target_kind=i->x;s->target_table=i->y;s->target_point=i->z;
            out->kind=MARCH_TARGET;return MARCH_TARGET;
        case MR_REFRESH:out->kind=MARCH_REFRESH;return MARCH_REFRESH;
        case MR_DIST:
            if(!__builtin_isfinite(in->distance) || in->distance<0)goto bad;
            if(!(in->distance<=(float)i->y))s->pc=i->x;
            break;
        case MR_POSE0:if(in->pose!=0)s->pc=i->x;break;
        case MR_POSE1:if(in->pose==0)s->pc=i->x;break;
        case MR_ACTIVE:if(!in->active)s->pc=i->x;break;
        case MR_SETQ:if(in->active)s->q=i->x&255u;break;
        /* Decoder label rng_step2 is historical. Original09AC4518 adds ONE;
         * it neither draws RNG nor advances two logic updates. */
        case MR_STEP2:s->sequence=(s->sequence+1u)&65535u;break;
        case MR_ACTION:
            s->waiting=1;out->kind=MARCH_ACTION;out->main=i->x;out->sub=i->y;
            out->requested=in->active!=0;return MARCH_ACTION;
        case MR_RANDOM: {
            unsigned roll=s->sequence&31u;
            s->pc=roll<14u?i->x:roll<19u?i->y:i->z;
            break;
        }
        case MR_LOCAL:s->waiting=1;out->kind=MARCH_LOCAL;return MARCH_LOCAL;
        case MR_CALL:
            if(s->depth>=4)goto bad;
            s->stack[s->depth++]=s->pc;s->pc=i->x;break;
        case MR_JUMP:s->pc=i->x;break;
        case MR_RETURN:
            if(!s->depth)goto bad;
            s->pc=s->stack[--s->depth];break;
        case MR_DONE:s->running=0;return MARCH_DONE;
        default:goto bad;
        }
    }
bad:
    s->failed=1;s->running=0;out->kind=MARCH_ERROR;return MARCH_ERROR;
}
