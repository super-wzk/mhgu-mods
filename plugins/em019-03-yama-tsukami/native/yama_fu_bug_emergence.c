/* FU summoned insect 2/10: 09B4F470, height steering09B4E5C8,
 * movement09B4E3F0. Private FU actor storage; world floor/target height and
 * initial random word are caller inputs. The positional-effect request and
 * return-to-flight request are outputs, not GU action numbers. */
#include <stdint.h>
typedef struct {uint32_t positional,returned;} YamaBugEmergence;
static float ye_f(const uint8_t*s,unsigned o){return *(const float*)(s+o);}
static void ye_w(uint8_t*s,unsigned o,float f){*(float*)(s+o)=f;}
static void ye_rotation(uint32_t angle,float*ss,float*cc){
 float f=(float)(int32_t)angle;
 float radians=(((360.f*f)/65536.f)/360.f)*0x1.921fb6p+2f;
 float q=radians*0x1.45f306p-1f;
 int n=(int)((double)q+(q>=0.f?.5:-.5));
 double x=((double)q-n)*1.57079632679489661923,z=x*x;
 double si=x*(1.+z*(-1./6.+z*(1./120.+z*(-1./5040.+z*(1./362880.+z*(-1./39916800.+z*(1./6227020800.+z*(-1./1307674368000.+z/355687428096000.))))))));
 double co=1.+z*(-1./2.+z*(1./24.+z*(-1./720.+z*(1./40320.+z*(-1./3628800.+z*(1./479001600.+z*(-1./87178291200.+z/20922789888000.)))))));
 switch(n&3){case 0:*ss=si;*cc=co;break;case 1:*ss=co;*cc=-si;break;case 2:*ss=-si;*cc=-co;break;default:*ss=-co;*cc=si;}
}
static void ye_clear(uint8_t*s){for(unsigned o=0x240;o<0x260;o+=4)*(uint32_t*)(s+o)=0;}
static void ye_height(uint8_t*s){
 /* Original table09BF5608, type0 or type2 when ground marker==1. */
 unsigned k=*(int16_t*)(s+0x4ae)==1?2:0;
 float accel=k?2.4f:.59f,limit=k?5.2f:2.35f;
 float y=ye_f(s,0x204),target=ye_f(s,0x5d4),v=ye_f(s,0x244);
 if(y<target+20.f)ye_w(s,0x254,accel);
 else if(y>target+60.f)ye_w(s,0x254,-accel);
 else{ye_w(s,0x254,0.f);v=v*.8f;}
 if(v>limit)v=limit;if(v< -limit)v=-limit;ye_w(s,0x244,v);
}
__attribute__((visibility("default"))) void yama_bug_emergence_tick(uint8_t*s,YamaBugEmergence*q){
 *q=(YamaBugEmergence){0};unsigned step=s[0x1d5];
 if(!step){
  s[0x523]=1;s[0x280]=2;s[0x1d5]=1;ye_w(s,0x7a4,0.f);
  uint32_t rng=*(uint16_t*)(s+0x322),timer=15+3*(rng&3);
  *(uint32_t*)(s+0x414)=timer;*(uint16_t*)(s+0x7ce)=timer;
  *(uint32_t*)(s+0x1f0)+=(rng&0xf00)+0x600;
  *(uint32_t*)(s+0x1f4)+=((rng>>4)&0xf00)-0x780;
  ye_clear(s);float velocity=50.f+7.f*((rng>>2)&3),si,co;
  ye_rotation(*(uint32_t*)(s+0x1f0),&si,&co);
  ye_w(s,0x244,-velocity*si);ye_w(s,0x248,velocity*co);
  *(uint16_t*)(s+0x2ba)=5;q->positional=1;
 }else if(step==1){
  ye_height(s);*(uint16_t*)(s+0x2ba)=5;s[0x7ca]=1;
  int32_t duration=*(int16_t*)(s+0x7ce),left=*(int32_t*)(s+0x414);
  float size=(ye_f(s,0x7ac)*(float)(duration-left))/(float)duration;
  for(unsigned o=0x220;o<=0x228;o+=4)ye_w(s,o,size);
  *(int32_t*)(s+0x414)=--left;
  if(left<=0){
   s[0x1d5]++;
   for(unsigned k=0;k<4;k++)ye_w(s,0x250+4*k,ye_f(s,0x240+4*k)*-.025f);
   for(unsigned o=0x220;o<=0x228;o+=4)ye_w(s,o,ye_f(s,0x7ac));
   ye_w(s,0x7a4,1.f);
  }
 }else if(step==2){
  s[0x7ca]=1;
  if(ye_f(s,0x248)-ye_f(s,0x258)<=0.f){
   s[0x1d5]++;ye_clear(s);s[0x523]=0;s[0x7cb]=0;s[0x4b5]=1;s[0x280]=2;
   q->returned=1;return;
  }
 }
 float v[3];for(unsigned k=0;k<3;k++){v[k]=ye_f(s,0x240+4*k)+ye_f(s,0x250+4*k);ye_w(s,0x240+4*k,v[k]);}
 float si,co;ye_rotation(*(uint32_t*)(s+0x1f4),&si,&co);
 ye_w(s,0x200,ye_f(s,0x200)+(co*v[0]+si*v[2]));
 ye_w(s,0x204,ye_f(s,0x204)+v[1]);
 ye_w(s,0x208,ye_f(s,0x208)+(-si*v[0]+co*v[2]));
 if(ye_f(s,0x204)<ye_f(s,0x2cc))ye_w(s,0x204,ye_f(s,0x2cc));
}
