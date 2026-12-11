#ifndef YAMA_FU_HUNTER_LAUNCH_C
#define YAMA_FU_HUNTER_LAUNCH_C
/* FU09A8E680 param2 phase0. Private FU scratch only, never GU objects.
 * Scene/slot metadata is a synchronous snapshot; bone queries and mode /
 * animation acceptance remain explicit services. Last matching slot wins.
 * Arithmetic uses the existing host-float32 VFPU contract, not PSP LUTs.
 */
#include "yama_fu_suction_geometry.c"
#include "yama_fu_hunter_air.c"

typedef struct {uint32_t present,species,scene;} YamaLaunchSlot;
typedef struct {uint32_t scene;YamaLaunchSlot slots[20];} YamaLaunchInput;
typedef struct YamaLaunchOutput YamaLaunchOutput;
struct YamaLaunchOutput {
 uint32_t supported,count,fault;
 YamaHunterAirEvent events[24];
 float bone[4];
 void *context;
 int (*dispatch)(void*,uint8_t*,YamaLaunchOutput*,YamaHunterAirEvent*);
};
static void yhl_zero(void*p,unsigned n){volatile uint8_t*b=p;while(n--)*b++=0;}
/* Bone event: kind9, slot UINT32_MAX for hunter, otherwise slot0..19.
 * Mode event: kind10, original arguments (2,0,1). */
static int yhl_emit(uint8_t*s,YamaLaunchOutput*q,unsigned kind,
                    unsigned a,unsigned b,unsigned c){
 if(q->count>=24){q->fault=2;return 0;}
 YamaHunterAirEvent*e=&q->events[q->count++];
 *e=(YamaHunterAirEvent){kind,a,b,c,0};
 if(!q->dispatch(q->context,s,q,e)){q->fault=1;return 0;}
 if(kind==9)for(unsigned i=0;i<4;i++)if(!ycg_finite(q->bone[i])){q->fault=3;return 0;}
 return 1;
}
static uint32_t yhl_yaw(float dx,float dz){
 float len=ysm_add(ysm_add(ysm_add(0.f,ysm_mul(dx,dx)),0.f),ysm_mul(dz,dz));
 float inv=len==0.f?0.f:ysm_div(1.f,ysm_sqrt(len));
 float x=ysm_mul(dx,inv),z=ysm_mul(dz,inv);
 if(x< -1.f)x=-1.f;if(x>1.f)x=1.f;
 if(z< -1.f)z=-1.f;if(z>1.f)z=1.f;
 float angle=ycg_heading(ysm_neg(z),x);
 float raw=ysm_add(.5f,ysm_div(ysm_mul(65536.f,angle),0x1.921fb6p+2f));
 return ((uint32_t)(int32_t)raw&65535u)+0x4000u;
}
/* Proposed local host-trig adapter. Form the oracle's rounded radian input
 * before reducing with the high/low parts of pi/2. No angle-specific offsets. */
