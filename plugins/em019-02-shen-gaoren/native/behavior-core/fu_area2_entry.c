/* Include after fu_q3_route.c. stage30 q0 script09D299C8 has the same
 * before/after distance structure as q3, but sets q1 and calls ret[1]. */
void shen_area2_decide(FuQ3State *s,const FuQ3Input *in,FuQ3Decision *out) {
    FuQ3State local={3,s->sequence};
    shen_q3_decide(&local,in,out);
    if(local.q==4)s->q=1;
    s->sequence=local.sequence;
}
void shen_area2_move_next(FuQ3Move *s,u32 active,FuQ3Request *out) {
    out->request=out->main=out->sub=0;out->done=s->part>=2;
    if(out->done)return;
    out->main=1;out->sub=s->part?(s->pose?1:3):(s->pose?6:7);
    out->request=shen_script_active(active);s->part++;
}
