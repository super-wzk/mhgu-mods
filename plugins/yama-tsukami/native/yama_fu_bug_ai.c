/* FU Great Thunderbug (species56): original motion instructions and extracted
 * 32-way decision tables. Perception/target position are scene inputs; native
 * rendering, receive-damage and destruction remain GU services. */
#include <stdint.h>
#ifndef YAMA_BUG_EXTERNAL_MATH
#include "yama_fu_sweep_math.c"
#endif
#include "yama_fu_bug_data.h"
#define YBC_ACTOR 0x09000000u
#define YBC_STACK 0x0901f000u
#define YBC_STOP 0x0901fff0u
typedef struct {
 uint32_t requested,major,minor,priority,fault,pc,address,steps;
} YamaBugMotionResult;
typedef struct {
 YamaSweepVM v;uint8_t*s;uint8_t stack[0x800];
 YamaBugMotionResult result;uint32_t steps,pc,bad_address;
} YamaBugCore;
static uint8_t*ybc_mutable(YamaBugCore*m,uint32_t a,unsigned n){
 if(a-YBC_ACTOR<=0x800-n)return m->s+(a-YBC_ACTOR);
 if(a-(YBC_STACK-0x700)<=sizeof(m->stack)-n)return m->stack+(a-(YBC_STACK-0x700));
 return 0;
}
static uint32_t ybc_load(YamaBugCore*m,uint32_t a,unsigned n){
 const uint8_t*p=ybc_mutable(m,a,n);uint32_t x=0;
 if(!p&&a-0x09bf55c0u<=sizeof(ybc_constants)-n)p=ybc_constants+(a-0x09bf55c0u);
 if(!p&&n==4){
  if(a==0x09030088u)return 0x09b4e010u;
  if(a==0x09c190d0u)return 0; /* presentation manager, consumed by service only */
 }
 if(!p){m->v.fault=100;m->bad_address=a;return 0;}
 for(unsigned i=0;i<n;i++)x|=(uint32_t)p[i]<<(8*i);return x;
}
static void ybc_store(YamaBugCore*m,uint32_t a,uint32_t x,unsigned n){
 uint8_t*p=ybc_mutable(m,a,n);
 if(!p){m->v.fault=101;m->bad_address=a;return;}
 for(unsigned i=0;i<n;i++)p[i]=(uint8_t)(x>>(8*i));
}
static uint32_t ybc_trunc(float f){
 if(!(f>=-2147483648.f&&f<2147483648.f))return 0x80000000u;
 return (uint32_t)(int32_t)f;
}
static void ybc_vector_memory(YamaBugCore*m,uint32_t a,unsigned reg,unsigned n,unsigned write){
 for(unsigned j=0;j<n;j++){
  unsigned i=ysm_index(reg,n,j);
  if(write)ybc_store(m,a+4*j,ysm_bits(m->v.v[i]),4);
  else m->v.v[i]=ysm_float(ybc_load(m,a+4*j,4));
 }
}
static float ybc_trig(float q,int cosine){
 int n=(int)((double)q+(q>=0.f?.5:-.5));
 double x=((double)q-n)*1.57079632679489661923,z=x*x;
 double si=x*(1.+z*(-1./6.+z*(1./120.+z*(-1./5040.+z*(1./362880.+z*(-1./39916800.+z*(1./6227020800.+z*(-1./1307674368000.+z/355687428096000.))))))));
 double co=1.+z*(-1./2.+z*(1./24.+z*(-1./720.+z*(1./40320.+z*(-1./3628800.+z*(1./479001600.+z*(-1./87178291200.+z/20922789888000.)))))));
 if(cosine)n++;switch(n&3){case 0:return si;case 1:return co;case 2:return -si;default:return -co;}
}
static int ybc_vector(YamaSweepVM*v,uint32_t op){
 uint32_t tag=op&0xffff0000u;
 if((op&0xffe00000u)==0xd0600000u&&((op>>16)&31)==5){
  float x[4]={0x1.45f306p-1f,0,0,0};ysm_write(v,op&127,1,x);ysm_consume(v);return 1;
 }
 if(tag==0xd0120000u||tag==0xd0130000u){
  unsigned n=1+((op>>7)&1)+2*((op>>15)&1);float a[4],x[4];
  ysm_read(v,(op>>8)&127,n,v->ps,a);
  for(unsigned j=0;j<n;j++)x[j]=ybc_trig(a[j],tag==0xd0130000u);
  ysm_write(v,op&127,n,x);ysm_consume(v);return 1;
 }
 return ys_vector(v,op);
}
static int ybc_service(YamaBugCore*m,uint32_t pc,uint32_t*r,uint32_t*f){
 (void)f;
 if(pc==0x09b4e010u){
  m->result.requested=1;m->result.major=r[5];m->result.minor=r[6];m->result.priority=r[7];return 1;
 }
 /* These are presentation services; they cannot change the motion state.
  * FU spawn/explosion effects are supplied by the existing GU adapter. */
 if(pc==0x09b65e18u||pc==0x09c753d0u||pc==0x09b64170u)return 1;
 /* Same-scene admission for source explosion presentation. Return0 keeps
  * its visual engine calls outside the private source actor. */
 if(pc==0x08865bacu){r[2]=0;return 1;}
 m->v.fault=103;m->pc=pc;return 0;
}
static int ybc_execute(YamaBugCore*m,uint32_t entry,unsigned variant){
 uint32_t r[32]={0},f[32]={0},fc[8]={0},lo=0,hi=0,target=entry;int taken=0;
 r[4]=YBC_ACTOR;r[5]=variant;r[29]=YBC_STACK;r[31]=YBC_STOP;
 goto indirect;
/* Child-only transcendental extension; shared sweep arithmetic is unchanged. */
#define ys_vector ybc_vector
#include "yama_fu_bug_generated.h"
#undef ys_vector
}
__attribute__((visibility("default"))) int yama_bug_motion_entry(uint8_t*s,uint32_t entry,unsigned variant,YamaBugMotionResult*out){
 YamaBugCore m={0};m.s=s;m.v.ps=m.v.pt=0xe4;
 uint32_t old=*(uint32_t*)s;*(uint32_t*)s=0x09030000u;
 int ok=ybc_execute(&m,entry,variant);*(uint32_t*)s=old;
 m.result.fault=m.v.fault;m.result.pc=m.pc;m.result.address=m.bad_address;m.result.steps=m.steps;
 *out=m.result;return ok;
}
/* 09BF5308/53D0: 83 distance buckets followed by 80 weighted selection.
 * Target perception is an input. All original zero weights remain present. */
