/* Source205DB54 = X, then Y, then Z. Source27BFCB0 rotates only the
 * horizontal acceleration and restores world gravity afterwards. */
#ifndef WATER_ABYSSAL_SHELL_TRANSFORM_H
#define WATER_ABYSSAL_SHELL_TRANSFORM_H
#include <stdint.h>
#include <math.h>
static void ab_shell_rotate(float v[3],const uint32_t angle[3]) {
    for(unsigned axis=0;axis<3;axis++) {
        float radians=((float)(uint16_t)angle[axis]*6.2831854820251465f)*0.0000152587890625f;
        float s=sinf(radians),c=cosf(radians);
        unsigned i=axis==0?1:0,j=axis==2?1:2;
        float a=v[i],b=v[j];
        if(axis==1){v[i]=fmaf(c,a,s*b);v[j]=fmaf(c,b,-s*a);}
        else {v[i]=fmaf(c,a,-s*b);v[j]=fmaf(s,a,c*b);}
    }
}
static void ab_shell_launch_vectors(const uint32_t angle[3],float velocity[3],float acceleration[3]) {
    velocity[0]=velocity[1]=0;velocity[2]=120;
    acceleration[0]=acceleration[1]=0;acceleration[2]=-1;
    ab_shell_rotate(velocity,angle);ab_shell_rotate(acceleration,angle);
    acceleration[1]=-.5f;
}
/* Source25ADAA0 water pitch relaxation when source flag881 is clear.
 * Ranged handlers hold that flag before the launch, then release it.
 * Preserve the positive branch at exactly half a turn. */
static inline uint16_t ab_shell_relax_pitch(uint16_t pitch,float clock) {
    uint32_t step=(uint32_t)((clock*.5f)*256.f);
    if(pitch<0x8000u)return pitch<step?0:(uint16_t)(pitch-step);
    return pitch>(0x10000u-step)?0:(uint16_t)(pitch+step);
}
#endif
