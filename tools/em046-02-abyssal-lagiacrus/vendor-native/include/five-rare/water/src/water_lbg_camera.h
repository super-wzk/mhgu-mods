/* JP96 type6 camera control. Source angles are 65536 units/turn.
 * No GU action/camera owner is called here. Final camera placement, target
 * acquisition and event-camera exclusion are separate consumers. */
#ifndef WATER_LBG_CAMERA_H
#define WATER_LBG_CAMERA_H
#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint8_t group;
    uint16_t request;
    bool local,blocked,token29;
} WaterLbgCameraOwner;

/* JP285AB48: this predicate describes particular bowgun action owners;
 * it does not test whether the shoulder button is held. */
static inline bool water_lbg_camera_action_owner(unsigned group,unsigned request) {
    if(group!=4)return false;
    switch(request) {
    case 20:case 21:case 22:case 23:case 24:case 25:case 26:
    case 60:case 61:case 62:case 63:case 64:case 65:case 66:return true;
    default:return false;
    }
}

/* JP28A1194 specialized to actual source type6. 285D814 is a weapon
 * category predicate (true for type6), not "ready" or "aim held". */
static inline bool water_lbg_camera_follow_allowed(WaterLbgCameraOwner o) {
    bool allowed=o.local && !o.blocked;
    if(!o.token29 && !(o.group==4 && (o.request==33 || o.request==35 ||
        o.request==37 || o.request==75 || o.request==77 || o.request==79)))allowed=false;
    if(o.group==0) {
        unsigned r=o.request;
        if(r==1 || r==2 || (r>=5 && r<=7) || r==20 || r==21 || r==28 ||
           r==73 || r==91 || r==122 || (r>=158 && r<=161))allowed=false;
    } else if(o.group==2 || (o.group>=5 && o.group<=11))allowed=false;
    else if(o.group==4) {
        unsigned r=o.request;
        if(r==2 || r==3 || r==19 || (r>=30 && r<=32) || r==42 || r==43 ||
           r==59 || (r>=70 && r<=74))allowed=false;
    }
    return allowed;
}

typedef struct {
    int8_t mode,delay;
    /* slow is source129's collision restriction, produced by227FAA8;
     * it is not GU's camera-speed setting65. */
    uint8_t c0,slow,invert,manual_pitch,height_mode,reset_height,water_pitch;
    uint8_t yaw_latch,yaw_changed,yaw_snap,pitch_snap;
    uint16_t snapped_yaw,snapped_pitch;
    uint32_t pitch,yaw;
    float pitch_time,pitch_previous,yaw_time,yaw_previous;
    float pitch_hold,pitch_hold_previous;
} WaterLbgCamera;

/* JP228614C for water/type6. Delay decrements once per source update,
 * independently of the two floating-point input acceleration clocks. */
static inline void water_lbg_camera_mode(WaterLbgCamera *c,bool allowed,unsigned group) {
    int mode=-1;
    if(allowed) {
        mode=group==1?2:3;
        if(c->mode<0) {
            c->delay=(int8_t)(c->delay-1);
            if(c->delay>0)mode=-1;
        }
    } else c->delay=3;
    c->mode=(int8_t)mode;
}

typedef struct {
    uint32_t tokens; /* source camera-direction predicate2862B70 bits */
    bool blocked,manual_allowed,surface,pitch_recenter,yaw_special;
    bool snap_pitch_valid;
    uint16_t snap_pitch;
    uint16_t body_yaw;
    /* The target consumer can replace the source body-facing recenter yaw.
     * Supplying this endpoint is not a claim that target acquisition matches. */
    bool snap_yaw_valid;
    uint16_t snap_yaw;
    bool recenter_allowed;
    unsigned follow_option;
    float pitch_tick,yaw_tick,hold_tick;
} WaterLbgCameraInput;

static inline bool water_lbg_camera_token(WaterLbgCameraInput i,unsigned bit) {
    return (i.tokens&(1u<<bit))!=0;
}