static int yhl_trig(float quarter,float*out){
 if(!ycg_finite(quarter)||quarter<0.f||quarter>4.f)return 0;
 double q=quarter;int quadrant=(int)(q+.5);
 volatile double angle=q*1.57079632679489661923;
 volatile double high=angle-(double)quadrant*1.57079632679489661923;
 double x=high-(double)quadrant*6.12323399573676603587e-17,z=x*x;
 double si=x*(1.+z*(-1./6.+z*(1./120.+z*(-1./5040.+z*(1./362880.+
  z*(-1./39916800.+z*(1./6227020800.+z*(-1./1307674368000.+z/355687428096000.))))))));
 double co=1.+z*(-1./2.+z*(1./24.+z*(-1./720.+z*(1./40320.+
  z*(-1./3628800.+z*(1./479001600.+z*(-1./87178291200.+z/20922789888000.)))))));
 switch(quadrant&3){
 case 0:out[0]=(float)si;out[1]=(float)co;break;
 case 1:out[0]=(float)co;out[1]=(float)-si;break;
 case 2:out[0]=(float)-si;out[1]=(float)-co;break;
 default:out[0]=(float)-co;out[1]=(float)si;break;
 }return 1;
}
static int yhl_horizontal(uint32_t yaw,float local_z,float*velocity){
 /* Preserve original Euler matrix operation order and signed zeros. */
 YamaSweepVM v;yhl_zero(&v,sizeof(v));v.ps=v.pt=0xe4;
 for(unsigned c=0;c<4;c++)for(unsigned r=0;r<4;r++)v.v[ysm_index(c,4,r)]=c==r?1.f:0.f;
 float angles[3]={0.f,ysm_mul((float)(yaw&65535u),0x1.921fb6p-14f),0.f};
 for(unsigned i=0;i<3;i++){
  float q=ysm_mul(angles[i],0x1.45f306p-1f),sc[2];
  if(!yhl_trig(q,sc))return 0;
  v.v[5+32*i]=sc[0];v.v[6+32*i]=sc[1];
 }
 static const uint32_t ops[]={
  0x64264600,0x64064507,0x64462501,0x64050101,0x60870101,
  0x64450502,0x64462527,0x64062727,0x60270202,0x64264520,
  0x64064621,0x64452527,0x64052727,0x60272121,0x64460507,
  0x64452522,0x64062222,0x60872222,0xd0022540,0x64260541,0x64062642};
 for(unsigned i=0;i<sizeof(ops)/sizeof(*ops);i++)if(!ys_vector(&v,ops[i]))return 0;
 for(unsigned r=0;r<3;r+=2){
  float sum=ysm_add(0.f,ysm_mul(v.v[ysm_index(0,4,r)],0.f));
  sum=ysm_add(sum,ysm_mul(v.v[ysm_index(1,4,r)],0.f));
  sum=ysm_add(sum,ysm_mul(v.v[ysm_index(2,4,r)],local_z));
  velocity[r]=ysm_mul(2.f,sum);
 }
 return 1;
}
static int yhl_fallback(uint32_t yaw,float*velocity){
 if(!yhl_horizontal(yaw,-7.f,velocity))return 0;
 velocity[1]=20.f;return 1;
}
__attribute__((visibility("default"))) int yama_hunter_launch(
 uint8_t*s,const YamaLaunchInput*in,YamaLaunchOutput*q){
 if(!q)return 0;
 void*ctx=q->context;
 int(*dispatch)(void*,uint8_t*,YamaLaunchOutput*,YamaHunterAirEvent*)=q->dispatch;
 yhl_zero(q,sizeof(*q));q->context=ctx;q->dispatch=dispatch;
 if(!s||!in||((uintptr_t)s&3)||((uintptr_t)in&3)||s[0x1d5]||in->scene>65535)return 0;
 for(unsigned i=0;i<3;i++)if(!ycg_finite(*(float*)(s+0x200+4*i)))return 0;
 for(unsigned i=0;i<20;i++)if(in->slots[i].present>1||in->slots[i].species>255||in->slots[i].scene>65535)return 0;
 if(!dispatch){q->fault=1;return 0;}
 q->supported=1;
 *(uint16_t*)(s+0x35e)=10;s[0x1d5]=1;s[0x1d6]=0;
 *(uint32_t*)(s+0x410)&=~0x10u;
 if(!yhl_emit(s,q,1,0xd5,0,0)||!yhl_emit(s,q,9,0xffffffffu,2,0))return 0;
 if(*(float*)(s+0x204)<q->bone[1])*(float*)(s+0x204)=q->bone[1];
 if(!yhl_emit(s,q,10,2,0,1))return 0;
 s[0x29c]=0;
 for(unsigned i=0;i<4;i++)*(uint32_t*)(s+0x250+4*i)=0;
 unsigned found=0;float target[3]={0};
 for(unsigned i=0;i<20;i++){
  const YamaLaunchSlot*slot=&in->slots[i];
  if(!slot->present||slot->scene!=in->scene||slot->species!=58)continue;
  if(!yhl_emit(s,q,9,i,36,0))return 0;
  found=1;for(unsigned k=0;k<3;k++)target[k]=q->bone[k];
  uint32_t yaw=yhl_yaw(ysm_sub(*(float*)(s+0x200),target[0]),ysm_sub(*(float*)(s+0x208),target[2]));
  *(uint32_t*)(s+0x1f4)=yaw;*(uint16_t*)(s+0x320)=(uint16_t)yaw;
 }
 if(found){
  *(float*)(s+0x240)=ysm_div(ysm_sub(target[0],*(float*)(s+0x200)),50.f);
  *(float*)(s+0x248)=ysm_div(ysm_sub(target[2],*(float*)(s+0x208)),50.f);
  float y=ysm_div(ysm_sub(target[1],*(float*)(s+0x204)),50.f);
  if(y<=15.f)y=15.f;*(float*)(s+0x244)=ysm_mul(2.f,y);
 }else if(!yhl_fallback(*(uint32_t*)(s+0x1f4),(float*)(s+0x240))){q->fault=4;return 0;}
 *(uint32_t*)(s+0x254)=0xbf3a2e8c;return 1;
}

#endif