__attribute__((visibility("default"))) int yama_bug_decide(uint8_t*s,float distance,unsigned sensed,YamaBugMotionResult*q){
 *q=(YamaBugMotionResult){0};unsigned marker=*(int16_t*)(s+0x4ae)!=0;
 unsigned row,bucket=0;
 if(sensed){
  *(uint16_t*)(s+0x500)=2;s[0x504]=0;
  if(!s[0x280]){q->requested=1;q->major=2;q->minor=4;q->priority=1;return 1;}
  while(bucket<3&&distance>(float[]){450.f,1000.f,2700.f}[bucket])bucket++;
  row=(marker?4:0)+bucket;
 }else{*(uint16_t*)(s+0x500)=1;s[0x504]=255;row=s[0x280]==2?8:9;}
 unsigned pick=*(uint16_t*)(s+0x322)&31,total=0;
 for(unsigned j=0;j<ybc_choice_counts[row];j++){
  total+=ybc_choices[row][j][0];
  if(pick<total){q->requested=1;q->major=ybc_choices[row][j][1];q->minor=ybc_choices[row][j][2];q->priority=1;return 1;}
 }
 return 0;
}
__attribute__((visibility("default"))) int yama_bug_motion_tick(uint8_t*s,YamaBugMotionResult*q){
 uint32_t entry=0;unsigned minor=s[0x299],variant=0;
 if(s[0x298]==2){
  switch(minor){
   case 0:case 2:entry=0x09b4e9a8;variant=minor==2;break;
   case 1:entry=0x09b4ebb8;break;case 3:entry=0x09b4ed08;break;
   case 4:entry=0x09b4edc0;break;case 5:entry=0x09b4ef60;break;
   case 6:case 7:entry=0x09b4f118;variant=minor==7;break;
   case 8:entry=0x09b4f2b0;break;
  }
 }else if(s[0x298]==0&&minor==1)entry=0x09b4e8a0;
 else if(s[0x298]==3){
  if(minor<2){entry=0x09b4f7d8;variant=minor;}else if(minor==2)entry=0x09b4fa18;
 }
 if(!entry){*q=(YamaBugMotionResult){0};q->fault=104;return 0;}
 s[0x7cc]=s[0x7ca]=0;
 return yama_bug_motion_entry(s,entry,variant,q);
}
