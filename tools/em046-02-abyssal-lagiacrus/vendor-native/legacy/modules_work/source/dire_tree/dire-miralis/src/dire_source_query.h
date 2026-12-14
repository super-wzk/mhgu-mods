/* Source2598024 query0/1/2. Other queries require state/target producers.
 * Original scalar single-precision order, including source3129D5C's length
 * approximation, is retained for tie and near-bisector behavior. */
#ifndef DIRE_SOURCE_QUERY_H
#define DIRE_SOURCE_QUERY_H
#include <math.h>
#include <stdint.h>
#include <string.h>
#include "dire_points.h"

static inline float dire_source_length(float squared) {
    if(squared<=0)return 0;
    uint32_t bits;memcpy(&bits,&squared,4);
    bits=(bits>>1)+0x1fbb4eaf;
    float guess;memcpy(&guess,&bits,4);
    float quotient=squared/guess;
    float sum=guess+quotient;
    float correction=squared/sum;
    return fmaf(sum,0.25f,correction);
}
static inline float dire_point_distance(unsigned area,unsigned index,const float xyz[3]) {
    static const float zero[4]={0};
    const float *p=area==1?dire_points[index]:zero;
    float x=xyz[0]-p[0],y=xyz[1]-p[1],z=xyz[2]-p[2];
    float yy=y*y,xy=fmaf(x,x,yy),squared=fmaf(z,z,xy);
    return dire_source_length(squared);
}
static inline unsigned dire_source_query(unsigned query,unsigned ee,unsigned area,const float xyz[3]) {
    if(query==0)return (ee>>2)&1;
    if(query==1) {
        float first=dire_point_distance(area,1,xyz),second=dire_point_distance(area,3,xyz);
        return first<=second?1:3;
    }
    if(query==2) {
        float first=dire_point_distance(area,6,xyz),second=dire_point_distance(area,8,xyz);
        return first>second?8:6;
    }
    return 0; /* Original default only; queries3..6 are not implemented here. */
}
#endif
