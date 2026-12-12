/* FU em55 main6/sub0, 09D1D700..09D1DB00. Service boundaries are explicit:
 * target angle, scaled local root Z, turn helper and event completion.
 * No engine fields, GU animation clock, camera or world movement here. */
typedef struct {
    unsigned substate,pose,yaw;
    int timer;
    float remaining,position[3],target[3];
} FuIntroState;
typedef struct {
    unsigned target_yaw,turn_done,camera_done,skip;
    float root_z;
    const struct Input *animation;
} FuIntroInput;
typedef struct {
    int clip;
    unsigned place,turn_begin,clear_hidden,shot,finished,skip_finish;
} FuIntroOutput;
static float intro_length(float x,float z) {
    float q=x*x+z*z;__asm__("vsqrt.f32 %0,%1":"=t"(q):"t"(q));return q;
}
static void intro_segment(FuIntroState *s,const FuIntroInput *i,
                          FuIntroOutput *o,unsigned second) {
    s->position[0]=second?9907.f:5875.f;s->position[1]=-266.f;
    s->position[2]=second?9164.f:10253.f;
    s->target[0]=second?12961.f:7127.f;s->target[1]=-266.f;
    s->target[2]=second?10152.f:10005.f;
    s->yaw=(i->target_yaw+0x8000u)&65535u;
    s->remaining=intro_length(s->target[0]-s->position[0],s->target[2]-s->position[2]);
    o->place=1;
}
void shen_fu_intro_step(FuIntroState *s,const FuIntroInput *i,FuIntroOutput *o) {
    *o=(FuIntroOutput){.clip=-1};
    switch(s->substate) {
    case 0:
        s->substate=1;s->pose=1;s->timer=150;o->clip=3;
        intro_segment(s,i,o,0);break;
    case 1:
        s->remaining+=i->root_z;
        if(s->remaining<=0){s->substate=2;intro_segment(s,i,o,1);}break;
    case 2:
        s->remaining+=i->root_z;
        if(s->remaining<=0) {
            s->substate=3;s->target[0]=11711.f;s->target[1]=-266.f;
            s->target[2]=12920.f;o->turn_begin=1;
        }break;
    case 3:
        if(i->turn_done) {
            s->substate=4;s->timer=300;o->clear_hidden=1;o->clip=13;
        }break;
    case 4:
        if(--s->timer<0){s->substate=5;o->clip=14;}break;
    case 5:
        if(shen_marker(i->animation,4.f))o->shot=1;
        if(i->camera_done){s->substate=6;o->finished=1;}
        else if(i->skip) {
            /* Literal skip landing; do not substitute the ordinary spawn. */
            s->position[0]=12984.099609375f;s->position[1]=-266.79998779296875f;
            s->position[2]=10159.2998046875f;s->yaw=0x6e9fu;s->pose=0;
            o->place=o->skip_finish=1;
        }break;
    }
}
