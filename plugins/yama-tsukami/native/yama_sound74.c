/* FU09D21C58 sound events on the same source clock as attacks/recovery.
 * Uses GU's native owner request slot and positional sound service, as the
 * 4U Gogmazios port does. No replacement sound manager or crab wave aliases.
 * Audio RNG is separate from combat RNG; shared PSP stream identity differs.
 */
#include "yama_sound74_table.h"
typedef struct {
 uint32_t actor,generation,ticks,events,submitted,unavailable,rng,last_id,last_clip;
 float last_frame;
} YamaSound74;
static YamaSound74 sound74_states[CAPACITY];
EXPORT const YamaSound74*m74_sounds(void){return sound74_states;}
EXPORT unsigned m74_sound_size(void){return sizeof(YamaSound74);}
EXPORT int m74_sound_cross(float pos,float speed,float loop,float end,unsigned flags,int mode,float event){
 if(mode)return 0;
 float next=pos+speed;int wrapped=0;
 if(next>end){if(flags&2u){next=loop+(next-end);wrapped=1;}else next=end;}
 return event>=pos&&(wrapped?next<end:event<next);
}
static void sound74_tick(Instance*i){
 YamaSound74*s=&sound74_states[i-runtime.instances];
 if(s->generation!=i->generation)*s=(YamaSound74){.actor=i->actor,.generation=i->generation,.rng=0x58f074u^i->generation};
 Entry*e=&i->entry;Clock*c=&e->ch[0];s->ticks++;
 if(c->slot<0||c->slot>=(int)(sizeof(recovery_slots)/sizeof(recovery_slots[0])))return;
 unsigned clip=recovery_slots[c->slot];s->last_clip=clip;s->last_frame=c->pos;
 uint32_t manager=read32(MAIN+0x1896f5c);
 for(unsigned n=0;n<sizeof(yama_sound_events74)/sizeof(yama_sound_events74[0]);n++){
  const YamaSoundEvent74*v=&yama_sound_events74[n];if(v->clip!=clip)continue;
  unsigned id=v->id0;
  if(v->weight0!=8){s->rng=s->rng*1664525u+1013904223u;unsigned r=(s->rng>>16)&7u;
   if(r>=v->weight0){if(r>=v->weight0+v->weight1)continue;id=v->id1;}}
  /*09ACB620/988: event2 alone is multiplied by actor speed4B0. */
  float time=v->frame==2?2.f*e->speed_factor:(float)v->frame;
  if(id==65535||!m74_sound_cross(c->pos,c->speed,c->loop,c->end,c->flags,c->mode,time))continue;
  s->events++;s->last_id=id;
  if(!manager){s->unavailable++;continue;}
  entry_pose_compose(e);
  float p[3],angle=(e->yaw&65535)*0.00009587380255199969f,ss=sn(angle),cc=cs(angle);
  unsigned bone=v->joint<48?v->joint:0;const Bone*b=&i->pose.world[bone];
  p[0]=e->xyz[0]+cc*b->p[0]+ss*b->p[2]-10110.f;
  p[1]=e->xyz[1]+b->p[1];p[2]=e->xyz[2]-ss*b->p[0]+cc*b->p[2]-9809.f;
  ((void(*)(uint32_t,unsigned,uint32_t,const float*,unsigned,int32_t))(MAIN+0x4efb98))
   (manager,id,i->actor,p,byte(i->actor+0x1054),-2);
  s->submitted++;
 }
}
