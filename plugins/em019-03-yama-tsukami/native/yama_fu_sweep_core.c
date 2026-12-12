/* Original FU body-sweep CFG, statically translated to ARM. This runs only
 * on private FU scratch; no emulated address is a native pointer. */
#include "yama_fu_sweep_math.c"
#include "yama_fu_sweep_data.h"
#define YSC_ACTOR 0x09000000u
#define YSC_STACK 0x0901f000u
#define YSC_STOP 0x0901fff0u
#define YSC_WORLD 0x09200000u
typedef struct {
 YamaSweepVM v;
 uint32_t steps,pc,bad_address;
 uint8_t actor[0x800],world[0x1000],stack[0x1100];
} YamaSweepCore;
static void ysc_copy(uint8_t*d,const uint8_t*s,unsigned n){for(unsigned i=0;i<n;i++)d[i]=s[i];}
static uint8_t*ysc_mutable(YamaSweepCore*m,uint32_t a,unsigned n){
 if(a-YSC_ACTOR<=sizeof(m->actor)-n)return m->actor+(a-YSC_ACTOR);
 if(a-YSC_WORLD<=sizeof(m->world)-n)return m->world+(a-YSC_WORLD);
 if(a-(YSC_STACK-0x1000)<=sizeof(m->stack)-n)return m->stack+(a-(YSC_STACK-0x1000));
 return 0;
}
static uint32_t ysc_load(YamaSweepCore*m,uint32_t a,unsigned n){
 const uint8_t*p=ysc_mutable(m,a,n);uint32_t x=0;
 if(!p&&a-0x09300000u<=sizeof(ysc_geometry)-n)p=ysc_geometry+(a-0x09300000u);
 if(!p&&a-0x09d63420u<=sizeof(ysc_stage)-n)p=ysc_stage+(a-0x09d63420u);
 if(!p&&a-0x09cd38f0u<=sizeof(ysc_constants)-n)p=ysc_constants+(a-0x09cd38f0u);
 if(!p&&n==4){
  if(a==0x09a4f1a0u)return 0x09201000u;
  if(a==0x09201000u)return 0x09201100u;
  if(a==0x09201100u)return 0x09201200u;
  if(a==0x09201228u)return 0x09d63220u;
 }
 if(!p){m->v.fault=100;m->bad_address=a;return 0;}
 for(unsigned i=0;i<n;i++)x|=(uint32_t)p[i]<<(8*i);return x;
}
static void ysc_store(YamaSweepCore*m,uint32_t a,uint32_t x,unsigned n){
 uint8_t*p=ysc_mutable(m,a,n);
 if(!p){m->v.fault=101;m->bad_address=a;return;}
 for(unsigned i=0;i<n;i++)p[i]=(uint8_t)(x>>(8*i));
}
static uint32_t ysc_trunc(float f){
 if(!(f>=-2147483648.f&&f<2147483648.f))return 0x80000000u;
 return (uint32_t)(int32_t)f;
}
static void ysc_vector_memory(YamaSweepCore*m,uint32_t a,unsigned reg,unsigned n,unsigned write){
 unsigned base=reg&28,col=reg&3,start=n==3?((reg>>6)&1):((reg>>5)&2);
 for(unsigned j=0;j<n;j++){
  unsigned i=n==1?reg:((reg&32)?base+((start+j)&3)+col*32:base+col+((start+j)&3)*32);
  if(write)ysc_store(m,a+4*j,ysm_bits(m->v.v[i]),4);
  else m->v.v[i]=ysm_float(ysc_load(m,a+4*j,4));
 }
}
static int ysc_execute(YamaSweepCore*m,float radius){
 uint32_t r[32]={0},f[32]={0},fc[8]={0},lo=0,hi=0,target=0;int taken=0;
 r[4]=YSC_WORLD;r[5]=YSC_STACK+0x20;r[6]=YSC_STACK+0x30;r[7]=ysc_load(m,YSC_STACK+0x40,4);
 r[8]=YSC_ACTOR;r[29]=YSC_STACK;r[31]=YSC_STOP;f[12]=ysm_bits(radius);
 goto L9c392c8;
#include "yama_fu_sweep_generated.h"
}
/* Module-local diagnostics use PC-relative addressing. Exported ELF data
 * would require a relocated GOT, which this injected NSO does not provide.
 * The offline checker reads the local symbol; persistent ABI is unchanged. */
static volatile uint32_t yama_sweep_core_diagnostic[5];
__attribute__((visibility("default"))) int yama_sweep_native_query(const YamaSweepQuery*q,YamaSweepResult*out){
 if(!q||!out)return 0;
 YamaSweepResult result={0};for(int i=0;i<4;i++)result.position[i]=q->current[i];
 if(!q->enabled){*out=result;return 1;}
 if(q->scene!=197||q->hunter_scene!=197||!(q->radius>0)||!__builtin_isfinite(q->radius))return 0;
 YamaSweepCore storage;YamaSweepCore*m=&storage;
 for(unsigned i=0;i<sizeof(storage);i++)((uint8_t*)m)[i]=0;
 m->v.ps=m->v.pt=0xe4;
 ysc_copy(m->world,ysc_world_seed,sizeof(ysc_world_seed));
 for(unsigned i=0;i<0x1000;i++)m->stack[i]=0xcd;
 for(int i=0;i<4;i++){
  if(!__builtin_isfinite(q->current[i])||!__builtin_isfinite(q->previous_center[i])||!__builtin_isfinite(q->current_center[i]))return 0;
  ysc_store(m,YSC_ACTOR+0x200+4*i,ysm_bits(q->current[i]),4);
  ysc_store(m,YSC_STACK+0x20+4*i,ysm_bits(q->previous_center[i]),4);
  ysc_store(m,YSC_STACK+0x30+4*i,ysm_bits(q->current_center[i]),4);
 }
 ysc_store(m,YSC_ACTOR+0x1f4,q->yaw,4);ysc_store(m,YSC_STACK+0x40,q->mask,4);
 int ok=ysc_execute(m,q->radius);
 yama_sweep_core_diagnostic[0]=m->v.fault;yama_sweep_core_diagnostic[1]=m->pc;
 yama_sweep_core_diagnostic[2]=m->bad_address;yama_sweep_core_diagnostic[3]=m->steps;
 yama_sweep_core_diagnostic[4]=ysc_load(m,YSC_WORLD+0x229,1);
 if(!ok)return 0;
 for(int i=0;i<4;i++){
  result.position[i]=ysm_float(ysc_load(m,YSC_ACTOR+0x200+4*i,4));
  if(!__builtin_isfinite(result.position[i]))return 0;
 }
 result.directions=ysc_load(m,YSC_ACTOR+0x278,4);result.contact=ysc_load(m,YSC_ACTOR+0x27e,1);
 if(result.contact>1)return 0;
 *out=result;return 1;
}
