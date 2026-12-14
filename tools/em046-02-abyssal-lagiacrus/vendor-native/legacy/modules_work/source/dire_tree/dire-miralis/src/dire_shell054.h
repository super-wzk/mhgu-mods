/* Source258A7F4 ->258A714 ->280BB74 ->2809D78, kinds0/1.
 * Part queue payloads are packed trajectory parameters, not FX selectors.
 * Original bone matrices/seed/orientation are supplied at the actual fire
 * tick. Never cache a pose at enqueue or use the actor origin for every part.
 */
#ifndef DIRE_SHELL054_H
#define DIRE_SHELL054_H
#include <stdbool.h>
#include <stdint.h>
#include <math.h>
#include "dire_parts.h"
#include "dire_shell054_data.h"

typedef struct {
    unsigned kind,payload,bone;
    float local[3];
    uint16_t pitch_offset,yaw_offset;
} DireShell054Launch;
typedef struct {
    float position[3],previous[3],velocity[3],acceleration[3];
    unsigned angle[3],kind,payload,hit_row;
    float remaining,previous_remaining;
} DireShell054Flight;
typedef bool (*DireShell054Rotate)(void *,float *,const unsigned *);
/* Sound uses22782D4's world bone POSITION; flight uses25A9460's matrix.
 * Keep separate inputs: their native lookup/lifetime paths differ. */
typedef bool (*DireShell054BonePosition)(void *,unsigned,float *);
typedef bool (*DireShell054Sound)(void *,unsigned,const float *);
typedef bool (*DireShell054Submit)(void *,const DireShell054Launch *);
typedef struct {
    void *context;unsigned quest;float scale;
    DireShell054BonePosition bone_position;DireShell054Sound sound;DireShell054Submit submit;
} DireShell054PartHost;

static inline bool dire_shell054_launch(unsigned kind,int part,unsigned payload,
                                       unsigned quest,float scale,DireShell054Launch *out) {
    if(kind>1 || part<0 || part>=5)return dmcap_false(__FILE__,__func__,__LINE__);
    const DirePartRecipe *r=&dire_part_recipes[quest==0x2b4][part];
    out->kind=kind;out->payload=payload;out->bone=r->bone;
    for(unsigned i=0;i<3;i++)out->local[i]=r->position[i]*scale;
    out->pitch_offset=0;out->yaw_offset=(uint16_t)(((payload>>12)&255u)<<8);
    return true;
}
/* Original258A714 emits audio before2189BF4 constructs the shell. This
 * callback can be installed directly as DirePartServices.fire. Submission
 * retains the bone/local descriptor so construction obtains its own matrix.
 */
static inline bool dire_shell054_part_fire(void *context,unsigned kind,int part,unsigned payload) {
    DireShell054PartHost *h=context;DireShell054Launch launch;float position[3];
    if(!dire_shell054_launch(kind,part,payload,h->quest,h->scale,&launch) ||
       !h->bone_position(h->context,launch.bone,position))return dmcap_false(__FILE__,__func__,__LINE__);
    if(!h->sound(h->context,position[1]<0?144:44,position))return dmcap_false(__FILE__,__func__,__LINE__);
    return h->submit(h->context,&launch);
}
/* One persistent queue per actor. Only the final object submission and flare
 * controller are engine services; fire is wired here, not left to each action.
 * Both enqueue and step use the same contexts. Never reset at motion change. */
typedef struct {
    DirePartServices parts;
    DireShell054PartHost shell;
} DireShell054PartsHost;
static inline bool dire_shell054_parts_counter(void *context,unsigned part,unsigned *value) {
    DireShell054PartsHost *h=context;
    return h->parts.counter(h->parts.context,part,value);
}
static inline bool dire_shell054_parts_flare(void *context,int part) {
    DireShell054PartsHost *h=context;
    return h->parts.flare(h->parts.context,part);
}
static inline bool dire_shell054_parts_fire(void *context,unsigned kind,int part,unsigned payload) {
    DireShell054PartsHost *h=context;
    return dire_shell054_part_fire(&h->shell,kind,part,payload);
}
static inline DirePartServices dire_shell054_parts_services(DireShell054PartsHost *h) {
    DirePartServices services={h,dire_shell054_parts_counter,dire_shell054_parts_flare,dire_shell054_parts_fire};
    return services;
}
static inline bool dire_shell054_parts_enqueue(DireParts *s,unsigned table,int base,bool hot,DireShell054PartsHost *h) {
    DirePartServices services=dire_shell054_parts_services(h);
    return dire_parts_enqueue(s,table,base,hot,&services);
}
static inline bool dire_shell054_parts_step(DireParts *s,float dt,bool suppressed,DireShell054PartsHost *h) {
    DirePartServices services=dire_shell054_parts_services(h);
    return dire_parts_step(s,dt,suppressed,&services);
}
static inline uint16_t dire_shell054_seed(uint16_t seed,unsigned index) {
    unsigned shift=dire_shell054_shift[index];
    return (uint16_t)(((unsigned)seed<<shift) |
        (((unsigned)seed&dire_shell054_mask[index])>>(16-shift)));
}
/* Read-only reuse of water-combat's205DB54 X/Y/Z transform, retaining its
 * f32 radians and FMA ordering. SDK sinf/cosf remain standard-math services. */
