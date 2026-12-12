/* FU ULUS-10391 (3,0), translated from 09D1BFD0..09D1C3C8.
 * Developer core only: no GU hook, no world transform, no damage writes.
 * One step means one FU handler invocation, NOT one GU/render frame.
 * The adapter must supply actual animation fields and its verified clock.
 * Service events are requests; a logger is NOT an attack implementation. */
typedef unsigned int u32;
struct State { int substate, timer, pose; u32 flags; float speed; int think; };
struct Input {
    int owned, alive, interrupted, stage;
    u32 play_flags;
    float current, increment, end, loop_start;
    int suppress, random_value;
};
struct Event { u32 kind, variant, angle90, yaw_offset; };
struct Output { int clip, finished, released, count; struct Event events[3]; };
/* Literal behavior of 08864348, including its wrap branch. Caller must
 * not replace this with GU render-frame equality or a guessed epsilon. */
int shen_marker(const struct Input *i, float marker) {
    if(i->suppress)return 0;
    float next=i->current+i->increment;
    int wrap=0;
    if(next>i->end){
        if(i->play_flags&2){ next=i->loop_start+(next-i->end); wrap=1; }
        else next=i->end;
    }
    if(!wrap)return marker>=i->current && marker<next;
    return marker>=i->current && next<i->end;
}
static void event(struct Output *o,u32 angle90,u32 yaw_offset){
    struct Event *e=&o->events[o->count++];
    e->kind=3;e->variant=0;e->angle90=angle90;e->yaw_offset=yaw_offset;
}
void shen_low_combo_step(struct State *s,const struct Input *i,struct Output *o){
    o->clip=-1;o->finished=o->released=o->count=0;
    for(int n=0;n<3;n++)o->events[n]=(struct Event){0,0,0,0};
    if(!i->owned || !i->alive || i->interrupted){o->released=1;return;}
    switch(s->substate){
    case 0:
        s->substate=1;s->flags&=~2u;s->pose=1;s->timer=300;o->clip=13;break;
    case 1:
        if(--s->timer<0){s->substate=2;s->timer=1;o->clip=14;}break;
    case 2:
        if(shen_marker(i,4.0f)){
            if(i->stage==14)event(o,0xf800,0x8000);
            switch(i->random_value&3){
            case 0:event(o,0xff00,0x8000);event(o,i->stage==30?0xe800:0xf800,0x8000);break;
            case 1:event(o,i->stage==30?0xf800:0xff00,0x7800);event(o,0xf800,0x8800);break;
            case 2:event(o,i->stage==30?0xf800:0xff00,0x7400);event(o,0xf800,0x8c00);break;
            case 3:event(o,0xff00,0x7c00);event(o,i->stage==30?0xff00:0xf800,0x8400);break;
            }
        }
        if(!(i->play_flags&1) && --s->timer<=0){s->substate=3;o->clip=15;}break;
    case 3:
        if(!(i->play_flags&1)){
            s->substate=4;s->speed=1.0f;s->flags&=~2u;s->think=1;
            s->pose=s->pose?1:0;o->finished=1;
        }break;
    }
}
