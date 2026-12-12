/* FU non-blended root service, NOT the pose loop-reference cache.
 * 08863CF8..D0C asks [current-increment,current]; 0885F8E8..F924
 * shifts a negative start to zero while retaining interval width.
 * 0885FFBC samples both ends and subtracts end-start. No wrap here.
 * Call before the pose-clock update, as at 08865680 then 0886572C.
 */
typedef struct { float from, to; } FuRootInterval;
int shen_fu_root_interval(float current, float increment, FuRootInterval *out) {
    if(!__builtin_isfinite(current) || !__builtin_isfinite(increment)
       || current<0 || increment<0)return 0;
    float from=current-increment, to=current;
    if(from<0) {to=to-from;from=0;}
    if(!__builtin_isfinite(to))return 0;
    out->from=from;out->to=to;return 1;
}
