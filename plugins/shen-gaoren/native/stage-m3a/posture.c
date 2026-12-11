/* FU09D1B428/09D1B4C0. These fields belong to the FU behavior state.
 * The two protection bytes are NOT GU global busy/invulnerability flags. */
typedef struct {
    unsigned step,pose,flags,wake,protect4c0,protect523;
    float speed;
} MarchPosture;
typedef struct {unsigned down,play_flags;} MarchPostureInput;
typedef struct {int clip;unsigned finished,idle_sub;} MarchPostureOutput;
void shen_march_posture(MarchPosture *s,const MarchPostureInput *in,MarchPostureOutput *out) {
    out->clip=-1;out->finished=out->idle_sub=0;
    s->protect4c0=s->protect523=5;
    if(s->step==0) {
        s->step=1;s->flags&=~2u;s->pose=in->down!=0;
        out->clip=in->down?35:6;
    } else if(s->step==1 && !(in->play_flags&1u)) {
        s->step=2;s->protect4c0=s->protect523=0;
        s->speed=1;s->flags&=~2u;s->wake=1;s->pose=s->pose!=0;
        out->finished=1;out->idle_sub=s->pose?1:2;
    }
}
