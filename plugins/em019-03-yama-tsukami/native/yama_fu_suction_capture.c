/* PRIVATE FU-layout capture object, never a GU actor.
 * Type0 prefix09b949f0..09b94d30, stopping before the eight visual records.
 * Generic type0 lifetime table is1000, a sentinel for refreshing life99;
 * it is NOT a1000-update expiration. Keep the signed saved-animation compare.
 * Geometry09b9aa10 and close-member09c0ad00 are synchronous service boundaries.
 * A caller must not submit a GU hit until geometry and native defense are wired.
 */
#include <stdint.h>
typedef struct {
 uint32_t supported,event,unhandled,fault;
 void *context;
 void (*dispatch)(void*,uint8_t*,const uint8_t*,unsigned);
} YamaCaptureOutput;
enum {YAMA_CAPTURE_GEOMETRY=1,YAMA_CAPTURE_CLOSE=2};
__attribute__((visibility("default"))) int yama_capture_prefix(
 uint8_t *capture,const uint8_t *owner,YamaCaptureOutput *out){
 if(!out)return 0;
 void *ctx=out->context;
 void(*dispatch)(void*,uint8_t*,const uint8_t*,unsigned)=out->dispatch;
 *out=(YamaCaptureOutput){0};out->context=ctx;out->dispatch=dispatch;
 if(!capture||!owner||((uintptr_t)capture&3)||((uintptr_t)owner&3)||
    capture[0xc]!=0x21||capture[0xd]!=0||owner[0x1e8]!=58)return 0;
 out->supported=1;
 uint16_t *counter=(uint16_t*)(capture+0xc2);
 *counter=(uint16_t)(*counter+1u);
 capture[0x1d]=99;
 if(!(*(const uint32_t*)(owner+4)&1u)||owner[0x1d4]==3||
    (int16_t)*(const uint16_t*)(capture+0xe0)!=(int32_t)*(const uint16_t*)(owner+0x324)){
  capture[0x14]=0;capture[0x1d]=0;out->event=YAMA_CAPTURE_CLOSE;
 }else out->event=YAMA_CAPTURE_GEOMETRY;
 if(dispatch)dispatch(ctx,capture,owner,out->event);
 else out->unhandled=1u<<out->event;
 if(out->fault)return 0;
 if(out->event==YAMA_CAPTURE_GEOMETRY){
  *(uint16_t*)(capture+0x66)=(uint16_t)*(const uint32_t*)(capture+0x94);
  return 1;
 }
 return 2;
}
