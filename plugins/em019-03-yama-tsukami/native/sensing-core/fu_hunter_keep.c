/* Species55 slot decisions from FU09ACB124..09ACB494.
 * The enclosing09AC9CB8 setup, target-point service, world ray and09AD41E8
 * remain external inputs. Do not substitute same-area for either query.
 * For species55, original09ADA7B0 always returns zero (only21/46 exclude).
 */
#include "fu_hunter_maintenance.c"
typedef struct {
    unsigned present,flags,action,stage,status111c,pose;
    float target_y,distance_xz;
    unsigned target_yaw,ray_result,constraint_result;
} FuHunterKeepPlayer;
typedef struct {
    unsigned stage,yaw,half_angle,suppress_acquisition,world_flags;
    float entity_y,max_xz,min_xz,max_above,max_below;
    FuPriorityParameter acquisition;
    int table_timer;
    FuHunterKeepPlayer players[4];
} FuHunterKeepInput;
typedef struct {
    unsigned mask,keep_mask;
    int priority[4],timer[4];
} FuHunterKeepState;
typedef struct {
    /* Diagnostic requests in source order: point, ray, constraint, category0.
     * Services must supply actual answers before this rule is used live. */
    unsigned requests[4],ray_flags[4];
    float ray_target_y[4];
} FuHunterKeepOutput;
void shen_hunter_keep(FuHunterKeepState *s,const FuHunterKeepInput *in,
                      FuHunterKeepOutput *out) {
    for(unsigned i=0;i<4;i++) {
        const FuHunterKeepPlayer *h=&in->players[i];
        unsigned bit=1u<<i;
        out->requests[i]=out->ray_flags[i]=0;out->ray_target_y[i]=0;
        /* An absent registry slot retains its old keep bit. */
        if(!h->present)continue;
        if((unsigned char)h->action==3 ||
           (unsigned short)h->stage!=(unsigned short)in->stage || !(h->flags&1))goto reject;
        if(h->status111c&0x200) {
            s->timer[i]=0;s->priority[i]=0;s->mask=(unsigned char)(s->mask&~bit);
            goto reject;
        }
        out->requests[i]|=1;
        float dy=h->target_y-in->entity_y;
        /* Ordered greater/less tests preserve original NaN branch behavior. */
        if(in->max_above!=0 && dy>0 && dy>in->max_above)goto reject;
        if(in->max_below!=0 && dy<0 && -dy>in->max_below)goto reject;
        if(in->max_xz!=0 && h->distance_xz>in->max_xz)goto reject;
        if(in->min_xz!=0 && h->distance_xz<in->min_xz)goto reject;
        unsigned half=(unsigned short)in->half_angle;
        if((unsigned short)(h->target_yaw+half-in->yaw)>2*half)goto reject;
        out->requests[i]|=2;
        out->ray_target_y[i]=h->target_y+((unsigned char)h->pose==1?50.f:170.f);
        out->ray_flags[i]=(in->world_flags&2)?0x4100:0x100;
        if((unsigned char)h->ray_result==1)goto reject;
        out->requests[i]|=4;
        if((unsigned char)h->constraint_result==1)goto reject;
        if(!(s->keep_mask&bit) && !(unsigned char)in->suppress_acquisition) {
            out->requests[i]|=8;
            FuHunterPriorityInput p={h->present,h->flags,h->action,in->stage,h->stage,
                i,s->mask,s->priority[i],in->acquisition.increment,in->acquisition.cap,
                s->timer[i],in->table_timer};
            FuHunterPriorityOutput result;shen_hunter_priority_add(&p,&result);
            s->priority[i]=result.priority;s->timer[i]=result.timer;s->mask=result.mask;
        }
        s->keep_mask=(unsigned char)(s->keep_mask|bit);
        continue;
reject:
        s->keep_mask=(unsigned char)(s->keep_mask&~bit);
    }
}
