/* FU entry execution core. Normal local context only. Original PCs are retained.
 * No GU pointers here: source clock/root/position owns the entry decision chain.
 * Task scene initialization, reactions, collision and lifecycle are adapter inputs.
 */
#include <stdint.h>
#include <stddef.h>
#include "yama_m1_data.h"
#ifndef ENTRY_EXTRA_STATE
#define ENTRY_EXTRA_STATE
#define ENTRY_POSE_SAMPLE(s,ch,slot,time,bank) ((void)0)
#define ENTRY_POSE_MIX(s,ch,weight) ((void)0)
#define ENTRY_POSE_FREEZE(s,ch) ((void)0)
#define ENTRY_POSE_CLEAR_ROOT(s) ((void)0)
#endif
#ifndef ENTRY_ROOT_SCALE_STATE
#define ENTRY_ROOT_SCALE_STATE
#endif
typedef struct {float pos,speed,loop,end,oldpos,inc,oldloop,oldend,weight;
 int remain,mode,saved,flags,slot,oldslot;} Clock;
typedef struct {float xyz[3],target[3],budget,speed_factor; uint32_t yaw,goal,pc,counter;
 int phase,minor,step,decel,half,turn_speed,countdown,pending,redispatch,variant;
 int cache,root_index,return_pc,level,rng,blends[2],starts[2],halt,fault;
 Clock ch[2]; uint32_t updates,requests,completions; ENTRY_EXTRA_STATE ENTRY_ROOT_SCALE_STATE } Entry;
