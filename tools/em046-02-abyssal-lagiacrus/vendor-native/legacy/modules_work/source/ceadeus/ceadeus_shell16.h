/* Ordinary source016/0 only. Source27EB6FC/27EBD94 and27E94B0.
 * Native GU owns allocation, collision, history, material draw and cleanup.
 * This rule owns the source clocks, two-update transition and source pose. */
#ifndef CEADEUS_SHELL16_H
#define CEADEUS_SHELL16_H
#include "ceadeus_actions.h"
#include <math.h>
#include <string.h>
typedef struct {
    float elapsed,previous,spin,timer,previous_timer,scale;
    uint32_t phase,subphase,motion,subtype,angles[3];
} CeShell16;
typedef struct {
    float dt,fade_dt;
    uint32_t owner_life,owner_invalid,motion,cross510;
} CeShell16Input;
typedef struct {
    float scale[3],model_position[3],anchor[3],endpoint[3],quaternion[4];
    uint32_t alpha;
} CeShell16Pose;
enum {CE_S16_POSE=1,CE_S16_REFRESH,CE_S16_CLEAR,CE_S16_RETIRE};
typedef void (*CeShell16Service)(void *,uint32_t,uint32_t);
static float ce_s16_curve_sub(unsigned subtype,float t,unsigned mode,unsigned z) {
    if(subtype==1u) {
        /* Source tables10298CF4/D64/DD4/E44, subtype1. */
        if(mode) {
            if(z)return t<2?2.f+(t/2.f)*.47500014305114746f:2.47500014305114746f;
            return t<10?1.f-t/10.f:0;
        }
        if(z)return t<5?(t/5.f)*2.200000047683716f:2.200000047683716f;
        return t<3?(t/3.f)*.6000000238418579f:.6000000238418579f;
    }
    if(subtype==18u) {
        if(mode) {
            if(z)return t<7?4.0f+(t/7.0f)*.5f:4.5f;
            return t<10?.5f*(1.0f-t/10.0f):0;
        }
        return t<3?(t/3.0f)*(z?4.0f:.5f):(z?4.0f:.5f);
    }
    if(subtype==19u) {
        if(mode) {
            if(z)return t<7?12.0f+(t/7.0f)*1.0f:13.0f;
            return t<10?1.5f*(1.0f-t/10.0f):0;
        }
        if(z)return t<3?(t/3.0f)*12.0f:12.0f;
        return t<4?(t/4.0f)*1.5f:1.5f;
    }
    if(mode) {
        if(z)return t<7?4.0f+(t/7.0f)*.5f:4.5f;
        return t<10?1.0f-t/10.0f:0;
    }
    return t<3?(t/3.0f)*(z?4.0f:1.0f):(z?4.0f:1.0f);
}
static float ce_s16_fade_frame(unsigned subtype) {
    return subtype==1u?682.f:subtype==18u?744.f:(subtype==19u?444.f:510.f);
}
static void ce_s16_rotate(float v[3],const uint32_t angles[3]) {
    /* Existing source205CC98 transform: X then Y then Z. */
    for(unsigned axis=0;axis<3;axis++) {
        float a=((float)(uint16_t)angles[axis]*6.2831854820251465f)*.0000152587890625f;
        float s=sinf(a),c=cosf(a);unsigned i=axis==0?1:0,j=axis==2?1:2;
        float x=v[i],y=v[j];
        if(axis==1){v[i]=fmaf(c,x,s*y);v[j]=fmaf(c,y,-s*x);}
        else {v[i]=fmaf(c,x,-s*y);v[j]=fmaf(s,x,c*y);}
    }
}
static void ce_s16_update(CeShell16 *s,const CeShell16Input *in,unsigned mode,
    CeShell16Service service,void *context) {
    s->previous=s->elapsed;s->elapsed+=in->dt;
    s->spin=fmaf(in->dt,.5f,s->spin);service(context,CE_S16_POSE,mode);
}
CE_API void ceadeus_shell16_init_sub(CeShell16 *s,unsigned subtype,unsigned motion,
    const uint32_t angles[3],float scale) {
    memset(s,0,sizeof *s);s->subtype=subtype;s->motion=motion;s->phase=1;s->scale=scale;
    memcpy(s->angles,angles,12);
}
CE_API void ceadeus_shell16_init(CeShell16 *s,unsigned motion,const uint32_t angles[3],float scale) {
    ceadeus_shell16_init_sub(s,0,motion,angles,scale);
}
CE_API void ceadeus_shell16_tick(CeShell16 *s,const CeShell16Input *in,
    CeShell16Service service,void *context) {
    if(s->phase==1) {
        if((in->owner_life!=1 && in->owner_life!=2) || in->owner_invalid) {
            s->phase=3;service(context,CE_S16_RETIRE,0);return;
        }
        if(in->motion!=s->motion || in->cross510) {
            s->elapsed=s->previous=0;s->phase=2;
            ce_s16_update(s,in,1,service,context);
        }
        /* Original fallthrough27EBD4C, even after changing to phase2. */
        service(context,CE_S16_REFRESH,0);ce_s16_update(s,in,0,service,context);
    } else if(s->phase==2) {
        if((in->owner_life!=1 && in->owner_life!=2) || in->owner_invalid) {
            s->phase=3;service(context,CE_S16_CLEAR,0);return;
        }
        if(s->subphase==0) {
            s->subphase=1;service(context,CE_S16_CLEAR,0);s->timer=s->previous_timer=30;
        } else if(s->subphase!=1)return;
        s->previous_timer=s->timer;s->timer-=in->fade_dt;
        if(s->timer<0){s->phase=3;return;}
        ce_s16_update(s,in,1,service,context);
    } else if(s->phase==3)service(context,CE_S16_RETIRE,0);
}
CE_API void ceadeus_shell16_pose(const CeShell16 *s,unsigned mode,unsigned random,
    const float bone_position[3],const float bone_rotation[16],CeShell16Pose *out) {
    float xy=ce_s16_curve_sub(s->subtype,s->elapsed,mode,0),z=ce_s16_curve_sub(s->subtype,s->elapsed,mode,1);
    if(!mode)xy=fmaf((float)(random&1),.1f,xy);
    out->scale[0]=out->scale[1]=xy*s->scale;out->scale[2]=z;
    /* Source0 base rotation is0. The30-degree spin is applied after the
     * endpoint vector, so it must not rotate the collision endpoints. */
    float vector[3]={0,0,z*2500},anchor_vector[3]={0,0,500};
    ce_s16_rotate(vector,s->angles);ce_s16_rotate(anchor_vector,s->angles);
    for(unsigned i=0;i<3;i++) {
        float p=bone_position[i]+(-50.f)*bone_rotation[4+i];
        out->model_position[i]=p;out->anchor[i]=p+anchor_vector[i];out->endpoint[i]=p+vector[i];
    }
    float hx=(float)(uint16_t)s->angles[0]*(3.1415927410125732f/65536.f),
        hy=(float)(uint16_t)s->angles[1]*(3.1415927410125732f/65536.f),
        hz=(float)(uint16_t)s->angles[2]*(3.1415927410125732f/65536.f);
    float sx=sinf(hx),cx=cosf(hx),sy=sinf(hy),cy=cosf(hy),sz=sinf(hz),cz=cosf(hz);
    /* Rz*Ry*Rx followed by the source's local Z spin. */
    float q[4]={cy*sx*cz-sy*cx*sz,sy*cx*cz+cy*sx*sz,
                cy*cx*sz-sy*sx*cz,cy*cx*cz+sy*sx*sz};
    float hzlocal=(float)(uint16_t)(uint32_t)(5461.f*s->spin)*(3.1415927410125732f/65536.f),sl=sinf(hzlocal),cl=cosf(hzlocal);
    out->quaternion[0]=q[0]*cl+q[1]*sl;out->quaternion[1]=q[1]*cl-q[0]*sl;
    out->quaternion[2]=q[3]*sl+q[2]*cl;out->quaternion[3]=q[3]*cl-q[2]*sl;
    int tick=(int)s->elapsed;
    out->alpha=tick>10?(mode?0:255):(uint32_t)fmaf(mode?-255.f:255.f,(float)tick/10.f,mode?255.f:0.f);
}
/* 3U 027E9C6C live bone-3 tracked beam pose for em070 subtypes 18 (+30 deg)
 * and 19 (+20 deg). Outputs orthonormalized rotated visual basis in basis_out. */
