/* JP96 full-burst presentation arguments,28755F4. Damage uses its own queue. */
#include "../build/weapon-gunlance/motion-development/water_gl_burst_presets.h"
typedef struct {unsigned selector;float position[3],rotation[3],scale[3];} WaterGlEmitter;
/* JP23701FC builds Ry*Rx*Rz from degrees converted by23723D4. */
static void water_gl_fx_quaternion(const float degrees[3],float q[4]) {
 float x=degrees[0]*(PI/360.f),y=degrees[1]*(PI/360.f),z=degrees[2]*(PI/360.f);
 float sx=sinf(x),cx=cosf(x),sy=sinf(y),cy=cosf(y),sz=sinf(z),cz=cosf(z);
 q[0]=sx*cy*cz+cx*sy*sz;q[1]=cx*sy*cz-sx*cy*sz;
 q[2]=cx*cy*sz-sx*sy*cz;q[3]=cx*cy*cz+sx*sy*sz;
}
static WaterGlEmitter water_gl_burst_entry_emitter(unsigned ammo) {
 float xy=ammo<=2?.7f:ammo<=4?1:1.2f;
 return (WaterGlEmitter){.selector=22,.position={35,70,240},.scale={xy,xy,1}};
}
static WaterGlEmitter water_gl_burst_emitter(unsigned shell,unsigned ammo,unsigned index,unsigned random) {
 const float *p=water_gl_burst_presets[index];
 float x=p[0],y=p[1],rx=p[3];
 if(index) {
  x+=(float)(random%30)-15;
  if(ammo>2) {
   float den=(float)(ammo-2),step=(float)(index-1);
   rx=fmaf(-50/den,step,10);y=fmaf(210/den,step,20);
  } else {rx=-40;x=-30;y=200;}
 }
 static const unsigned selectors[]={19,21,20};
 WaterGlEmitter e={.selector=selectors[shell%3],.rotation={rx,p[4],p[5]}};
 float v[3]={x,y,p[2]};
 for(unsigned k=0;k<3;k++){e.position[k]=v[k];e.scale[k]=1;}
 return e;
}
#ifndef WATER_GL_PULSE_RULE
#define WATER_GL_PULSE_RULE
/* JP102A94D0/9500, sampled by20D9480 through effect310.
 * These tables end with -1 (hold the final key), not the separate
 * looping sentinel handled at20D94B4. */
static float water_gl_fx_pulse(unsigned selector,float age) {
 float end=selector==4?30.f:20.f;
 float t=fminf(age,end);
 if(selector==4)return fmaf(1.f-.3f,t/30.f,.3f);
 if(t<=10)return fmaf(.8f-.3f,t/10.f,.3f);
 return fmaf(.3f-.8f,(t-10)/10.f,.8f);
}
#endif