static float ab(float x){return x<0?-x:x;}
static float sq(float x){float r;__asm__("vsqrt.f32 %0, %1":"=t"(r):"t"(x));return r;}
static float sn(float x){ /* Range-reduced odd Taylor, finite M1 inputs. */
 const float pi=3.14159265358979323846f, tau=6.2831853071795864769f;
 int n=(int)(x/tau);x-=n*tau;if(x>pi)x-=tau;if(x<-pi)x+=tau;
 if(x>pi*.5f)x=pi-x;else if(x<-pi*.5f)x=-pi-x;
 float z=x*x;
 return x*(1+z*(-1.f/6+z*(1.f/120+z*(-1.f/5040+z*(1.f/362880+z*(-1.f/39916800+z*(1.f/6227020800)))))));
}
static float cs(float x){return sn(x+1.5707963267948966f);}
static float at(float z){
 int neg=z<0;if(neg)z=-z;int inv=z>1;if(inv)z=1/z;
 int shift=z>.414213562373095f;if(shift)z=(z-1)/(z+1);
 float zz=z*z,term=z,v=z;
 for(int k=1;k<=13;k++){term*=-zz;v+=term/(2*k+1);}
 if(shift)v+=.7853981633974483f;if(inv)v=1.5707963267948966f-v;return neg?-v:v;
}
static float atanxy(float y,float x){
 if(y==0)return x>=0?0:3.141592653589793f;
 float v=x==0?1.5707963267948966f:at(ab(y/x));
 if(x<0)v=3.141592653589793f-v;return y<0?-v:v;
}
static uint32_t word(float rad){return ((int)(65536.f*rad/6.283185307179586f+.5f))&65535;}
static float norm(float x,float y,float z){return sq((x*x+y*y)+z*z);}
static float ease(float x){float a=x*x,b=a*x;return 3*a-2*b;}
static void root_interval(int slot,float a,float b,float *v){
 if(a<0){b-=a;a=0;}
#ifdef ENTRY_ROOT_SAMPLE
 /* FU0885F8E8/0885FFBC samples the selected root at floating-point time.
  * Unlike skeletal0885FA0C it does not truncate either endpoint. */
 for(int k=0;k<3;k++)v[k]=ENTRY_ROOT_SAMPLE(slot,b,k)-ENTRY_ROOT_SAMPLE(slot,a,k);
#else
 int ia=(int)a,ib=(int)b;int end=ends[slot];
 if(ia>end)ia=end;if(ib>end)ib=end;
#ifdef ENTRY_ROOT_VALUE
 for(int k=0;k<3;k++)v[k]=ENTRY_ROOT_VALUE(slot,ib,k)-ENTRY_ROOT_VALUE(slot,ia,k);
#else
 for(int k=0;k<3;k++)v[k]=roots[root_offsets[slot]+ib][k]-roots[root_offsets[slot]+ia][k];
#endif
#endif
}
static void whole(Entry *s){
#ifdef ENTRY_BEFORE_WHOLE
 ENTRY_BEFORE_WHOLE(s);
#endif
 Clock *p=&s->ch[0];float v[3],w[3];
 if(p->mode){
  root_interval(p->slot,p->pos,p->pos+p->speed,v);root_interval(p->oldslot,p->oldpos,p->oldpos+p->speed,w);
  float t=ease(p->weight);for(int k=0;k<3;k++)v[k]=p->mode<0?0:v[k]*t+w[k]*(1-t);
 }else root_interval(p->slot,p->pos-p->speed,p->pos,v);
#ifdef ENTRY_ROOT_ROTATION
 float ss,cc;ENTRY_ROOT_ROTATION(s->yaw,&ss,&cc);
#else
 float a=(s->yaw&65535)*0.00009587380255199969f,ss=sn(a),cc=cs(a);
#endif
#ifdef ENTRY_ROOT_SCALE
 /*088652dc: S @ Ry, then08863b70 transforms the mixed root vector.
  * Scale matrix coefficients before summing, including anim preupdates. */
 float sx=ENTRY_ROOT_SCALE(s,0),sy=ENTRY_ROOT_SCALE(s,1),sz=ENTRY_ROOT_SCALE(s,2);
 s->xyz[0]+=(sx*cc)*v[0]+(sx*ss)*v[2];s->xyz[1]+=sy*v[1];
 s->xyz[2]+=(sz*-ss)*v[0]+(sz*cc)*v[2];
#else
 s->xyz[0]+=cc*v[0]+ss*v[2];s->xyz[1]+=v[1];s->xyz[2]+=-ss*v[0]+cc*v[2];
#endif
 for(int i=0;i<2;i++){
  Clock *c=&s->ch[i];c->saved=0;
  if(c->mode){
   ENTRY_POSE_SAMPLE(s,i,c->slot,c->pos,0);ENTRY_POSE_MIX(s,i,ease(c->weight));
   if(i==0)ENTRY_POSE_CLEAR_ROOT(s);
   c->weight+=c->inc;c->remain--;if(c->remain<=0){c->mode=0;c->pos+=c->speed;}continue;
  }
  float next=c->pos+c->speed;
  if(next<=c->end){ENTRY_POSE_SAMPLE(s,i,c->slot,c->pos,0);c->pos=next;c->flags|=1;}
  else if(c->flags&2){
   ENTRY_POSE_SAMPLE(s,i,c->slot,c->loop>=1?c->loop-1:c->loop,0);
   ENTRY_POSE_SAMPLE(s,i,c->slot,c->end,0);c->pos=c->loop;c->flags&=~1;
  }
  else{c->pos=c->end;ENTRY_POSE_SAMPLE(s,i,c->slot,c->pos,0);c->flags&=~1;}
  if(i==0)ENTRY_POSE_CLEAR_ROOT(s);
 }
}
static void anim(Entry *s,int slot){
 int blend=0;s->requests++;
 for(int i=0;i<2;i++){
  Clock *c=&s->ch[i];
  if(!blend)blend=blend_default[slot]?blend_default[slot]:s->cache;
  if(c->slot==slot&&(c->flags&2)&&!(c->flags&1))blend=0;
  if(c->slot<0)blend=0;
  if(blend)whole(s);
  int b=blend/2;s->blends[i]=b;s->starts[i]=0;
  if(b){if(!c->saved){c->oldslot=c->slot;c->oldend=c->end;
    c->flags=c->flags&2?c->flags|4:c->flags&~4;c->oldloop=c->loop;c->oldpos=c->pos;c->saved=1;
    if(c->mode){ENTRY_POSE_FREEZE(s,0);ENTRY_POSE_FREEZE(s,1);}
    else ENTRY_POSE_SAMPLE(s,i,c->oldslot,c->oldpos,1);
   }
    c->mode=b>=0?1:-1;}
  c->slot=slot;c->end=ends[slot];c->flags=loops[slot]>=0?c->flags|2:c->flags&~2;
  c->pos=0;c->loop=loops[slot]<0?0:loops[slot];
  if(b){c->remain=(b<0?-b:b)+1;c->inc=1.f/c->remain;c->weight=c->inc;}
  else{c->remain=0;c->mode=0;}c->flags|=1;
 }
 s->cache=blend_cache[slot];
}
static void action(Entry *s,int minor){
 s->minor=minor;s->step=0;s->decel=0;s->speed_factor=1;s->rng=0x5321;
 if(minor)s->variant=0;s->redispatch=1;
}
static void complete(Entry *s){s->completions++;s->pending=1;action(s,0);}
static void target(Entry *s,int index){for(int k=0;k<3;k++)s->target[k]=points[index][k];}
static float distance(Entry *s){return norm(s->xyz[0]-s->target[0],s->xyz[1]-s->target[1],s->xyz[2]-s->target[2]);}
static void script(Entry *s,int positioning){
 uint32_t pc=s->pc;
 for(int limit=0;limit<999;limit++){
  switch(pc){
  case 0x09d27648:s->root_index=1;s->level=0;pc=0x09d27668;break;
  case 0x09d27668:
   if(positioning&&s->phase==2){s->return_pc=0x09d2767b;s->level=1;pc=0x09d276f0;break;}
   if(s->phase>=2){s->halt=1;return;}s->return_pc=s->phase?0x09d27676:0x09d27671;s->level=1;
   pc=s->phase?0x09d276c8:0x09d27698;break;
  case 0x09d27698:target(s,2);pc=distance(s)<=200?0x09d276a0:0x09d276b2;break;
  case 0x09d276a0:s->phase=1;s->rng=(s->rng+1)&65535;pc=0x09d276ae;break;
  case 0x09d276b2:s->pc=0x09d276b6;action(s,3);return;
  case 0x09d276b6:s->pc=0x09d276ba;action(s,6);return;
  case 0x09d276ba:if(distance(s)<=200)s->phase=1;pc=0x09d276c2;break;
  case 0x09d276c8:target(s,0);pc=distance(s)<=200?0x09d276d0:0x09d276e2;break;
  case 0x09d276d0:s->phase=2;s->rng=(s->rng+1)&65535;pc=0x09d276de;break;
  case 0x09d276e2:s->pc=0x09d276e6;action(s,4);return;
  case 0x09d276e6:if(distance(s)<=200)s->phase=2;pc=0x09d276ee;break;
  case 0x09d276f0:
   if(!positioning){s->fault=6;return;}
   /*06 02 01 00;09ac8af0 resolves target before the real request at F4. */
   target(s,0);s->pc=0x09d276f8;action(s,4);return;
  case 0x09d276f8:
   /* Saved continuation while (2,4) runs; terminal only when pending. */
   if(!positioning){s->fault=6;return;}s->halt=2;return;
  case 0x09d276ae:case 0x09d276c2:case 0x09d276de:case 0x09d276ee:
   s->level=0;s->root_index=0;pc=0x09d27648;break;
  default:s->fault=1;return;
  }
 }s->fault=2;
}
static void dispatch(Entry *s,int hunter_present){
 if(s->minor==20){if(!s->step){s->step=1;anim(s,0);}else if(s->step==1&&hunter_present)complete(s);return;}
 if(s->minor==0){if(!s->step){s->step=1;anim(s,0);}else if(s->step==1&&!(s->ch[0].flags&1)){s->step=2;complete(s);}return;}
 if(s->minor==3||s->minor==2){
  if(!s->step){
   s->step=1;s->decel=0;if(s->minor==3)s->variant=1;anim(s,1);
   float x=s->xyz[0]-s->target[0],z=s->xyz[2]-s->target[2];
   s->goal=(word(atanxy(-z,x))-16384)&65535;s->counter=0;
   int d=(s->goal-s->yaw)&65535;s->half=(d<65536-d?d:65536-d)/2;s->turn_speed=0;
  }else if(s->step==1){
   if(!s->decel){s->turn_speed+=32;s->half-=s->turn_speed;if(s->half<=0)s->decel=1;}
   else{s->turn_speed-=32;if(s->turn_speed<=0)s->turn_speed=32;}
   unsigned d=(s->goal-s->yaw)&65535;
   if(((d+s->turn_speed)&65535)<(unsigned)(s->turn_speed*2)){s->step=2;s->yaw=s->goal;}
   else s->yaw=(s->yaw+(d<32768?s->turn_speed:-s->turn_speed))&65535;
  }else if(s->step==2&&!(s->ch[0].flags&1)){s->step=3;complete(s);}return;
 }
 if(s->minor==4||s->minor==6){
  int variant=s->minor==6;
  if(!s->step){s->step=1;s->budget=distance(s);s->counter=0;if(variant)s->variant=1;anim(s,1);
   if(variant)s->countdown=30;else s->step=2;return;}
  if(s->step==3){if(!(s->ch[0].flags&1)){s->step=4;complete(s);}return;}
  if(s->step!=1&&s->step!=2)return;
  if(s->step==1&&--s->countdown<=0){s->step=2;anim(s,2);}
  float speed=s->counter<1024?waves[variant][s->counter]:(variant?20.f:10.f);
  if(s->counter>=1024){s->fault=3;return;}s->counter++;
  float dx=s->xyz[0]-s->target[0],dy=s->xyz[1]-s->target[1],dz=s->xyz[2]-s->target[2];
  float n=norm(dx,dy,dz);
  uint32_t ax=65536-word(atanxy(-dy,n)),ay=word(atanxy(-dz,dx))-16384;
  float pitch=(ax&65535)*0.00009587380255199969f,yaw=(ay&65535)*0.00009587380255199969f;
  float vertical=-sn(pitch)*speed,forward=cs(pitch)*speed;
  s->xyz[0]+=sn(yaw)*forward;s->xyz[1]+=vertical;s->xyz[2]+=cs(yaw)*forward;
  dx=s->xyz[0]-s->target[0];dz=s->xyz[2]-s->target[2];
  if(norm(dx,0,dz)<10){s->xyz[0]=s->target[0];s->xyz[2]=s->target[2];}
  if(ab(s->target[1]-s->xyz[1])<10)s->xyz[1]=s->target[1];
  s->budget-=speed;if(s->budget<=0){s->step=3;if(variant)anim(s,3);}return;
 }s->fault=4;
}
__attribute__((visibility("default"))) unsigned entry_size(void){return sizeof(Entry);}
__attribute__((visibility("default"))) void entry_init(Entry *s,uint32_t yaw){
 unsigned char *p=(unsigned char*)s;for(unsigned i=0;i<sizeof(*s);i++)p[i]=0;
#ifdef ENTRY_ROOT_SCALE_INIT
 ENTRY_ROOT_SCALE_INIT(s);
#endif
 s->xyz[0]=7540;s->xyz[1]=240;s->xyz[2]=17740;s->yaw=yaw;s->pc=0x09d27648;
 s->minor=20;s->speed_factor=1;s->rng=99;target(s,2);
 for(int i=0;i<2;i++){s->ch[i].speed=2;s->ch[i].slot=0;s->ch[i].end=416;s->ch[i].flags=3;}
}
__attribute__((visibility("default"))) void entry_tick(Entry *s,int hunter_present){
 if(s->halt||s->fault)return;s->updates++;
 if(s->pending){script(s,0);if(s->halt||s->fault)return;s->pending=0;}
 dispatch(s,hunter_present);if(s->redispatch){dispatch(s,hunter_present);s->redispatch=0;}
 for(int i=0;i<2;i++)s->ch[i].speed=2*s->speed_factor;
 whole(s);
}
/* Only the HANDOFF reaction caller may opt into this bounded continuation.
 * halt1 remains the original entry/reaction boundary; halt2 is PRE-F8,
 * halt3 is the unsupported phase3 branch (09d27818), never forced high.
 * No extra latched state: a reaction's root reset always wins over old F8.
 */
static int entry_position_tick(Entry*s,int hunter_present){
 if(s->fault)return 0;
 if(s->phase==3){s->halt=3;return 1;}
 if(s->phase!=2||(s->minor!=0&&s->minor!=4)) {s->fault=6;return 0;}
 if(s->pending){
  if(s->pc!=0x09d27648&&s->pc!=0x09d276e6&&s->pc!=0x09d276f8){s->fault=6;return 0;}
  s->halt=0;script(s,1);if(s->fault)return 0;
  if(s->halt)return 1;s->pending=0;
 }else if(s->pc!=0x09d276f8||s->minor!=4){s->fault=6;return 0;}
 s->halt=0;s->updates++;
 dispatch(s,hunter_present);if(s->redispatch){dispatch(s,hunter_present);s->redispatch=0;}
 for(int k=0;k<2;k++)s->ch[k].speed=2*s->speed_factor;
 whole(s);return !s->fault;
}
