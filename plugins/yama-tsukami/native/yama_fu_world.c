/* FU species58 post-ground-query suffix 09ac684c..09ac6998.
 * Private aligned FU scratch ONLY. The query provider must use the current
 * position and original scene mapping. This does not implement wall sweeps.
 */
#include <stdint.h>
typedef struct {
 float position[3],ground,secondary;
 uint32_t surface,flags;
 int32_t result;
 uint32_t hunter_scene;
} YamaGroundResult;
static uint32_t yw_u32(const uint8_t*s,int o){return *(const uint32_t*)(s+o);}
static void yw_w32(uint8_t*s,int o,uint32_t v){*(uint32_t*)(s+o)=v;}
__attribute__((visibility("default"))) int yama_world_after_ground(uint8_t*s,const YamaGroundResult*q){
 if(!s||!q||((uintptr_t)s&3)||s[0x1e8]!=58||s[0x1e9]!=1||q->hunter_scene>65535)return 0;
 for(int i=0;i<3;i++)if(yw_u32(s,0x200+4*i)!=((const uint32_t*)q->position)[i])return 0;
 unsigned same=*(uint16_t*)(s+0x29a)==q->hunter_scene;
 if((same&&(q->result!=0&&q->result!=1))||(!same&&q->result!=-1)||(q->flags&~0x60u))return 0;
 if(!__builtin_isfinite(q->ground)||!__builtin_isfinite(q->secondary))return 0;
 *(float*)(s+0x2cc)=q->ground;*(float*)(s+0x2a0)=q->secondary;
 yw_w32(s,0x290,q->surface);yw_w32(s,0x410,(yw_u32(s,0x410)&~0x60u)|q->flags);
 int timer=(int8_t)s[0x575];
 if(!timer)s[0x276]=s[0x280]==4;
 else {timer=(int8_t)(uint8_t)(timer-1);s[0x575]=timer>0?timer:0;}
 if(s[0x280]!=2&&s[0x280]!=4){
  if(q->flags&0x40)yw_w32(s,0x2cc,yw_u32(s,0x2a0));
  if(s[0x6db]||same){yw_w32(s,0x204,yw_u32(s,0x2cc));yw_w32(s,0x1f0,0);yw_w32(s,0x1f8,0);}
 }
 /* Original09acd5b0 is a no-op for58 (only species9/23 branch). */
 return 1;
}