static inline bool dire_shell054_rotate(void *context,float v[3],const unsigned angle[3]) {
    (void)context;
    for(unsigned axis=0;axis<3;axis++) {
        float radians=((float)(uint16_t)angle[axis]*6.2831854820251465f)*0.0000152587890625f;
        float s=sinf(radians),c=cosf(radians);
        unsigned i=axis==0?1:0,j=axis==2?1:2;
        float a=v[i],b=v[j];
        if(axis==1){v[i]=fmaf(c,a,s*b);v[j]=fmaf(c,b,-s*a);}
        else {v[i]=fmaf(c,a,-s*b);v[j]=fmaf(s,a,c*b);}
    }
    return true;
}
/* Source205DE04 rotates the local vector; the caller adds matrix translation
 * afterwards. Preserve that FMA order. Bone scale is already in the matrix.
 */
static inline bool dire_shell054_begin_unrotated(const DireShell054Launch *launch,
        const float matrix[16],const unsigned owner_angle[3],uint16_t seed,
        DireShell054Flight *out) {
    if(launch->kind>3)return dmcap_false(__FILE__,__func__,__LINE__);
    out->kind=launch->kind;out->payload=launch->payload;
    out->angle[0]=owner_angle[0]+launch->pitch_offset;
    out->angle[1]=owner_angle[1]+launch->yaw_offset;out->angle[2]=0;
    out->hit_row=dire_shell054_hit_rows[launch->kind];
    out->remaining=out->previous_remaining=(float)dire_shell054_lifetime[launch->kind];
    for(unsigned i=0;i<3;i++) {
        out->position[i]=launch->kind<2?fmaf(matrix[8+i],launch->local[2],
            fmaf(matrix[i],launch->local[0],matrix[4+i]*launch->local[1]))+matrix[12+i]:launch->local[i];
        out->previous[i]=out->position[i];
        out->velocity[i]=dire_shell054_velocity[launch->kind][i];
        out->acceleration[i]=dire_shell054_acceleration[launch->kind][i];
    }
    if(launch->kind==1) {
        unsigned value=dire_shell054_seed(seed,launch->payload&7);
        unsigned spread=((launch->payload>>4)&255u)<<8;
        if(spread)out->angle[1]+=value%spread-(spread>>1);
        out->velocity[2]+=dire_shell054_speed_add[(launch->payload>>24)&7];
        unsigned variation=(launch->payload>>20)&15;
        if(variation)out->velocity[2]+=(float)(value%variation);
    }
    return true;
}
static inline bool dire_shell054_begin(const DireShell054Launch *launch,
        const float matrix[16],const unsigned owner_angle[3],uint16_t seed,
        DireShell054Rotate rotate,void *context,DireShell054Flight *out) {
    return dire_shell054_begin_unrotated(launch,matrix,owner_angle,seed,out) &&
           rotate(context,out->velocity,out->angle);
}
/* Reuse water-combat's source27AEBD4 integration semantics: integer source
 * dt substeps then a fractional remainder, each multiplied by0.5. Keep the
 * independently stored swept endpoint; GU writes object+1000 after motion.
 */
static inline void dire_shell054_integrate(DireShell054Flight *s,float dt) {
    for(unsigned axis=0;axis<3;axis++)s->previous[axis]=s->position[axis];
    int whole=(int)dt;
    for(int step=0;step<whole;step++)
        for(unsigned axis=0;axis<3;axis++) {
            s->position[axis]=fmaf(s->velocity[axis],0.5f,s->position[axis]);
            s->velocity[axis]=fmaf(s->acceleration[axis],0.5f,s->velocity[axis]);
        }
    float remainder=dt-(float)whole;
    if(remainder>0.00009999999747378752f)
        for(unsigned axis=0;axis<3;axis++) {
            s->position[axis]=fmaf(s->velocity[axis],remainder*0.5f,s->position[axis]);
            s->velocity[axis]=fmaf(s->acceleration[axis],remainder*0.5f,s->velocity[axis]);
        }
}
#endif
