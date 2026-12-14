/* JP96 E00 owner and28A4638 mode0 precision branch. GU projectile combat
 * remains native. Input bit domains are converted before entering here. */
#ifndef WATER_LBG_PRECISION_H
#define WATER_LBG_PRECISION_H
#include "water_lbg_input.h"
#include "water_lbg_direction.h"
#include "water_lbg_camera.h"
typedef struct {
    bool ready,capable;
    uint32_t actor,equipment;
    float fov;
    double clock;
    uint8_t pending;
} WaterLbgZoom;
static inline void water_lbg_zoom_restart(WaterLbgZoom *z) {
    z->fov=45.f;z->clock=0;z->pending=0;
}
/* JP286B910..9C8: down/left produce17 before up/right produce16.
 * JP202C4E0 aliases the second stick into these digital direction bits.
 * GU2A7D00 uses opposite directions: do not import its land input policy. */
static inline unsigned water_lbg_zoom_controls(uint16_t raw,uint32_t second) {
    unsigned dirs=raw|((second>>20)&15);
    if(dirs&6)return 2;
    if(dirs&9)return 1;
    return 0;
}
static inline float water_lbg_zoom_fov(const WaterLbgZoom *z) {
    return z->ready && z->capable?z->fov:45.f;
}
static inline void water_lbg_zoom_advance(WaterLbgZoom *z,unsigned controls,
    float source_tick,bool blocked) {
    if(!z->ready || !z->capable || blocked) {z->clock=0;z->pending=0;return;}
    if(controls)z->pending=(uint8_t)controls;
    z->clock+=(double)source_tick;
    while(z->clock>=1.) {
        unsigned sampled=controls|z->pending;
        /* JP22842EC..4398: control16 wins, +/-1.75 per source update. */
        if(sampled&1)z->fov=fmaxf(15.f,z->fov-1.75f);
        else if(sampled&2)z->fov=fminf(60.f,z->fov+1.75f);
        z->pending=0;z->clock-=1.;
    }
}
typedef struct {
    bool active,previous_token;
    uint8_t aux;
    float elapsed,clock;
    uint16_t previous_dpad,pending_dpad;
    WaterLbgZoom zoom;
} WaterLbgPrecision;
static inline bool water_lbg_precision_owner(bool active,bool toggle,unsigned group,unsigned request) {
    /*28A2098's actual type6/drawn/water specialization. Public reactions
     *6/7/8 retain E00 here; their entry/cancel handlers clear separately. */
    if(!toggle || group==6 || group==7 || group==8)return active;
    if(group==0) {
        switch(request) {
        case 6:case 7:return false;
        case 1:case 2:case 8:case 15:case 16:case 20:case 21:case 23:
        case 24:case 25:case 26:case 27:case 28:case 73:case 81:case 82:
        case 91:case 100:case 101:case 122:case 123:case 134:
        case 140:case 141:case 142:return active;
        default:return !active;
        }
    }
    if(group==11)return active;
    if(group==1 && (request==20 || request==21))return false;
    if(group==4) {
        switch(request) {
        case 0:case 19:case 20:case 25:case 27:case 28:case 29:case 30:
        case 31:case 32:case 40:case 59:case 60:case 65:case 67:case 68:case 69:return active;
        default:return !active;
        }
    }
    return !active;
}
static inline WaterLbgAim water_lbg_precision_step(WaterLbgPrecision *p,WaterLbgAim in,
    uint16_t dpad,uint16_t analog,unsigned magnitude,unsigned option,bool digital_allowed) {
    p->aux=10;
    unsigned gear=0;uint16_t directions=0;
    if(analog && magnitude>=40) {
        gear=magnitude>=123?3:magnitude>=90?2:1;directions=analog;
    }
    bool digital=digital_allowed && (dpad || p->previous_dpad);
    if(digital)directions|=dpad|p->previous_dpad;
    unsigned speed=0,tilt=0;
    if(digital || gear==3) {
        p->elapsed=fminf(p->elapsed+1.f,32768.f);
        gear=p->elapsed<12.f?2:4;
    } else if(gear)p->elapsed=0;
    if(gear) {speed=gear==1?128:gear==2?215:400;tilt=gear;}
    bool up=directions&0x2000,down=!up && (directions&0x1000);
    bool left=directions&0x800,right=!left && (directions&0x400);
    if(option==1 || option==3){bool t=up;up=down;down=t;}
    if(option==2 || option==3){bool t=left;left=right;right=t;}
    if((up || down) && (left || right)) {
        speed=(unsigned)((float)speed*.7072135806083679f);
        tilt=(unsigned)((float)tilt*.7072135806083679f);
        if(!tilt)tilt=1;
    }
    if(up || down)p->aux=5;
    if(left || right) {
        in.yaw=(uint16_t)(int)fmaf(left?(float)speed:-(float)speed,.5f,(float)in.yaw);
        p->aux=10;
    }
    int delta=up?(int)tilt:down?-(int)tilt:0;
    int next=(int8_t)(int)fmaf((float)delta,.5f,(float)in.tilt);
    in.tilt=(int8_t)(next>100?100:next < -100?-100:next);
    return in;
}
static inline void water_lbg_precision_rotate(float v[3],unsigned axis,uint16_t angle) {
    float a=angle*(6.2831853071795864769f/65536.f),c=cosf(a),s=sinf(a);
    float x=v[0],y=v[1],z=v[2];
    if(axis==0){v[1]=y*c-z*s;v[2]=y*s+z*c;}
    if(axis==1){v[0]=x*c+z*s;v[2]=-x*s+z*c;}
    if(axis==2){v[0]=x*c-y*s;v[1]=x*s+y*c;}
}
static inline void water_lbg_precision_pose(const uint16_t body[3],int8_t tilt,
    const float root[3],float eye[3],float target[3]) {
    /*28A6F0C water anchor rotates X,Y,Z.28A708C constructs Z,X,Y;
     * those are different orders. Table10313C30 is eye0,target+Z1000. */
    float anchor[]={-15.829999923706055f,24.150001525878906f,24.549999237060547f};
    for(unsigned k=0;k<3;k++)water_lbg_precision_rotate(anchor,k,body[k]);
    float forward[]={0,0,1000};
    water_lbg_precision_rotate(forward,2,body[2]);
    water_lbg_precision_rotate(forward,0,(uint16_t)(body[0]+water_lbg_direction_tilt(tilt)));
    water_lbg_precision_rotate(forward,1,body[1]);
    for(unsigned k=0;k<3;k++){eye[k]=root[k]+anchor[k];target[k]=eye[k]+forward[k];}
}
#endif
