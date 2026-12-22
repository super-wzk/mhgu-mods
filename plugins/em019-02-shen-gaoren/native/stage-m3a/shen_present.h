/* ULUS-10391 em55. Clock and event sources belong to the accepted motion.
 * Like Yama 74, use a private audio RNG and GU's positional owner requests. */
#include "shen_se.inc"
static struct {
    unsigned owner, rng, area, remaining;
    float origin[3];
} shen_feedback;

static int shen_crossed(const FuPoseClock *c, float at) {
    float next=c->current+c->increment;
    if (!(c->increment>0.f) || at<c->current) return 0;
    if (next>c->end) {
        if (c->flags&2u) return c->loop_start+(next-c->end)<c->end;
        next=c->end;
    }
    return at<next;
}

static void shen_present(unsigned base, void *obj, unsigned clip, const FuPoseClock *c, int dead) {
    unsigned area=FIELD(unsigned char,obj,0x1054);
    if(shen_feedback.owner!=(unsigned)obj) {
        shen_feedback.owner=(unsigned)obj;
        shen_feedback.rng=0x55f074u;
        shen_feedback.remaining=0;
    }
    if(shen_feedback.area!=area || dead) shen_feedback.remaining=0;
    shen_feedback.area=area;
    if(shen_feedback.remaining) --shen_feedback.remaining;
    if(clip>=60 || area<1 || area>5 || ((unsigned(*)(void))(base+0x4971c))()!=area) {
        shen_feedback.remaining=0;return;
    }
    if(!dead && shen_quake_at(clip,c->current,c->increment,c->loop_start,c->end,c->flags)) {
        /* FU 08813024 mode 2, 30 ticks, decrement before draw. */
        shen_feedback.remaining=29;
        for(unsigned i=0;i<3;i++)shen_feedback.origin[i]=FIELD(float,obj,0x40+i*4);
    }
    unsigned mgr=FIELD(unsigned,base,0x1896f5c);
    if(!mgr || FIELD(unsigned,obj,0x490)!=41 || !FIELD(unsigned,obj,0x494))return;
    unsigned map=FIELD(unsigned,obj,0x498);
    if(!map)return;
    for(unsigned i=shen_se_begin[clip];i<shen_se_begin[clip+1];++i) {
        const ShenSE *v=shen_se_list+i;
        if(!shen_crossed(c,(float)v->tick))continue;
        unsigned id=v->id0;
        if(v->weight0<8) {
            shen_feedback.rng=shen_feedback.rng*1664525u+1013904223u;
            unsigned r=(shen_feedback.rng>>16)&7u;
            if(r>=v->weight0+v->weight1)continue;
            if(r>=v->weight0)id=v->id1;
        }
        if(FIELD(unsigned char,map,v->joint)>=41)continue;
        float mat[16] __attribute__((aligned(16)));
        ((void(*)(void *,unsigned,float *))(base+0xc1660))(obj,v->joint,mat);
        float pos[4] __attribute__((aligned(16)));
        const float *delta=shen_offsets[v->offset];
        for(unsigned k=0;k<3;k++)
            pos[k]=mat[12+k]+mat[k]*delta[0]+mat[4+k]*delta[1]+mat[8+k]*delta[2];
        pos[3]=1.f;
        ((void(*)(unsigned,unsigned,void *,const float *,unsigned,int))(base+0x4efb98))
            (mgr,id,obj,pos,area,-2);
    }
}
