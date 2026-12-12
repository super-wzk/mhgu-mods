/* Bone2 input for the current live source profile: entity scale=(1,1,1),
 * pitch=roll=0, source-space position and raw yaw. Bone TRS is the composed
 * source hierarchy (Pose.world), not GU cached pose from the preceding render.
 * Supports the audited profile only; other entity transforms require extending
 * the caller contract. Bone cumulative scale remains present, exactly once.
 */
#ifndef YAMA_STORM_BONE_EXTERNAL_MATH
#include "yama_fu_storm_presentation.c"
#endif
__attribute__((visibility("default"))) int yama_storm_bone_world(
 const float*bone,const float*position,uint32_t yaw,float*out){
 if(!bone||!position||!out)return 0;
 for(unsigned k=0;k<18;k++){
  union{float f;uint32_t u;}v={k<15?bone[k]:position[k-15]};
  if((v.u&0x7f800000u)==0x7f800000u)return 0;
 }
 /* 088655F8 converts masked integer angles using float32 pi/32768;
  * 08865530 performs radians -> quarter-turn units before VFPU sin/cos.
  * This is distinct from the storm body's degrees-based yaw conversion. */
 float angle=ysp_mul((float)(yaw&65535u),ysp_bits(0x38c90fdb));
 float units=ysp_units(angle),s=ysp_sin_units(units),c=ysp_cos_units(units);
 float root[9]={c,0.f,-s,0.f,1.f,0.f,s,0.f,c};
 for(unsigned j=0;j<3;j++){
  for(unsigned k=0;k<3;k++){
   float v=0.f;
   for(unsigned n=0;n<3;n++)v=ysp_add(v,ysp_mul(root[n*3+k],ysp_mul(bone[n*3+j],bone[12+j])));
   out[j*4+k]=v;
  }
  out[j*4+3]=0.f;
 }
 for(unsigned k=0;k<3;k++){
  float v=0.f;for(unsigned n=0;n<3;n++)v=ysp_add(v,ysp_mul(root[n*3+k],bone[9+n]));
  out[12+k]=ysp_add(v,position[k]);
 }
 out[15]=1.f;return 1;
}
