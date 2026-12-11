/* FU 09D264D8 update placement, 09D26000 draw matrix, emitter arguments.
 * Presentation only; no GU pointers, allocation, damage or render scheduling.
 * Bone2 and RNG are supplied services. Matrix is column-major float4x4.
 * Float32 steps follow scalar/VFPU source; trig uses host-double approximation,
 * matching the existing oracle contract, NOT PSP hardware LUT equivalence.
 */
#include <stdint.h>
typedef struct {float position[4],matrix[16];} YamaStormPresentation;
typedef struct {float rotation[4],spin[4],scale[4];uint32_t curves[3];} YamaStormEmission;
static float ysp_mul(float a,float b){volatile float v=a*b;return v;}
static float ysp_add(float a,float b){volatile float v=a+b;return v;}
static float ysp_div(float a,float b){volatile float v=a/b;return v;}
static float ysp_bits(uint32_t u){union{uint32_t u;float f;}v={u};return v.f;}
/* Reduced sine Taylor through x^25: omitted term <=(pi/2)^27/27!<2e-23.
 * Conversion/roundoff are checked separately against the executable oracle. */
static float ysp_sin_units(float units){
 double q=(double)units;int whole=(int)(q/4.0);q-=4.0*whole;
 if(q>2.)q-=4.;if(q< -2.)q+=4.;
 if(q>1.)q=2.-q;else if(q< -1.)q=-2.-q;
 double x=q*1.57079632679489661923,t=x,sum=x,xx=x*x;
 for(unsigned k=1;k<=12;k++){t*= -xx/((2.*k)*(2.*k+1.));sum+=t;}
 return (float)sum;
}
static float ysp_cos_units(float units){
 /* Keep the +1 in double: float addition here loses small heading changes. */
 double q=(double)units;int whole=(int)(q/4.0);q-=4.0*whole;
 double x=q*1.57079632679489661923;
 if(x>3.14159265358979323846)x-=6.28318530717958647692;
 if(x< -3.14159265358979323846)x+=6.28318530717958647692;
 double t=1.,sum=1.,xx=x*x;
 for(unsigned k=1;k<=16;k++){t*= -xx/((2.*k-1.)*(2.*k));sum+=t;}
 return (float)sum;
}
static float ysp_units(float radians){return ysp_mul(radians,ysp_bits(0x3f22f983));}
static float ysp_yaw_radians(int32_t yaw){
 float degrees=ysp_div(ysp_mul(360.f,(float)yaw),65536.f);
 return ysp_mul(ysp_bits(0x40c90fdb),ysp_div(degrees,360.f));
}
__attribute__((visibility("default"))) void yama_storm_emission(unsigned life,uint32_t random_u,float random_f,YamaStormEmission*q){
 *q=(YamaStormEmission){0};
 float degrees=ysp_div(ysp_mul(360.f,(float)random_u),65536.f);
 q->rotation[2]=ysp_mul(ysp_bits(0x40c90fdb),ysp_div(degrees,360.f));
 float rate=ysp_bits(0x3c0efa36);
 q->spin[2]=ysp_add(rate,ysp_mul(rate,random_f));
 q->scale[0]=q->scale[1]=q->scale[2]=1.f;
 if(life==15){q->curves[0]=0x09d2a868;q->curves[1]=0x09d2a8a0;q->curves[2]=0x09d2a8d8;}
 else if(life==13){q->curves[0]=0x09d2a900;q->curves[1]=0x09d2a938;q->curves[2]=0x09d2a970;}
}
__attribute__((visibility("default"))) void yama_storm_presentation(int32_t yaw,unsigned draw_curve,const float*bone2,const float*scale,YamaStormPresentation*q){
 *q=(YamaStormPresentation){0};
 float units=ysp_units(ysp_yaw_radians(yaw));
 float sy=ysp_sin_units(units),cy=ysp_cos_units(units);
 q->position[0]=ysp_add(bone2[0],ysp_mul(850.f,sy));
 q->position[1]=ysp_add(bone2[1],-150.f);
 q->position[2]=ysp_add(bone2[2],ysp_mul(850.f,cy));q->position[3]=bone2[3];
 float spin=ysp_units(ysp_mul((float)(uint16_t)draw_curve,ysp_bits(0x3fc90fdb)));
 float sz=ysp_sin_units(spin),cz=ysp_cos_units(spin);
 /* Execute the two ordered products. Combining Euler angles or scaling after
  * rotation changes the original anisotropic transform. */
 float a[9]={cy,0.f,-sy,0.f,1.f,0.f,sy,0.f,cy};
 float b[9]={cz,sz,0.f,-sz,cz,0.f,0.f,0.f,1.f},v[9];
 for(unsigned j=0;j<3;j++)for(unsigned k=0;k<3;k++)v[j*3+k]=ysp_mul(a[j*3+k],scale[k]);
 for(unsigned j=0;j<3;j++)for(unsigned k=0;k<3;k++){
  float acc=0.f;for(unsigned n=0;n<3;n++)acc=ysp_add(acc,ysp_mul(b[j*3+n],v[n*3+k]));
  q->matrix[j*4+k]=acc;
 }
 for(unsigned k=0;k<3;k++)q->matrix[12+k]=q->position[k];q->matrix[15]=1.f;
}
