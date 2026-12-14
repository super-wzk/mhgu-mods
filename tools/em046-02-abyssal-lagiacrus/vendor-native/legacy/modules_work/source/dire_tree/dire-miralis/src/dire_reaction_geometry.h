/* JP v96 2598570..2598D14 (species query4/5). Matrices are completed WORLD
 * matrices, selected through source bone IDs, not array indices or targets.
 * The two scale factors are SOURCE record+A0/A4, not animation rate. */
#ifndef DIRE_REACTION_GEOMETRY_H
#define DIRE_REACTION_GEOMETRY_H
#include <stdbool.h>
#include <math.h>

typedef struct {float factor_a0,factor_a4;} DireReactionScale;
typedef bool (*DireReactionMatrix)(void *,int,float [16]);

static inline float dire_reaction_local_z(const float bone[16],const float root[16]) {
    float inverse=root[13]*root[9];
    inverse=fmaf(root[12],root[8],inverse);
    inverse=-fmaf(root[14],root[10],inverse);
    float z=bone[13]*root[9];
    z=fmaf(bone[12],root[8],z);
    z=fmaf(bone[14],root[10],z);
    return fmaf(bone[15],inverse,z);
}

static inline bool dire_reaction_query4(unsigned ee,const DireReactionScale *scale,
        DireReactionMatrix matrix,void *context,unsigned *result) {
    float a[16],b[16],c[16],d[16];
    if(ee&4) {
        if(!matrix(context,9,a) || !matrix(context,14,b) ||
           !matrix(context,19,c) || !matrix(context,23,d))return dmcap_false(__FILE__,__func__,__LINE__);
        float left=a[13]+c[13],right=b[13]+d[13];
        *result=left>right;return true;
    }
    if(!matrix(context,19,a) || !matrix(context,23,b))return dmcap_false(__FILE__,__func__,__LINE__);
    float difference=fabsf(a[13]-b[13]);
    float product=scale->factor_a0*scale->factor_a4;
    float threshold=8.0f*product;
    if(!(difference>threshold)) {
        /* Source virtual+B4(-1) is actor+B0. It is not bone0. Retain
         * both reads. PPC ble means !GT, including unordered values. */
        if(!matrix(context,-1,c))return dmcap_false(__FILE__,__func__,__LINE__);
        float left=dire_reaction_local_z(a,c);
        if(!matrix(context,-1,d))return dmcap_false(__FILE__,__func__,__LINE__);
        *result=!(left>dire_reaction_local_z(b,d));
    } else *result=a[13]>b[13];
    return true;
}

/* Source205D76C masks AFTER negating record94. Retain its two rounded
 * multiplies and fused rotation; inverse-root rotation is a different query.
 * sinf/cosf retain the same explicit SDK math boundary as shell054. */
static inline float dire_reaction_yaw_z(float x,float z,unsigned yaw) {
    float angle=(float)((0u-yaw)&0xffffu)*6.283185482025146484375f;
    angle=angle*0.0000152587890625f;
    float sine=sinf(angle),cosine=cosf(angle);
    float term=sine*x;
    return fmaf(cosine,z,-term);
}
static inline bool dire_reaction_query5(unsigned ee,const DireReactionScale *scale,
        unsigned yaw,DireReactionMatrix matrix,void *context,unsigned *result) {
    if(ee&4){*result=0;return true;}
    float a[16],b[16],root[16];
    if(!matrix(context,19,a) || !matrix(context,23,b))return dmcap_false(__FILE__,__func__,__LINE__);
    float product=scale->factor_a0*scale->factor_a4;
    if(fabsf(a[13]-b[13])>8.0f*product){*result=0;return true;}
    if(!matrix(context,-1,root))return dmcap_false(__FILE__,__func__,__LINE__);
    float ax=a[12]-root[12],az=a[14]-root[14];
    if(!matrix(context,-1,root))return dmcap_false(__FILE__,__func__,__LINE__);
    float bx=b[12]-root[12],bz=b[14]-root[14];
    float left=dire_reaction_yaw_z(ax,az,yaw);
    float right=dire_reaction_yaw_z(bx,bz,yaw);
    *result=!(fabsf(left-right)>100.0f*product);
    return true;
}
#endif
