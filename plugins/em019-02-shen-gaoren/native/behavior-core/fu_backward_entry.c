/* Entry slice of FU 09D1A710 for requested sub1/sub3. Not the backwards
 * animation handler or target-bearing calculation. Input is the result of
 * original 09AC8BF0; that service's other side effects belong to the adapter. */
typedef unsigned int FuBackWord;
typedef struct {
    FuBackWord requested_sub,cached_kind,yaw,target_yaw;
    float distance;
} FuBackwardInput;
typedef struct {
    FuBackWord selected_sub,target_mode;
    float remaining,speed;
} FuBackwardEntry;
int shen_backward_entry(const FuBackwardInput *in,FuBackwardEntry *out) {
    if(in->requested_sub!=1u && in->requested_sub!=3u)return 0;
    FuBackWord d=(in->target_yaw-in->yaw)&65535u;
    out->selected_sub=in->requested_sub;
    if(d<=0x4000u || d>=0xc000u)out->selected_sub--;
    out->target_mode=(in->cached_kind&65535u)!=0;
    out->remaining=out->target_mode?in->distance:500.f;
    out->speed=1.f;
    return 1;
}
