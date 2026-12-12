/* Literal operation order of task09AC677C..67BC. This value is source ticks
 * per ANIMATION update. It says nothing about wall time or AI call cadence.
 * All four FU animation slots receive the same value on this path. */
void shen_fu_animation_rate(float multiplier,unsigned bonus,float *out) {
    float percent=(float)(100u+(unsigned char)bonus)/100.f;
    *out=2.f*(multiplier*percent);
}