/* JP2286868 water branch. Bow-only22866F0 is false for source type6. */
static inline void water_lbg_camera_pitch(WaterLbgCamera *c,WaterLbgCameraInput i) {
    if(i.blocked || !water_lbg_camera_token(i,9) || !i.manual_allowed)return;
    c->manual_pitch=0;
    if(water_lbg_camera_token(i,2) || water_lbg_camera_token(i,4)) {
        if(c->pitch_time<12.f) {
            c->pitch_previous=c->pitch_time;c->pitch_time+=i.pitch_tick;
        }
        float fraction=c->pitch_time/12.f;
        unsigned base=!c->c0 && c->slow==1?0x170:0x230;
        unsigned step=(uint16_t)(int)((float)base*fraction);
        unsigned positive=c->invert&2?4:2,negative=c->invert&2?2:4;
        uint32_t pitch=c->pitch;
        if(water_lbg_camera_token(i,positive)) {
            pitch+=step;
            if((int16_t)pitch>0x3e94)pitch=0x3e94;
        } else if(water_lbg_camera_token(i,negative)) {
            pitch-=step;
            if((int16_t)pitch<-0x3e94)pitch=(uint32_t)-0x3e94;
        }
        c->pitch=pitch;c->manual_pitch=1;
        c->pitch_hold=c->pitch_hold_previous=30.f;
    } else {
        if(water_lbg_camera_token(i,0) && i.pitch_recenter) {
            c->pitch=i.snap_pitch_valid?i.snap_pitch:0;
            c->pitch_snap=1;c->snapped_pitch=(uint16_t)c->pitch;
        }
        c->pitch_time=c->pitch_previous=0;
        if(c->pitch_hold>0) {
            c->pitch_hold_previous=c->pitch_hold;c->pitch_hold-=i.hold_tick;
        }
    }
    c->height_mode=3;c->reset_height=0;c->water_pitch=1;
}

/* JP2286DC0. Preserve the source's single-precision operation order and
 * signed16 return. This is not a linear interpolation or a fixed yaw step. */
static inline int16_t water_lbg_camera_yaw_correction(uint16_t difference,float lower) {
    float value=(float)difference,upper=26624.f,scale=.00021701389050576836f;
    if(value<=lower)return 0;
    if(value>=upper) {
        if(value<=65536.f-upper || value>=65536.f-lower)return 0;
        value=(float)(65536-(int)difference);scale=-scale;
    }
    float a=value-lower,b=upper-value;
    a=a*a;b=b*b;
    a=a*.0000152587890625f;b=b*.0000152587890625f;
    a=a*b;a=a*scale;
    return (int16_t)(int)a;
}

/* JP2286EF0 water/type6 branch. Target lookup and its focus yaw/pitch are
 * consumed at the source recenter endpoint, never via a GU gun action. */
static inline void water_lbg_camera_yaw(WaterLbgCamera *c,WaterLbgCameraInput i) {
    if(i.blocked)return;
    unsigned base=c->c0?0x34b:c->slow==1?0x2eb:0x40b;
    bool manual=water_lbg_camera_token(i,9) && i.manual_allowed &&
        (water_lbg_camera_token(i,6) || water_lbg_camera_token(i,8));
    if(manual) {
        if(c->yaw_time<10.f){c->yaw_previous=c->yaw_time;c->yaw_time+=i.yaw_tick;}
        float value=(float)base*(c->yaw_time/10.f);
        unsigned step=(uint16_t)(int)value;
        if(c->invert&1)step=(uint16_t)-(int)step;
        if(water_lbg_camera_token(i,6))c->yaw+=step;
        else if(water_lbg_camera_token(i,8))c->yaw-=step;
        c->yaw_latch=0;c->yaw_changed=0;
        return;
    }
    c->yaw_previous=c->yaw_time=0;
    bool follow=c->mode>=0 && i.follow_option!=1;
    if(follow) {
        /* Type6 never enters the bow-specific22866F0 branch. */
        if(c->mode==1)c->yaw+=(int32_t)water_lbg_camera_yaw_correction(
            (uint16_t)((i.body_yaw^0x8000)-c->yaw),0);
        else if(c->mode==0 || c->mode==2 || c->mode==3)
            c->yaw+=(int32_t)water_lbg_camera_yaw_correction(
                (uint16_t)((i.body_yaw^0x8000)-c->yaw),4096.f);
        if((c->mode==2 || c->mode==3) && !water_lbg_camera_token(i,0))return;
    } else if(i.yaw_special) {
        if(!c->yaw_changed) {
            c->yaw=(uint16_t)(i.body_yaw+0x8000);c->yaw_snap=1;
            c->snapped_yaw=(uint16_t)c->yaw;c->yaw_previous=c->yaw_time=10;
        }
        c->yaw+=(int32_t)water_lbg_camera_yaw_correction(
            (uint16_t)((i.body_yaw^0x8000)-c->yaw),0);
        c->yaw_latch=0;c->yaw_changed=0;return;
    } else if(!water_lbg_camera_token(i,0) || !i.recenter_allowed) {
        c->yaw_latch=0;c->yaw_changed=0;return;
    }
    if(water_lbg_camera_token(i,0)) {
        c->yaw=(uint16_t)(i.body_yaw+0x8000);
        if(!follow && i.snap_yaw_valid)c->yaw=i.snap_yaw;
        c->yaw_snap=1;c->snapped_yaw=(uint16_t)c->yaw;
        c->yaw_previous=c->yaw_time=10;c->yaw_changed=1;
    }
    c->yaw_latch=0;
}
#endif