CE_API void ceadeus_shell16_pose_bone(const CeShell16 *s,unsigned mode,unsigned random,
    const float joint_matrix[16],CeShell16Pose *out,float basis_out[16]) {
    float m[16];memcpy(m,joint_matrix,sizeof m);
    float tilt_raw=(s->subtype==19u)?3641.f:5461.f;
    float h=tilt_raw*(6.2831854820251465f/65536.f),sn=sinf(h),cs=cosf(h);
    for(unsigned j=0;j<3;j++) {
        float y=m[4+j],z=m[8+j];
        m[4+j]=cs*y+sn*z;m[8+j]=cs*z-sn*y;
    }
    float xy=ce_s16_curve_sub(s->subtype,s->elapsed,mode,0),z=ce_s16_curve_sub(s->subtype,s->elapsed,mode,1);
    if(!mode)xy=fmaf((float)(random&1),.1f,xy);
    float jscale[3];
    for(unsigned axis=0;axis<3;axis++) {
        unsigned k=4*axis;
        float len=sqrtf(m[k]*m[k]+m[k+1]*m[k+1]+m[k+2]*m[k+2]);
        jscale[axis]=len>1e-5f?len:1.f;
    }
    float dir[3]={m[8]/jscale[2],m[9]/jscale[2],m[10]/jscale[2]};
    for(unsigned j=0;j<3;j++) {
        float p=m[12+j]+(-50.f)*m[4+j];
        out->model_position[j]=p;
        out->anchor[j]=p+500.f*dir[j]*(s->subtype==1u?jscale[2]:1.f);
        out->endpoint[j]=p+(z*2500.f)*dir[j]*(s->subtype==1u?jscale[2]:1.f);
    }
    out->scale[0]=xy*s->scale*jscale[0];
    out->scale[1]=xy*s->scale*jscale[1];
    out->scale[2]=z*jscale[2];
    /* Apply local Z spin only to visual basis, never collision endpoints. */
    float hs=(float)(uint16_t)(uint32_t)(5461.f*s->spin)*(6.2831854820251465f/65536.f);
    sn=sinf(hs);cs=cosf(hs);
    for(unsigned j=0;j<3;j++) {
        float x=m[j],y=m[4+j];
        m[j]=cs*x+sn*y;m[4+j]=cs*y-sn*x;
    }
    for(unsigned axis=0;axis<3;axis++) {
        unsigned k=4*axis;
        float len=sqrtf(m[k]*m[k]+m[k+1]*m[k+1]+m[k+2]*m[k+2]);
        if(len>1e-5f)for(unsigned j=0;j<3;j++)m[k+j]/=len;
    }
    memcpy(basis_out,m,sizeof m);
    int tick=(int)s->elapsed;
    if(s->subtype==1u && !mode)
        out->alpha=tick>=2?255:(uint32_t)(255.f*((float)tick/2.f));
    else out->alpha=tick>10?(mode?0:255):(uint32_t)fmaf(mode?-255.f:255.f,(float)tick/10.f,mode?255.f:0.f);
}
#endif
