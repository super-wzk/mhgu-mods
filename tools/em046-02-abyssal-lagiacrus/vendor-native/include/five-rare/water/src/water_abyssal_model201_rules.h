/* JP v96 2338148/23386AC/2338E98: class35, em069_201.
 * This is the object's controller, not an EFL lifetime or an animation clock.
 * GU owns each uModel; the original controller owns spawning/colour/scale. */
#ifndef WATER_ABYSSAL_MODEL201_RULES_H
#define WATER_ABYSSAL_MODEL201_RULES_H
#include <stdbool.h>
#include <stdint.h>
typedef struct {
    float start_wait,spawn_wait,base_scale;
    unsigned code,count,phase[2];
} AbModel201;
static void ab_model201_begin(AbModel201 *s,unsigned code,float scale) {
    *s=(AbModel201){.start_wait=1,.spawn_wait=2,.base_scale=scale*1.2f,
                    .code=code,.count=1};
}
static uint32_t ab_model201_colour(unsigned phase) {
    /* Both 2278E7C and GU72C08 decode low byte R, high byte alpha.
     * Keep the numeric source colour; swapping byte order changes blue to red. */
    const uint32_t rgba[]={0xffffe5b4u,0xfff29968u,0xff963922u,0};
    return rgba[phase<3?phase:3];
}
/* -1 retires, 0 waits, 1 updates, 2 first creates the additional model.
 * The second model's spawn jitter consumes the original six RNG draws at
 * the native boundary: three angles followed by three axis scales. */
static int ab_model201_step(AbModel201 *s,float dt) {
    if(!(dt>0))return 0;
    s->start_wait-=dt;if(s->start_wait>=0)return 0;
    s->spawn_wait-=dt;int result=1;
    if(s->spawn_wait<0 && s->count<(s->code<2?2u:1u)) {
        s->count++;s->spawn_wait=2;result=2;
    }
    unsigned done=0;
    for(unsigned i=0;i<s->count;i++)done+=s->phase[i]>=3;
    return done==(s->code<2?2u:1u)?-1:result;
}
#endif
