/* JP Wii U v96 uShell005: 27AEBD4. Only the source motion difference;
 * native GU shell allocation, collision, effects and destruction stay native.
 * This leaf is not installed into an object updater yet. */
#ifndef WATER_ABYSSAL_SHELL_MOTION_H
#define WATER_ABYSSAL_SHELL_MOTION_H
#include <math.h>
static void ab_shell_euler_step(float position[3],float velocity[3],
                                const float acceleration[3],float dt) {
    for(unsigned i=0;i<3;i++) {
        position[i]=fmaf(velocity[i],dt,position[i]);
        velocity[i]=fmaf(acceleration[i],dt,velocity[i]);
    }
}
static void ab_shell_source_motion(float position[3],float velocity[3],
                                   const float acceleration[3],float clock,
                                   float remainder_threshold) {
    /* Original function splits clock at INTEGER boundaries, then applies
     * constant100741C4 (0.5) inside each substep. One large Euler step gives
     * different positions. The original caller owns the clock and restores
     * it on return. Zero clock must not move a paused shell. */
    int whole=(int)clock;
    for(int i=0;i<whole;i++)ab_shell_euler_step(position,velocity,acceleration,0.5f);
    float remainder=clock-(float)whole;
    if(remainder>remainder_threshold)
        ab_shell_euler_step(position,velocity,acceleration,remainder*0.5f);
}
#endif
