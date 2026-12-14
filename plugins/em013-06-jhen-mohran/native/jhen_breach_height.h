/* MH3U 024A9440 -> 025BE090/025B996C. Visual record70, NOT world Y.
 * Tables are the original BE float32 pairs, including the terminal sentinel.
 * 025ADDAC -> 2277B00 adds drift * (model scale / metadata08) after blend.
 * em025 metadata10215A0C+08 is 2.0, as in the shared Dire visual path. */
#pragma once
#include <math.h>
#include <stddef.h>
static const float jhen_breach_height17[][2] = {
    {0,10},{100,10},{200,7},{-1,0}
};
static const float jhen_breach_height32[][2] = {
    {0,8},{70,7},{170,4},{210,0x1.19999ap+1f},{240,0},{520,0},{-1,0}
};
static inline float jhen_breach_height_sample(const float (*table)[2], float frame) {
    for (size_t i=0;;i++) {
        if (table[i][0]<0) return table[i][1];
        if (table[i][0]<=frame && frame<=table[i+1][0]) {
            float alpha=(frame-table[i][0])/(table[i+1][0]-table[i][0]);
            return fmaf(table[i+1][1]-table[i][1],alpha,table[i][1]);
        }
    }
}
static inline float jhen_breach_height_step(float drift, unsigned clip,
        float frame, float native_rate, float source_dt) {
    const float (*table)[2]=clip==17 ? jhen_breach_height17 : jhen_breach_height32;
    float delta=jhen_breach_height_sample(table,frame)*(native_rate+native_rate);
    drift=fmaf(delta,source_dt*0.5f,drift);
    return drift<630.f ? drift : 630.f;
}
