/* Reuse the existing JP96 class4 surface carrier, at an arbitrary query point.
 * Actor near-surface checks and camera-eye checks use different coordinates. */
#ifndef WATER_LBG_SURFACE_H
#define WATER_LBG_SURFACE_H
static bool water_lbg_surface_at(unsigned area,float x,float z,float *height) {
    if(area!=1)return false;
    TaintedGround q=tainted_ground(x,TAINTED_SURFACE_Y,z);
    if(isfinite(q.water)){*height=q.water;return true;}
    return false;
}
#endif
