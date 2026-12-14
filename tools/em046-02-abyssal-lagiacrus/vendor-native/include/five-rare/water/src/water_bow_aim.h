/* JP96 28B284C blends the hunter's base and signed-aim body channels.
 * Its two motion arguments are up/down poses, not equipment animations. */
#ifndef WATER_BOW_AIM_H
#define WATER_BOW_AIM_H
#include <stdbool.h>
#include <stdint.h>
#include <math.h>
typedef struct {uint16_t yaw;int8_t tilt;} WaterBowAim;
/* JP28A4638 mode3 normal direction branch, followed by28D1DB0.
 * Direction queries read current OR previous bow tokens. Both diagonal
 * coefficients truncate before integration; mode3 then scales yaw by1.1.
 * tick is source30Hz time, not the native60Hz update parameter. */
static inline WaterBowAim water_bow_aim_step(WaterBowAim in,uint32_t tokens,
        unsigned option,float tick) {
    bool up=(tokens&(1u<<7))!=0,down=!up && (tokens&(1u<<8));
    bool left=(tokens&(1u<<9))!=0,right=!left && (tokens&(1u<<10));
    if(option==1 || option==3){bool t=up;up=down;down=t;}
    if(option==2 || option==3){bool t=left;left=right;right=t;}
    unsigned pitch_rate=5,yaw_rate=384;
    if((up || down) && (left || right)) {
        pitch_rate=(unsigned)(5.f*.7072135806083679f);
        yaw_rate=(unsigned)(384.f*.7072135806083679f);
    }
    yaw_rate=(unsigned)((float)yaw_rate*1.100000023841858f);
    {
        float delta=up?(float)pitch_rate:down?-(float)pitch_rate:0;
        int tilt=(int8_t)(int32_t)fmaf(delta,
            tick*.5f,(float)in.tilt);
        in.tilt=(int8_t)(tilt>100?100:tilt < -100?-100:tilt);
    }
    if(left || right)in.yaw=(uint16_t)(int32_t)fmaf(left?(float)yaw_rate:-(float)yaw_rate,
        tick*.5f,(float)in.yaw);
    return in;
}

/* The source stores integer angles after each 30Hz update. Splitting that
 * operation across host render updates loses sub-unit tilt at120/240Hz.
 * Schedule the unchanged source operation in its own time domain; do not
 * turn it into a different floating-point aim algorithm or change FPS. */
static inline WaterBowAim water_bow_aim_advance(WaterBowAim in,uint32_t tokens,
        unsigned option,float tick,float *remaining) {
    *remaining+=tick;
    while(*remaining>=1.f) {
        in=water_bow_aim_step(in,tokens,option,1.f);
        *remaining-=1.f;
    }
    return in;
}
typedef struct {
    unsigned motion,frame;
    float base_weight,aim_weight;
    bool play,enabled;
} WaterBowAimPose;
static inline WaterBowAimPose water_bow_aim_pose(unsigned up,unsigned down,
        int8_t aim,float frame,bool was_enabled) {
    WaterBowAimPose p={.base_weight=1,.enabled=was_enabled};
    if(!aim)return p;
    p.play=true;p.enabled=true;p.frame=(unsigned)(int32_t)(frame+2.f);
    p.motion=aim>0?up:down;
    if(p.motion==1409 || p.motion==1410){p.motion=1408;p.enabled=false;}
    int signed_aim=aim;
    p.aim_weight=(float)(signed_aim<0?-signed_aim:signed_aim)*.01f;
    p.base_weight=1.f-p.aim_weight;
    return p;
}
#endif
