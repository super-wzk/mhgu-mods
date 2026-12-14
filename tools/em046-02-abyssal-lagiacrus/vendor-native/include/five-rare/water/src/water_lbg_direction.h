/* JP96 28A7360, underwater ordinary projectile direction. GU projectile
 * kinds retain their own target/launch profiles after this body adapter. */
#ifndef WATER_LBG_DIRECTION_H
#define WATER_LBG_DIRECTION_H
#include <stdint.h>
#include <stdbool.h>
static inline uint16_t water_lbg_direction_tilt(int8_t tilt) {
    /* Keep fdivs/fmuls/fdivs/fadds and fctiwz order. In particular negative
     * values use +.5 followed by truncation, not round or floor. */
    float fraction=(float)tilt/100.f;
    float degrees=-45.f*fraction;
    float units=degrees*65536.f;
    units=units/360.f;
    return (uint16_t)(int)(units+.5f);
}
static inline bool water_lbg_native_ordinary_direction(unsigned kind) {
    /* GU2A740C jump table: target2, straight4, lob6/7 and10/11/14
     * have actual special consumers. The other rows use virtual554. */
    return kind!=2 && kind!=4 && kind!=6 && kind!=7 &&
        kind!=10 && kind!=11 && kind!=14;
}
#endif
