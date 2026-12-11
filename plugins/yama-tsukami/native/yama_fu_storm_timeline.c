/* Private FU object projection: emission cadence, fade, scale/color.
 * 09D264D8 control +08852114/088522CC curves. Does not reproduce random
 * emitter transforms, bone attachment, draw matrices or native GU lifetime.
 * Tick once per source object update, not once per render frame. */
#include <stdint.h>
typedef struct {uint32_t emit_mask,retire;float scale[3];uint32_t color;} YamaStormFrame;
static void ys_curve(unsigned t,float*out){
 static const float key[4][4]={{0.f,.2f,.2f,.6f},{5.f,1.6f,1.6f,.9f},
 {15.f,1.4f,1.4f,1.4f},{20.f,1.6f,1.6f,.9f}};
 unsigned i=0;while(i<3&&t>(unsigned)key[i+1][0])i++;
 if(i==3){for(unsigned k=0;k<3;k++)out[k]=key[3][k+1];return;}
 float a=((float)t-key[i][0])/(key[i+1][0]-key[i][0]);
 for(unsigned k=0;k<3;k++)out[k]=key[i][k+1]+a*(key[i+1][k+1]-key[i][k+1]);
}
static uint32_t ys_color(unsigned t){
 static const unsigned times[5]={0,5,15,20,30};static const int alpha[5]={16,144,176,128,0};
 unsigned i=0;while(i<4&&t>times[i+1])i++;
 if(i==4)return 0xb0b0b0u;
 float a=(float)(t-times[i])/(float)(times[i+1]-times[i]);
 int value=alpha[i]+(int)(a*(float)(alpha[i+1]-alpha[i]));
 return 0xb0b0b0u|((uint32_t)(value&255)<<24);
}
__attribute__((visibility("default"))) void yama_storm_tick(uint8_t*s,unsigned owner_animation,YamaStormFrame*q){
 *q=(YamaStormFrame){0};uint16_t*curve=(uint16_t*)(s+0x64);int16_t age=*(int16_t*)(s+0x38);
 if(s[0x60]==0){
  if(*(uint16_t*)(s+0x62)!=(uint16_t)owner_animation)s[0x60]=1;
  else{
   if(age%5==0)q->emit_mask|=1; /* mesh2, lifetime15 */
   if(((int)age-3)%5==0)q->emit_mask|=2; /* mesh2, lifetime13 */
   if(*curve>=20)*curve=5;
  }
 }else if(s[0x60]==1&&*curve>=30){
  *(uint32_t*)(s+0x48)&=~0x10u;q->retire=1;return;
 }
 ys_curve(*curve,q->scale);q->color=ys_color(*curve);
 for(unsigned k=0;k<3;k++)*(float*)(s+0x70+4*k)=q->scale[k];
 *(uint32_t*)(s+0x68)=q->color;
 *(uint16_t*)(s+0x38)=(uint16_t)((uint16_t)age+1);*curve=(uint16_t)(*curve+1);
}
