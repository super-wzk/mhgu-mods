/* FU selected-child translation: continuous root time, original key tangents.
 * Skeletal sampling deliberately remains integer-time in yama_m1_pose.c.
 * Immutable inline offsets avoid absolute-pointer relocations in the NSO.
 */
#include "yama_root72_data.h"
static float yama_root_sample(unsigned clip,float time,unsigned axis){
 unsigned off=yama_root72_ranges[clip][axis][0],count=yama_root72_ranges[clip][axis][1];
 if(!count)return yama_root72_default[axis];
 const float(*keys)[4]=yama_root72_keys+off;
 if(time<=keys[0][1])return keys[0][0]*(1.f/16.f);
 if(time>=keys[count-1][1])return keys[count-1][0]*(1.f/16.f);
 unsigned upper=1;while(upper<count-1&&keys[upper][1]<time)upper++;
 const float*lo=keys[upper-1],*hi=keys[upper];
 float span=hi[1]-lo[1];if(span<=0)return lo[0]*(1.f/16.f);
 float t=(time-lo[1])/span,t2=t*t,t3=t2*t;
 float value=lo[0]*(1.f-3.f*t2+2.f*t3)+hi[0]*(3.f*t2-2.f*t3)
   +lo[3]*(time-lo[1])*(1.f-t)*(1.f-t)+hi[2]*(time-lo[1])*(t2-t);
 return value*(1.f/16.f);
}
