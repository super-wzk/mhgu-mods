/* Species58 body-sweep boundary, translated from09c417e0..09c41ad4.
 * Private FU scratch only. Actual triangle traversal/response is supplied by
 * a query provider; this file does not claim to implement that algorithm.
 */
#include <stdint.h>
typedef struct {
 float previous[4],current[4],scale[4],previous_center[4],current_center[4],radius;
 uint32_t mask,enabled,hunter_scene,game_flags,flags410,scene,mode,selector,yaw;
} YamaSweepQuery;
typedef struct {float position[4];uint32_t directions,contact;} YamaSweepResult;
static uint32_t ys_u(const uint8_t*s,int o){return *(const uint32_t*)(s+o);}
static float ys_f(const uint8_t*s,int o){return *(const float*)(s+o);}
__attribute__((visibility("default"))) int yama_sweep_previous(uint8_t*s){
 if(!s||((uintptr_t)s&3)||s[0x1e8]!=58||s[0x1e9]!=1)return 0;
 /*09ac5d50..74: before local control/animation, except638&80. */
 if(!(ys_u(s,0x638)&0x80))for(int i=0;i<4;i++)*(uint32_t*)(s+0x210+4*i)=ys_u(s,0x200+4*i);
 return 1;
}
__attribute__((visibility("default"))) int yama_sweep_prepare(const uint8_t*s,unsigned scene,unsigned game_flags,YamaSweepQuery*q){
 if(!s||!q||((uintptr_t)s&3)||s[0x1e8]!=58||s[0x1e9]!=1||scene>65535)return 0;
 YamaSweepQuery v={0};v.scene=*(const uint16_t*)(s+0x29a);v.mode=s[0x280];v.flags410=ys_u(s,0x410);
 v.selector=*(const uint16_t*)(s+0x274);v.hunter_scene=scene;v.game_flags=game_flags;v.yaw=ys_u(s,0x1f4);
 v.enabled=(v.flags410&1)&&v.scene==scene;
 for(int i=0;i<4;i++){
  v.current[i]=ys_f(s,0x200+4*i);v.previous[i]=ys_f(s,0x210+4*i);v.scale[i]=ys_f(s,0x220+4*i);
  if(v.selector>=60&&v.selector<201)v.scale[i]=i==3?0:ys_f(s,0x270);
  if(!__builtin_isfinite(v.current[i])||!__builtin_isfinite(v.previous[i])||!__builtin_isfinite(v.scale[i]))return 0;
  float offset=(i==1?1700.0f:0.0f)*v.scale[i];
  v.previous_center[i]=offset+v.previous[i];v.current_center[i]=offset+v.current[i];
 }
 if(v.scale[0]<=0||v.scale[1]<=0||v.scale[2]<=0)return 0;
 v.radius=1000.0f*v.scale[0];v.mask=*(const uint16_t*)(s+0x27c);
 if(v.mode==2)v.mask|=0x200;
 if(game_flags&2)v.mask|=0x4000;
 *q=v;return 1;
}
__attribute__((visibility("default"))) int yama_sweep_apply(uint8_t*s,const YamaSweepQuery*q,const YamaSweepResult*r){
 if(!q)return 0;
 YamaSweepQuery current;
 if(!yama_sweep_prepare(s,q->hunter_scene,q->game_flags,&current))return 0;
 for(unsigned i=0;i<sizeof(current)/4;i++)if(((uint32_t*)&current)[i]!=((const uint32_t*)q)[i])return 0;
 if(!q->enabled){*(uint32_t*)(s+0x278)=0;return 1;}
 if(!r||r->contact>1)return 0;
 for(int i=0;i<4;i++)if(!__builtin_isfinite(r->position[i]))return 0;
 for(int i=0;i<4;i++)*(float*)(s+0x200+4*i)=r->position[i];
 *(uint32_t*)(s+0x278)=r->directions;s[0x27e]=(uint8_t)r->contact;
 return 1;
}
