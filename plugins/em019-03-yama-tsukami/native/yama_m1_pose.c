/* FU source-local pose evaluation for the M1 integer-clock profile.
 * Blend local axes before scale-compensated FK, as the source does.
 * A GU skeleton-buffer binding is deliberately not guessed here.
 */
#include <stdint.h>
typedef struct {float q[9],p[3],scale[3];} Bone;
typedef struct {Bone banks[2][48];Bone world[48];uint32_t samples,mixes,freezes,fault,world_valid;} Pose;
#include "yama_m1_pose_data.h"
#ifndef M1_POSE_SLOT_COUNT
#define M1_POSE_SLOT_COUNT 4
#endif
#ifdef M1_EXTERNAL_POSE
/* Immutable caller-owned data, retained until all players are detached.
 * The loader must validate identity/integrity before binding; this interface
 * checks the fixed layout only. No game allocator/file I/O is guessed here. */
static const Bone *pose_external_frames;
#ifdef M1_EXTERNAL_ROOT
/* The same immutable frame stores the root translation. Do not duplicate the
 * dense root track in the executable; interval arithmetic is unchanged. */
#ifndef ENTRY_ROOT_VALUE
#define ENTRY_ROOT_VALUE(slot,frame,k) (pose_external_frames[(root_offsets[slot]+frame)*48+1].p[k])
#endif
#endif
__attribute__((visibility("default"))) int entry_pose_bind_data(const Bone*data,uint32_t bytes){
 if(!data||((uintptr_t)data&3)||bytes!=M1_POSE_FRAME_COUNT*48u*sizeof(Bone))return 0;
 pose_external_frames=data;return 1;
}
#endif
static void pose_sample(Pose*,int,int,float,int);
static void pose_mix(Pose*,int,float);
static void pose_freeze(Pose*,int);
static void pose_clear(Pose*);
#define ENTRY_EXTRA_STATE Pose *pose;
#define ENTRY_POSE_SAMPLE(s,ch,slot,time,bank) pose_sample((s)->pose,ch,slot,time,bank)
#define ENTRY_POSE_MIX(s,ch,weight) pose_mix((s)->pose,ch,weight)
#define ENTRY_POSE_FREEZE(s,ch) pose_freeze((s)->pose,ch)
#define ENTRY_POSE_CLEAR_ROOT(s) pose_clear((s)->pose)
#include "yama_m1_core.c"
static void copy_bone(Bone *to,const Bone *from){
 for(int i=0;i<9;i++)to->q[i]=from->q[i];
 for(int i=0;i<3;i++){to->p[i]=from->p[i];to->scale[i]=from->scale[i];}
}
#ifdef M1_PACKED_POSE
static uint32_t packed_u32(uint32_t off){
 return (uint32_t)pose_packed[off]|((uint32_t)pose_packed[off+1]<<8)|
  ((uint32_t)pose_packed[off+2]<<16)|((uint32_t)pose_packed[off+3]<<24);
}
static float packed_component(int slot,int frame,int bone,int component){
 uint32_t off=pose_directory[(slot*48+bone)*15+component],v;
 if(off&0x80000000u)v=packed_u32(off&0x7fffffffu);
 else{
  off=packed_u32(off+(frame>>4)*4);v=packed_u32(off);
  uint32_t width=pose_packed[off+4],bit=0;off+=5;
  for(int n=0;n<(frame&15);n++){
   uint32_t delta=0,done=0;
   while(done<width){
    uint32_t shift=bit&7,take=8-shift;
    if(take>width-done)take=width-done;
    delta|=((pose_packed[off+(bit>>3)]>>shift)&((1u<<take)-1))<<done;
    bit+=take;done+=take;
   }
   v^=delta;
  }
 }
 union{uint32_t u;float f;}result;result.u=v;return result.f;
}
__attribute__((visibility("default"))) void entry_pose_decode(Bone*out,int slot,int frame,int bone){
 for(int k=0;k<9;k++)out->q[k]=packed_component(slot,frame,bone,k);
 for(int k=0;k<3;k++)out->p[k]=packed_component(slot,frame,bone,9+k);
 for(int k=0;k<3;k++)out->scale[k]=packed_component(slot,frame,bone,12+k);
}
#endif
static void pose_sample(Pose*p,int ch,int slot,float frame,int bank){
 if(!p)return;
 int f=(int)frame;
 /* FU0885FA0C truncates the channel's float position BEFORE decoding
  * skeletal tracks. The clock stays fractional (rage speed2*1.3).
  * Legacy integer-only profiles retain their original admission domain. */
 int fractional_rejected=0;
#ifndef M2_NATURAL
 fractional_rejected=frame!=f;
#endif
 if(slot<0||slot>=M1_POSE_SLOT_COUNT||fractional_rejected||f<0||f>ends[slot]){p->fault=1;return;}
#ifdef M1_EXTERNAL_POSE
 if(!pose_external_frames){p->fault=1;return;}
#endif
 p->samples++;
 if(bank==0)p->world_valid=0;
 for(int j=0;j<48;j++)if(streams[j]==ch){
#ifdef M1_PACKED_POSE
  entry_pose_decode(&p->banks[bank][j],slot,f,j);
#elif defined(M1_EXTERNAL_POSE)
  copy_bone(&p->banks[bank][j],&pose_external_frames[(root_offsets[slot]+f)*48+j]);
#else
  copy_bone(&p->banks[bank][j],&pose_frames[(root_offsets[slot]+f)*48+j]);
#endif
 }
}
static void normalize(float *v){
 float n=sq((v[0]*v[0]+v[1]*v[1])+v[2]*v[2]);
 for(int k=0;k<3;k++){
  float x=n!=0?v[k]/n:0;
  v[k]=x>1?1:(x<-1?-1:x);
 }
}
static void cross(const float*a,const float*b,float*out){
 out[0]=a[1]*b[2]-a[2]*b[1];out[1]=a[2]*b[0]-a[0]*b[2];out[2]=a[0]*b[1]-a[1]*b[0];
}
static void pose_mix(Pose*p,int ch,float w){
 if(!p)return;p->mixes++;p->world_valid=0;
 for(int j=0;j<48;j++)if(streams[j]==ch){
  Bone*a=&p->banks[0][j],*b=&p->banks[1][j];float x[3],y[3],z[3],v=1-w;
  for(int k=0;k<3;k++){x[k]=a->q[k*3]*w+b->q[k*3]*v;y[k]=a->q[k*3+1]*w+b->q[k*3+1]*v;}
  normalize(x);normalize(y);cross(x,y,z);normalize(z);cross(z,x,y);
  for(int k=0;k<3;k++){
   a->q[k*3]=x[k];a->q[k*3+1]=y[k];a->q[k*3+2]=z[k];
   a->p[k]=a->p[k]*w+b->p[k]*v;a->scale[k]=a->scale[k]*w+b->scale[k]*v;
  }
 }
}
static void pose_freeze(Pose*p,int ch){
 if(!p)return;p->freezes++;
 for(int j=0;j<48;j++)if(streams[j]==ch)copy_bone(&p->banks[1][j],&p->banks[0][j]);
}
static void pose_clear(Pose*p){
 if(!p)return;
 for(int k=0;k<3;k++)p->banks[0][1].p[k]=0;
 p->world_valid=0;
}
__attribute__((visibility("default"))) unsigned entry_pose_size(void){return sizeof(Pose);}
__attribute__((visibility("default"))) void entry_pose_init(Entry*s,Pose*p){
 s->pose=p;p->samples=p->mixes=p->freezes=p->fault=p->world_valid=0;
 for(int b=0;b<2;b++)for(int j=0;j<48;j++)copy_bone(&p->banks[b][j],&pose_defaults[j]);
}
static void pose_compose_bones(const Bone*local,Bone*world){
 for(int n=0;n<48;n++){
  int j=bone_order[n],parent=parents[j];Bone*w=&world[j];const Bone*a=&local[j];
  if(parent<0){copy_bone(w,a);continue;}
  const Bone*b=&world[parent];
  for(int k=0;k<3;k++){
   w->scale[k]=b->scale[k]*a->scale[k];
   w->p[k]=b->p[k]+((b->q[k*3]*(b->scale[0]*a->p[0])+b->q[k*3+1]*(b->scale[1]*a->p[1]))+b->q[k*3+2]*(b->scale[2]*a->p[2]));
   for(int m=0;m<3;m++)w->q[k*3+m]=(b->q[k*3]*a->q[m]+b->q[k*3+1]*a->q[3+m])+b->q[k*3+2]*a->q[6+m];
  }
 }
}
__attribute__((visibility("default"))) void entry_pose_compose(Entry*s){
 Pose*p=s->pose;
 if(!p||p->world_valid)return;
 pose_compose_bones(p->banks[0],p->world);
 p->world_valid=1;
}
static void quaternion(const float*m,float*q){
 float t=m[0]+m[4]+m[8],v;
 if(t>0){v=2*sq(t+1);q[3]=v*.25f;q[0]=(m[7]-m[5])/v;q[1]=(m[2]-m[6])/v;q[2]=(m[3]-m[1])/v;}
 else if(m[0]>m[4]&&m[0]>m[8]){v=2*sq(1+m[0]-m[4]-m[8]);q[0]=v*.25f;q[3]=(m[7]-m[5])/v;q[1]=(m[1]+m[3])/v;q[2]=(m[2]+m[6])/v;}
 else if(m[4]>m[8]){v=2*sq(1+m[4]-m[0]-m[8]);q[1]=v*.25f;q[3]=(m[2]-m[6])/v;q[0]=(m[1]+m[3])/v;q[2]=(m[5]+m[7])/v;}
 else{v=2*sq(1+m[8]-m[0]-m[4]);q[2]=v*.25f;q[3]=(m[3]-m[1])/v;q[0]=(m[2]+m[6])/v;q[1]=(m[5]+m[7])/v;}
 float n=sq((q[0]*q[0]+q[1]*q[1])+(q[2]*q[2]+q[3]*q[3]));
 for(int k=0;k<4;k++)q[k]/=n;
}
/* Only the dedicated, instance-scoped M1 constant-track resource may be bound.
 * The native GU sampler reads these descriptors on every sample. This avoids
 * reblending already compensated world poses in the GU animation player.
 * Resource ownership and native full-pose scheduling remain adapter duties.
 */
static int pose_write_world(const Bone*world,uint32_t*tracks,unsigned count){
 if(!world||count!=144)return 0;
 for(int j=0;j<48;j++)for(int k=0;k<3;k++){
  uint32_t *t=tracks+(j*3+k)*9;
  uint32_t expected=(k==0?2u:1u)|((uint32_t)k<<8)|((uint32_t)pose_bone_ids[j]<<24);
  if(t[0]!=expected||t[1]!=0x3f800000||t[2]||t[3]||t[8])return 0;
 }
 for(int j=0;j<48;j++){
  const Bone*w=&world[j];float q[4];quaternion(w->q,q);
  for(int k=0;k<3;k++){
   float *to=(float*)(tracks+(j*3+k)*9+4);
   for(int v=0;v<4;v++)to[v]=k==0?q[v]:(v==3?1:(k==1?w->p[v]:w->scale[v]));
  }
 }
 return 1;
}
__attribute__((visibility("default"))) int entry_pose_write_tracks(Entry*s,uint32_t*tracks,unsigned count){
 Pose*p=s->pose;return p&&!p->fault&&pose_write_world(p->world,tracks,count);
}
