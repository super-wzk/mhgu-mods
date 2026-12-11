/* One slot of task09ACCBF8. Distance/angle services supplied explicitly.
 * Alert accumulator09ACD0F8 is an output request, not silently implemented.
 * Missing/inactive entries retain old caches; other-area/action3 clears only
 * near-mask and alert accumulation, NOT the candidate mask or priority. */
#include "fu_hunter_priority.c"
typedef struct {
    unsigned present,flags,player_stage,entity_stage,player_action,excluded,slot;
    unsigned yaw,target_yaw;
    unsigned short sectors[4];
    float distance3d,distance_xz,sense_range,notice_range[5],bands[4];
    int increments[4],caps[4],table_timer;
} FuHunterSensorInput;
typedef struct {
    unsigned mask,near_mask;
    int priority,timer,alert;
    float distance3d,distance_xz;
    unsigned target_yaw,sector;
    int category,alert_request;
} FuHunterSensorState;
void shen_hunter_sensor_slot(FuHunterSensorState *s,const FuHunterSensorInput *in) {
    s->category=-1;s->alert_request=-1;
    if(!in->present || !(in->flags&1u) || (unsigned char)in->excluded==1)return;
    unsigned bit=1u<<(in->slot&31u);
    if((unsigned short)in->entity_stage!=(unsigned short)in->player_stage ||
       (unsigned char)in->player_action==3) {
        s->near_mask=(unsigned char)(s->near_mask&~bit);s->alert=0;return;
    }
    s->distance3d=in->distance3d;s->distance_xz=in->distance_xz;
    s->target_yaw=(unsigned short)in->target_yaw;
    if(!(in->distance3d<=in->sense_range)) {
        s->near_mask=(unsigned char)(s->near_mask&~bit);s->alert=0;return;
    }
    s->near_mask=(unsigned char)(s->near_mask|bit);
    unsigned sector=0;
    for(;sector<4;sector++) {
        unsigned half=in->sectors[sector];
        if((unsigned short)(s->target_yaw+half-in->yaw)<=2u*half)break;
    }
    s->sector=sector;
    if(in->distance3d<=in->notice_range[sector]) {
        s->mask=(unsigned char)(s->mask|bit);s->timer=(short)in->table_timer;
    }
    for(unsigned band=0;band<4;band++) {
        /* c.nge/c.nge matches ordered >=; NaN never enters. */
        if(!(in->bands[band]>=in->distance3d && in->bands[band]>=0))continue;
        FuHunterPriorityInput p={in->present,in->flags,in->player_action,in->entity_stage,
            in->player_stage,in->slot,s->mask,s->priority,in->increments[band],in->caps[band],s->timer,in->table_timer};
        FuHunterPriorityOutput out;shen_hunter_priority_add(&p,&out);
        s->mask=out.mask;s->priority=out.priority;s->timer=out.timer;
        s->category=(int)band+3;s->alert_request=(int)band;break;
    }
}
