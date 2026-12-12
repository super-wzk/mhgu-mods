/* FU em55 main4 executor: 09D1D298 -> CD30/CDC8/CE60/CEF8/D018/D130.
 * Raw action IDs, NOT GU host categories. Entry selection and hit accumulation
 * are separate. One step is one original handler call, not seconds or frames.
 * Playback requests retain the original start tick (notably clip52 at82).
 * The caller executes restart_script BEFORE later finish/wake requests.
 * Developer core only; no GU resources or lifecycle interception here. */
typedef unsigned int ReU32;
typedef struct {
    ReU32 step;
    int timer;
    ReU32 pose,flags;
    float speed;
    ReU32 wake;
} FuReactionState;
typedef struct {ReU32 sub,play_flags;} FuReactionInput;
typedef struct {
    int clip;
    ReU32 start_tick,restart_script,finished,idle_sub;
} FuReactionOutput;

static void reaction_finish(FuReactionState *s,FuReactionOutput *o) {
    s->step=(s->step+1u)&255u;
    s->speed=1.f;s->flags&=~2u;s->wake=1;
    s->pose=s->pose?1u:0u;
    o->finished=1;o->idle_sub=s->pose?1u:2u;
}
int shen_reaction_step(FuReactionState *s,const FuReactionInput *in,FuReactionOutput *o) {
    static const unsigned char clips[22]={21,51,56,58,55,57,52,22,49,
        21,21,21,21,22,22,22,22,56,58,55,57,52};
    unsigned sub=(unsigned char)in->sub;
    o->clip=-1;o->start_tick=o->restart_script=o->finished=o->idle_sub=0;
    if(sub>=22)return 0;
    unsigned low_chain=sub==7 || (sub>=13 && sub<=16);
    unsigned high_chain=sub==6 || sub==21;
    unsigned extended=sub==8;
    unsigned multi=low_chain || high_chain || extended;
    unsigned step=(unsigned char)s->step;
    if(step==0) {
        s->step=1;s->flags&=~2u;
        s->pose=(sub==0 || (sub>=9 && sub<=16) || sub==7)?1u:0u;
        o->clip=clips[sub];o->restart_script=1;
    } else if(!multi) {
        if(step==1 && !(in->play_flags&1u))reaction_finish(s,o);
    } else {
        unsigned wait_step=extended?3u:2u;
        if(extended && step==1) {
            if(!(in->play_flags&1u)) {
                s->step=2;s->pose=1;o->clip=52;o->start_tick=82;
            }
        } else if(step==wait_step-1u) {
            if(!(in->play_flags&1u)) {
                s->step=wait_step;s->timer=low_chain?300:900;
                if(!low_chain)s->pose=1;
                o->clip=low_chain?23:53;
            }
        } else if(step==wait_step) {
            s->timer=(int)((unsigned)s->timer-1u);
            if(s->timer<=0) {
                s->step=wait_step+1u;
                if(!low_chain)s->pose=1;
                o->clip=low_chain?24:54;
            }
        } else if(step==wait_step+1u && !(in->play_flags&1u))reaction_finish(s,o);
    }
    return 1;
}

/* Literal 09AC8B78 reset, including 09ABAB90's +520 clear. root_pc is the
 * original script-header lookup result supplied by the caller. q, target,
 * selected hunter and saved secondary PCs are deliberately part of the state
 * so differential tests verify that this function preserves them. */
typedef struct {
    ReU32 flags638,wake,context,wait,script_index,pc[4],field520;
    ReU32 field534,field535,field53b,field53a,field540,field53e;
    ReU32 q,target_kind,target_table,target_point,selected;
} FuReactionScript;
void shen_reaction_script_reset(FuReactionScript *s,ReU32 root_pc) {
    if(!(s->flags638&16u))return;
    s->wake=0;s->flags638&=~16u;s->context=0;s->wait=0;
    s->script_index=0;s->field520=0;s->pc[0]=root_pc;
    s->field534=s->field535=s->field53b=s->field53a=255;
    s->field540=s->field53e=65535;
}
