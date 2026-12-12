/* FU09D1C3C8 parameter0 and 09D1C878 parameter0; local10/11/12.
 * Input is FU animation time, never video frames. Service bits are explicit
 * requests: bit0=09D20C08, bit1=09D20500. GU consumers report their own scope. */
typedef struct { unsigned step,pose,flags,wake; float speed; int timer; unsigned q,task419; } MarchAction;
typedef struct { unsigned sub,active,stage,sequence; struct Input clock; } MarchActionInput;
typedef struct { struct Output action; unsigned services; } MarchActionOutput;
unsigned shen_march_local_choice(unsigned sequence) {
    /* 09AB8BB8..8C10: NOT a new RNG call. Cumulative byte weights10/10/12. */
    unsigned v=sequence&31u;return v<10u?4u:v<20u?5u:6u;
}
void shen_march_action(MarchAction *s,const MarchActionInput *in,MarchActionOutput *out) {
    struct Output *o=&out->action;o->clip=-1;o->count=o->finished=o->released=0;out->services=0;
    if(in->sub==1) {
        switch(s->step) {
        case 0:s->step=1;s->flags&=~2u;s->pose=0;s->timer=390;o->clip=43;break;
        case 1:if(--s->timer<0){s->step=2;s->timer=1;o->clip=44;}break;
        case 2:
            if(shen_marker(&in->clock,4.f)) {
                if(in->stage==12) {o->events[o->count++]=(struct Event){3,0,0xf800,0x8000};}
                else {
                    o->events[o->count++]=(struct Event){5,0,0xe800,0x8000};
                    /* kind8 variant carries source sequence to the original target index. */
                    o->events[o->count++]=(struct Event){8,in->sequence,0x6000,0};
                }
                out->services|=1;
            }
            if(!(in->clock.play_flags&1u) && --s->timer<=0){s->step=3;o->clip=45;}
            break;
        case 3:if(!(in->clock.play_flags&1u)){s->step=4;o->finished=1;}break;
        }
    } else if(in->sub==3 || (in->sub>=4 && in->sub<=6)) {
        if(s->step==0){s->step=1;s->flags&=~2u;s->pose=1;o->clip=in->sub==3?16:(int)in->sub+6;}
        else if(s->step==1) {
            if(in->sub==3 && shen_marker(&in->clock,134.f)) {
                if(in->active && in->stage==28 && s->q<8)s->q=8;
                s->task419|=1;out->services|=2;
            }
            if(!(in->clock.play_flags&1u)){s->step=2;o->finished=1;}
        }
    } else o->released=1;
    if(o->finished){s->speed=1;s->flags&=~2u;s->wake=1;s->pose=s->pose!=0;}
}
