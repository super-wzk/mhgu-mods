/* JP96 underwater type4 owners2857C74..28592AC. The host supplies GU
 * equipment qualification/carry; no source ammo directory is an admission gate. */
#ifndef WATER_HBG_SIEGE_PHASE_H
#define WATER_HBG_SIEGE_PHASE_H
#include "water_lbg_phase.h"
typedef struct {
    unsigned request,phase,remaining,config;
    float timer;
    bool selecting,active,confirm_pending;
} WaterHbgSiege;
static inline bool water_hbg_siege_begin(WaterHbgSiege *a,unsigned request,
    bool qualified,unsigned count,unsigned config,WaterLbgStep *e) {
    if(request<59 || request>74)return false;
    unsigned remaining=a->remaining;
    *a=(WaterHbgSiege){.request=request,.active=true,.remaining=remaining,.config=config};
    *e=(WaterLbgStep){.rate=1};
    if(request==59 || request>=70) {
        a->selecting=!qualified;a->timer=qualified?1800.f:0.f;
        if(request==59){a->phase=2;e->play=true;e->logical=1186;e->blend=4;}
    } else if(request==61 || request==66) {
        a->phase=request==61?1:2;
        if(request==61)a->remaining=count;
        e->play=true;e->logical=1188;e->blend=2;
        e->paired_first=1189;e->paired_second=1190;
    } else if(request==62 || request==63) {
        a->phase=1;e->play=true;e->logical=request==62?1191:1194;
        e->paired_first=e->logical+1;e->paired_second=e->logical+2;
    } else if(request==64 || request==65) {
        a->phase=1;e->play=true;e->logical=1197;
        e->paired_first=1198;e->paired_second=1199;
    } else if(request==67) {
        a->phase=1;a->selecting=true;
    } else {
        a->phase=1;e->play=true;e->logical=1187;e->blend=request==60?4:2;
    }
    return true;
}
static inline WaterLbgStep water_hbg_siege_step(WaterHbgSiege *a,float previous,
    float frame,bool complete,float tick,bool any_ammo,bool qualified,bool confirm) {
    WaterLbgStep e={.rate=1};
    if(!a->active)return e;
    unsigned r=a->request;
    if(r==59 || r>=70) {
        if(a->phase==0) {
            if(frame>=24)a->phase=1;
        } else if(a->phase==1) {
                static const unsigned motion[]={1090,1092,1091,1093,1094};
                a->phase=2;e.play=true;e.logical=motion[r-70];
                if(any_ammo){a->selecting=!qualified;a->timer=qualified?1800.f:0.f;}
        } else if(a->phase==2) {
            /* JP102A6184: lower150, buffer100. The chooser remembers
             * a qualified weapon16 from frame50 until its lower bound. */
            if(qualified && confirm && frame>=50)a->confirm_pending=true;
            /* The source chooser rejects and clears the remembered row
             * when its inventory condition43 fails before commitment. */
            if(!any_ammo)a->confirm_pending=false;
            if(any_ammo && a->confirm_pending && frame>=150)e.next_request=61;
            else if(complete){a->phase=3;e.play=true;e.logical=1188;}
        } else if(a->phase==3) {
            if(any_ammo) {
                a->timer+=tick;
                if(a->timer>1800 || (qualified && confirm))e.next_request=61;
            } else if(frame>=4)e.next_request=65;
        }
    } else if(r==61 || r==66) {
        if(a->phase==1){a->timer+=tick;if(a->timer>10)a->phase=2;}
    } else if(r==62 || r==63) {
        if(a->phase==1 && previous<4 && frame>=4) {
            a->phase=2;e.emit=e.camera_shot=e.first_in_round=true;e.scale=1;
            e.consume_loaded=e.consume_carry=true;
            if(a->remaining)a->remaining--;
        }
        else if(a->phase==2) {if(frame>=(r==62?30.f:64.f))a->phase=3;}
        else if(a->phase==3 && complete)e.next_request=66;
    } else if(r==64 || r==65) {
        if(complete) {
            if(r==64)e.next_request=66;
            else if(a->phase==1){a->phase=2;e.play=true;e.logical=1187;e.blend=2;}
            else e.finished=true;
        }
    } else if(r==60) {
        if(complete)e.finished=true;
    } else if(r==67) {
        if(any_ammo) {
            a->timer+=tick;
            if(a->timer>1800 || (qualified && confirm))e.next_request=68;
        } else if(complete)e.next_request=65;
    } else if(r==68) {
        if(complete) {
            if(a->phase==1){a->phase=2;e.play=true;e.logical=1186;e.blend=2;}
            else e.next_request=61;
        }
    } else if(r==69 && complete)e.next_request=41;
    if(e.next_request || e.finished)a->active=false;
    return e;
}
#endif
