/* PRIVATE FU capture geometry, type0 only. Bone21 is a caller-supplied,
 * event-time world matrix in original column-major format. The caller owns
 * world/auxiliary pose construction and the intervening visual update.
 * Prefix09B9AA10 and suffix09B96D94 remain separate operations: do not move
 * the suffix ahead of the visual update without auditing its writes.
 * Numeric contract: existing host-float32 VFPU oracle, not PSP hardware LUT.
 */
#include <stdint.h>
#ifndef YAMA_CAPTURE_EXTERNAL_MATH
#include "yama_fu_sweep_math.c"
#endif
#include "yama_fu_suction_endpoint.c"
typedef struct {float bone21[16];float incoming_local_w;} YamaCaptureGeometryInput;

static int ycg_finite(float v){return (ysm_bits(v)&0x7fffffffU)<0x7f800000U;}
/* Translation of the finite-input VFPU ratio/asin/quadrant construction.
 * The source does not use a library atan2 and adds .5 before truncating,
 * including negative angles. Preserve both behaviours. */
static float ycg_heading(float y,float x){
 const float pi=0x1.921fb6p+1f,half=0x1.921fb6p+0f;
 if(y==0.f)return x>=0.f?0.f:pi;
 float ratio=ysm_mul(y,ysm_div(1.f,x));
 float square=ysm_mul(ratio,ratio),unit;
 if(!ycg_finite(ratio))unit=y<0.f?-1.f:1.f;
 else if(!ycg_finite(square))return y<0.f?-half:half;
 else{
  float denominator=ysm_add(square,1.f);
  if(ysm_abs(ratio)<1.f)unit=ysm_asin(ysm_mul(ratio,ysm_div(1.f,ysm_sqrt(denominator))));
  else{
   float value=ysm_sub(1.f,ysm_mul(square,ysm_div(1.f,denominator)));
   if(value<0.f)value=0.f;if(value>1.f)value=1.f;
   unit=ysm_sub(1.f,ysm_asin(ysm_sqrt(value)));
  }
 }
 if(x<0.f)unit=ysm_sub(2.f,ysm_abs(unit));
 return ysm_mul(ysm_mul(ysm_abs(unit),y<0.f?-1.f:1.f),half);
}
/* Same host sin/cos contract as the already audited endpoint suffix.
 * Input is quarter-turns, including the original signed angle conversion. */
static int ycg_trig(void*ctx,const float*angle,float*out){
 (void)ctx;if(!ycg_finite(*angle)||*angle < -16.f||*angle > 16.f)return 0;
 double q=*angle;int quadrant=(int)(q+(q<0.?-.5:.5));
 double x=(q-quadrant)*1.57079632679489661923,z=x*x;
 double si=x*(1.+z*(-1./6.+z*(1./120.+z*(-1./5040.+z*(1./362880.+
  z*(-1./39916800.+z*(1./6227020800.+z*(-1./1307674368000.+z/355687428096000.))))))));
 double co=1.+z*(-1./2.+z*(1./24.+z*(-1./720.+z*(1./40320.+
  z*(-1./3628800.+z*(1./479001600.+z*(-1./87178291200.+z/20922789888000.)))))));
 switch(quadrant&3){
 case 0:out[0]=(float)si;out[1]=(float)co;break;
 case 1:out[0]=(float)co;out[1]=(float)-si;break;
 case 2:out[0]=(float)-si;out[1]=(float)-co;break;
 default:out[0]=(float)-co;out[1]=(float)si;break;
 }return 1;
}
__attribute__((visibility("default"))) int yama_capture_geometry_prefix(
 uint8_t*capture,const uint8_t*owner,const YamaCaptureGeometryInput*input){
 if(!capture||!owner||!input||((uintptr_t)capture&3)||((uintptr_t)owner&3)||
    ((uintptr_t)input&3)||capture[0xc]!=0x21||capture[0xd]||owner[0x1e8]!=58)return 0;
 const float*bone21=input->bone21;
 if(!ycg_finite(input->incoming_local_w))return 0;
 for(unsigned i=0;i<16;i++)if(!ycg_finite(bone21[i]))return 0;
 float scale=*(const float*)(owner+0x228);if(!ycg_finite(scale))return 0;
 float radians=ycg_heading(bone21[8],bone21[10]);
 float value=ysm_add(ysm_div(ysm_mul(65536.f,radians),0x1.921fb6p+2f),.5f);
 uint32_t yaw=*(const uint16_t*)(capture+0xe4)+((uint32_t)(int32_t)value&65535u);
 float origin[4],endpoint[3],sc[2],q=yc_angle((int32_t)yaw);
 if(!ycg_trig(0,&q,sc))return 0;
 for(unsigned k=0;k<3;k++){
  float v=ysm_add(0.f,ysm_mul(bone21[k],0.f));
  v=ysm_add(v,ysm_mul(bone21[4+k],-455.f));
  v=ysm_add(v,ysm_mul(bone21[8+k],740.f));
  origin[k]=ysm_add(bone21[12+k],v);
 }
 /* 09B9AAB8 reloads the translation vector, including its W. The vadd.t
  * at09B9AAC0 adds XYZ only; the temporary local W does not reach output. */
 origin[3]=bone21[15];
 float length=ysm_mul(700.f,scale);
 endpoint[0]=ysm_add(origin[0],ysm_add(ysm_mul(sc[1],0.f),ysm_mul(sc[0],length)));
 endpoint[1]=ysm_add(origin[1],0.f);
 endpoint[2]=ysm_add(origin[2],ysm_sub(ysm_mul(sc[1],length),ysm_mul(sc[0],0.f)));
 for(unsigned k=0;k<4;k++)*(float*)(capture+0x40+4*k)=origin[k];
 for(unsigned k=0;k<3;k++)*(float*)(capture+0x50+4*k)=endpoint[k];
 *(float*)(capture+0x5c)=origin[3];*(uint32_t*)(capture+0x94)=yaw;
 return 1;
}
__attribute__((visibility("default"))) int yama_capture_geometry_suffix(
 uint8_t*capture,const uint8_t*owner){
 return yama_capture_endpoint(capture,owner,ycg_trig,0);
}
