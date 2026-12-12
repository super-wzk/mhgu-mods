/* Include after fu_q3_movement.c. Actual sub6/7 wrappers choose bearing-8000;
 * common turn helper/table otherwise identical. Backwards09D1B968/BBA8 uses
 * bearing+8000 and ADDS signed rootZ to its positive distance budget. */
void shen_back_align_step(FuQ3MotionState *s,const FuQ3MotionInput *in,FuQ3MotionOutput *out) {
    FuQ3MotionInput facing=*in;
    facing.target_yaw=(in->target_yaw-0x8000u)&65535u;
    shen_q3_align_step(s,&facing,out);
}
void shen_back_step(FuQ3MotionState *s,const FuQ3MotionInput *in,FuQ3MotionOutput *out) {
    motion_output(out);
    if(s->substate==0) {
        s->substate=1;s->flags&=~2u;s->pose=in->low!=0;
        out->clip=in->low?3:32;s->rate=30;return;
    }
    if(s->substate!=1)return;
    if(s->tracking) {
        out->yaw_query=1;
        u32 delta=(((in->target_yaw+0x8000u)&65535u)-s->yaw)&65535u;
        if(delta<0x8001u)s->yaw+=delta<0x40u?delta:0x40u;
        else if(delta<0xffc1u)s->yaw-=0x40u;
        else s->yaw+=delta;
    }
    out->root_read=1;s->remaining=s->remaining+in->scaled_root_z;
    if(s->remaining<=0.f)motion_finish(s,out);
}
