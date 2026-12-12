/* PRIVATE FU-layout endpoint suffix09B96D94..09B96E9C, type0 only.
 * Called AFTER prefix geometry and the intervening source update.
 * Input50 is already the temporary endpoint; do not replace it by bone origin.
 * Two source angle conversions and rotations, final write40=50+vector.
 * Trigonometry is an explicit synchronous boundary, not claimed PSP-exact.
 * No bone transform, heading derivation, visual suffix, GU hit or installation.
 */
#include <stdint.h>
typedef int (*YamaCaptureTrig)(void*,const float*,float*);
static float yc_angle(int32_t angle){
 float v=(float)angle;
 v=360.f*v;v=v/65536.f;v=v/360.f;
 v=v*0x1.921fb6p+2f;
 return v*0x1.45f306p-1f;
}
__attribute__((visibility("default"))) int yama_capture_endpoint(
 uint8_t *capture,const uint8_t *owner,YamaCaptureTrig trig,void *context){
 if(!capture||!owner||!trig||((uintptr_t)capture&3)||((uintptr_t)owner&3)||
    capture[0xc]!=0x21||capture[0xd]!=0||owner[0x1e8]!=58)return 0;
 float length=1900.f*(*(const float*)(owner+0x228));
 float p=yc_angle(*(const int32_t*)(capture+0x90)),sc[2];
 if(!trig(context,&p,sc))return 0;
 float y=sc[1]*0.f-sc[0]*length;
 float z=sc[0]*0.f+sc[1]*length;
 float a=yc_angle(*(const int32_t*)(capture+0x94));
 if(!trig(context,&a,sc))return 0;
 float x=sc[1]*0.f+sc[0]*z;
 z=sc[1]*z-sc[0]*0.f;
 *(float*)(capture+0x40)=*(const float*)(capture+0x50)+x;
 *(float*)(capture+0x44)=*(const float*)(capture+0x54)+y;
 *(float*)(capture+0x48)=*(const float*)(capture+0x58)+z;
 *(uint32_t*)(capture+0x4c)=*(const uint32_t*)(capture+0x5c);
 return 1;
}
