/* FU09B4FE40, common5/0 and5/1 exit. Private FU actor storage only.
 * movement_mode/quest bookkeeping/ground marker/positional service are external
 * services, returned here as events; the GU bridge does not fabricate damage.
 * The terminal5/2 request is returned, never applied to a GU action number. */
#include <stdint.h>
typedef struct {uint32_t first,ground,positional,terminal;} YamaBugExit;
__attribute__((visibility("default"))) void yama_bug_exit_tick(uint8_t*s,unsigned contact,YamaBugExit*out){
 *out=(YamaBugExit){0};
 unsigned phase=s[0x1d5];
 int32_t*t=(int32_t*)(s+0x414);
 if(!phase){
  out->first=1;s[0x1d5]=1;
  if(!(contact&255)){s[0x1d6]=60;*t=60;}
  else{s[0x1d6]=0;s[0x230]=0;*t=0;}
  if(!*(int16_t*)(s+0x4ae))out->ground=1;
 }else if(phase==1){
  s[0x575]=s[0x276]=2;
  if(s[0x1d6]){
   s[0x1d6]--;
   if(!s[0x1d6])out->positional=1;
  }else{
   if(*t>0)--*t;
   if(*t<=0){
    *(uint32_t*)(s+0x638)&=~0x8000u;s[0x230]=0;*t=150;
    s[0x1d5]++;s[0x3d0]=0;
   }else{
    float alpha=(float)*t/60.f;alpha=255.f*alpha;
    s[0x230]=(uint8_t)(uint32_t)alpha;
   }
  }
 }else if(phase==2){
  *t=(int32_t)((uint32_t)*t-1u);
  if(*t<=0)out->terminal=1;
 }
}
