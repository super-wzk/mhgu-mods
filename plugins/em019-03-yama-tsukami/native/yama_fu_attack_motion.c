/* FU09D1A300/418/548/630 and09D1D3E0 scalar movement profiles.
 * The original09AC8EE0 transform is a mandatory synchronous service. Profile
 * delta is independent of model scale, unlike animation root displacement.
 * Private0x800-byte actor only. Numeric domain: finite source data and speed
 * whose truncation fits int32; profile/curve indices checked before writes.
 */
#include <stdint.h>
#include "yama_attack_motion_data.h"
typedef struct {void*context;int(*move)(void*,uint8_t*,const uint32_t[3]);} YamaProfileIO;
static float ym_f(const uint8_t*f,unsigned o){return *(const float*)(f+o);}
static void ym_wf(uint8_t*f,unsigned o,float v){*(float*)(f+o)=v;}
static uint32_t ym_u(const uint8_t*f,unsigned o){return *(const uint32_t*)(f+o);}
__attribute__((visibility("default"))) int yama_profile_begin(uint8_t*f,unsigned index){
 if(!f||((uintptr_t)f&3)||index>=13)return 0;
 f[0x7d0]=f[0x7d1]=f[0x7d2]=0;f[0x7cf]=(uint8_t)index;
 f[index==4||index==5?0x7d2:0x7d1]=1;*(uint16_t*)(f+0x7cc)=0;
 for(unsigned o=0x240;o<0x260;o+=4)*(uint32_t*)(f+o)=0;return 1;
}
static unsigned ym_vertical(uint8_t*f,unsigned index){
 const float(*p)[2]=ymp_y_length[index]?ymp_y[index]:0;int frame=*(int16_t*)(f+0x7cc);
 if(!p||frame==0||frame==1)return 0;
 for(unsigned k=1;k<ymp_y_length[index];k++){
  float t=p[k][0];if((float)frame>t&&t>0.f)continue;
  if(t==0.f){float v=ym_f(f,0x244);if(v>-50.f)ym_wf(f,0x244,v-1.f);return 2;}
  if(t<0.f){*(uint16_t*)(f+0x7cc)=0;ym_wf(f,0x244,0.f);return 2;}
  float duration=(t-p[k-1][0])/ym_f(f,0x94);
  ym_wf(f,0x244,(p[k][1]-p[k-1][1])/duration);return 0;
 }return 0;
}
static unsigned ym_horizontal(uint8_t*f,unsigned index){
 const float(*p)[2]=ymp_z_length[index]?ymp_z[index]:0;int frame=*(int16_t*)(f+0x7cc);
 if(!p||frame==0||frame==1)return 0;
 for(unsigned k=1;k<ymp_z_length[index];k++){
  float t=p[k][0];if((float)frame>t&&t!=0.f)continue;
  if(t==0.f)return 4;
  float duration=(t-p[k-1][0])/ym_f(f,0x94);
  ym_wf(f,0x248,(p[k][1]-p[k-1][1])/duration);return 0;
 }return 0;
}
__attribute__((visibility("default"))) int yama_profile_tick(uint8_t*f,const YamaProfileIO*io,unsigned*flags){
 if(!f||((uintptr_t)f&3)||f[0x7cf]>=13||!flags)return 0;
 if(f[0x280]==2&&(!io||!io->move))return 0;
 unsigned result=0,index=f[0x7cf];
 /*09D1A410 (x flag) is an original no-op returning0. */
 if(f[0x7d1])result|=ym_vertical(f,index);
 if(f[0x7d2])result|=ym_horizontal(f,index);
 *(uint16_t*)(f+0x7cc)=(uint16_t)((uint32_t)(int32_t)*(int16_t*)(f+0x7cc)+(uint32_t)(int32_t)ym_f(f,0x94));
 if(f[0x280]==2){
  *(uint32_t*)(f+0x7a0)=0;*(uint32_t*)(f+0x7a4)=ym_u(f,0x1f4);*(uint32_t*)(f+0x7a8)=0;
  if(!io->move(io->context,f,(const uint32_t*)(f+0x7a0)))return 0;
 }
 *flags=result;return 1;
}
__attribute__((visibility("default"))) int yama_rotation_curve(uint8_t*f,unsigned index,unsigned*flags){
 if(!f||((uintptr_t)f&3)||index>1||!flags)return 0;
 int frame=*(int16_t*)(f+0x7cc),delta=0;unsigned result=0;
 const int32_t(*p)[2]=ymp_rotation[index];
 if(frame!=0&&frame!=1){
  for(unsigned k=1;k<ymp_rotation_length[index];k++){
   int t=p[k][0];if(t<frame&&t>0)continue;
   if(!t){result=2;break;}
   if(t<0){*(uint16_t*)(f+0x7cc)=0;result=2;break;}
   float duration=(float)(t-p[k-1][0])/ym_f(f,0x94);
   delta=(int32_t)((float)(p[k][1]-p[k-1][1])/duration);break;
  }
 }
 float v=(65536.f*(float)delta)/360.f;v=.5f+v;
 *(uint32_t*)(f+0x1f4)=ym_u(f,0x1f4)+((uint32_t)(int32_t)v&65535u);
 *flags=result;return 1;
}
