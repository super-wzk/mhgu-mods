/* FU camera demo24/25 uses st197 PAC entries6/7. Source ex_ev_cam_sub
 * linearly samples time=2*timer, rotates by enemy yaw, then adds enemy XYZ.
 * GU keeps its quest bookkeeping and cancellation. This adapter replaces
 * eye/target/FOV at the existing camera-output join, before look-at matrices.
 */
#include "yama_camera75_data.h"
typedef struct {
 uint32_t actor,generation,mode,time,warmup,ended,draws,native_seen;
 uint32_t camera;
 float saved_fov,written_fov;
} YamaDeathCamera75;
static YamaDeathCamera75 death_cameras75[CAPACITY];
EXPORT const YamaDeathCamera75*m75_death_cameras(void){return death_cameras75;}
EXPORT unsigned m75_death_camera_size(void){return sizeof(YamaDeathCamera75);}
static void death_camera75_request(Instance*i,unsigned mode,unsigned immediate){
 YamaDeathCamera75*s=&death_cameras75[i-runtime.instances];
 /* A skipped/finished camera is not revived by the landing tail. */
 if(immediate&&(s->generation!=i->generation||s->ended))return;
 *s=(YamaDeathCamera75){.actor=i->actor,.generation=i->generation,
  .mode=mode,.warmup=immediate?0:2,.camera=s->camera,
  .saved_fov=s->saved_fov,.written_fov=s->written_fov};
}
static void death_camera75_tick(Instance*i){
 YamaDeathCamera75*s=&death_cameras75[i-runtime.instances];
 if(s->generation!=i->generation||!s->mode||s->ended)return;
 if(s->warmup){s->warmup--;return;}
 s->time+=2;
}
/* Side-effect-free sampler is shared by renderer and source comparison. */
EXPORT unsigned m75_death_camera_sample(unsigned mode,unsigned time,float*out){
 const YamaCameraKey75*p=mode==24?camera75_24:mode==25?camera75_25:0;
 if(!p)return 0;
 while(p->time>=0&&(unsigned)p->time<time)p++;
 if(p->time<0)return 0;
 float t=0.f;const YamaCameraKey75*a=p;
 if((unsigned)p->time!=time){a=p-1;t=((float)time-a->time)/(p->time-a->time);}
 out[0]=a->fov+(p->fov-a->fov)*t;
 for(unsigned k=0;k<3;k++){
  out[1+k]=a->eye[k]+(p->eye[k]-a->eye[k])*t;
  out[4+k]=a->target[k]+(p->target[k]-a->target[k])*t;
 }
 return 1;
}
EXPORT void m76_death_camera_apply(uint32_t camera){
 uint32_t cm=read32(MAIN+0x184d750),current=cm?read32(cm+0x54):0;
 uint32_t manager=read32(MAIN+0x2126f48),hunter=manager?read32(manager+0x58):0;
 for(unsigned k=0;k<CAPACITY;k++){
  Instance*i=&runtime.instances[k];YamaDeathCamera75*s=&death_cameras75[k];
  if(s->camera==camera&&*(float*)(uintptr_t)(camera+0x3c)==s->written_fov)
   *(float*)(uintptr_t)(camera+0x3c)=s->saved_fov;
  if(camera!=current||!hunter||byte(hunter+0x1054)!=7||s->generation!=i->generation||
     !s->mode||s->ended||!death_for(i)->active||!death_scope(i))continue;
  /* GU's existing clear camera owns the skip button and normal end. */
  unsigned active=((unsigned(*)(uint32_t))(MAIN+0x1b690))(cm);
  if(!active){if(s->native_seen)s->ended=1;continue;}s->native_seen=1;
  float v[7];if(!m75_death_camera_sample(s->mode,s->time,v)){s->ended=1;continue;}
  float ss,cc;suction_root_rotation(i->entry.yaw,&ss,&cc);
  for(unsigned j=0;j<2;j++){
   float*x=v+1+3*j;float*dst=(float*)(uintptr_t)(camera+(j?0x60:0x40));
   dst[0]=cc*x[0]+ss*x[2]+i->entry.xyz[0]-10110.f;
   dst[1]=x[1]+i->entry.xyz[1];
   dst[2]=cc*x[2]-ss*x[0]+i->entry.xyz[2]-9809.f;
  }
  *(float*)(uintptr_t)(camera+0x50)=0.f;
  *(float*)(uintptr_t)(camera+0x54)=1.f;
  *(float*)(uintptr_t)(camera+0x58)=0.f;
  s->camera=camera;s->saved_fov=*(float*)(uintptr_t)(camera+0x3c);
  s->written_fov=v[0];*(float*)(uintptr_t)(camera+0x3c)=v[0];s->draws++;
 }
}
