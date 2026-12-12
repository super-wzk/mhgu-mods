/* FU em55 main3/sub2 (09D1C7B0) and main3/sub7 (09D1CBC8).
 * Shared source core. Include after behavior-core/fu_low_combo.c.
 * Caller owns lifecycle and the FU clock. Source pose0 is high, pose1 is low.
 * Calls are ordered requests, NOT proof of animation/fortress service execution.
 * As in the isolated native comparison, service consumers must not mutate the
 * supplied animation/state snapshot during this step. Revisit that boundary
 * when connecting the actual task/effect consumers; do not silently assume it.
 */
typedef struct {
    unsigned step,pose,flags,wake;
    float speed;
    int timer;
} FortressAction;
enum { SHEN_FORT_PLAY=1, SHEN_FORT_COUNTER=2,
       SHEN_FORT_MAP_EVENT=3, SHEN_FORT_ACTION=4 };
typedef struct { unsigned kind,a,b,c; } FortressCall;
typedef struct { unsigned count,supported; FortressCall calls[3]; } FortressOutput;
static void fortress_emit(FortressOutput *o,unsigned kind,unsigned a,unsigned b,unsigned c) {
    o->calls[o->count++]=(FortressCall){kind,a,b,c};
}
void shen_fortress_action(FortressAction *s,const struct Input *clock,
                         unsigned sub,FortressOutput *out) {
    out->count=0;out->supported=sub==2 || sub==7 || sub==8;
    if(!out->supported)return;
    if(s->step==0) {
        s->step=1;s->flags&=~2u;s->pose=sub==8;
        fortress_emit(out,SHEN_FORT_PLAY,sub==2?41:sub==7?42:16,0,0);
    } else if(s->step==1) {
        if((sub==2 || sub==8) && shen_marker(clock,sub==2?200.f:134.f)) {
            fortress_emit(out,SHEN_FORT_COUNTER,0,0,0);
            fortress_emit(out,SHEN_FORT_MAP_EVENT,sub==2,0,0);
        }
        if(!(clock->play_flags&1u)) {
            s->step=2;s->speed=1.f;s->flags&=~2u;s->wake=1;
            s->pose=s->pose!=0;
            fortress_emit(out,SHEN_FORT_ACTION,0,s->pose?1:2,0);
        }
    }
}
