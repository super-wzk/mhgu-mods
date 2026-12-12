/* Fortress stage14 q3/q4 ONLY. 09D29800 and 09D29828 share the
 * same movement/return template; target P2/q4 versus P3/q5 differs.
 * Selector's default is call_spot, NOT deep2[6] (09D29850).
 * No exit/transfer implementation or hunter-selection replacement here. */
#include "fu_q3_route.c"

int shen_area1_route_decide(FuQ3State *s,const FuQ3Input *in,FuQ3Decision *out) {
    if(s->q!=3 && s->q!=4)return 0;
    u32 old=s->q;
    shen_q3_decide(s,in,out);
    if(out->arrived && shen_script_active(in->active))s->q=old+1u;
    return 1;
}
