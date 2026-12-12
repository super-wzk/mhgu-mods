/* Source common-bank dust74. Its factory pose is captured once; the FU camera
 * basis is supplied by the existing native billboard transport each draw.
 * Independent PEL lease: never borrow mist/storm registration indices. */
#include "yama_ground_dust_data.h"
typedef struct {uint32_t token,stopping,kind,child,age,yaw;float xyz[3];} M2DustParticle;
typedef struct {
 uint32_t actor,generation,ready,fault,events,missed,ticks,closing,published;
 M2DustParticle particles[12];
} M2Dust;
static M2Dust dust_states[CAPACITY];
EXPORT const M2Dust*m2_dust_state(void){return dust_states;}
EXPORT unsigned m2_dust_size(void){return sizeof(M2Dust);}
static M2Dust*dust_for(Instance*i){return &dust_states[i-runtime.instances];}
static void dust_created(Instance*i){*dust_for(i)=(M2Dust){.actor=i->actor,.generation=i->generation};}
static void dust_cancel(Instance*i){
 M2Dust*c=dust_for(i);
 for(unsigned k=0;k<12;k++){
  M2DustParticle*p=&c->particles[k];p->age=1000;
  if(p->token&&!p->stopping){yama_storm_native_stop(p->token);p->stopping=1;}
 }
}
static void dust_detach(Instance*i){dust_for(i)->closing=1;dust_cancel(i);}
static void dust_poll(Instance*i){
 M2Dust*c=dust_for(i);if(c->ready||c->fault||c->closing)return;
 c->ready=yama_fx_ready(4);
}
static int dust_event(Instance*i,unsigned kind,float scale,const float*xyz){
 M2Dust*c=dust_for(i);c->events++;unsigned type=kind==11?0:kind==19?1:2;
 if((kind!=11&&kind!=19&&kind!=3)||scale!=(type==2?10.f:4.f)){c->fault=2;return 0;}
 if(!c->ready||c->fault||c->closing){c->missed++;return 1;}
 if(byte(i->actor+0x1054)!=7)return 1;
 unsigned free=0;for(unsigned k=0;k<12;k++)if(!c->particles[k].token&&c->particles[k].age==0)free++;
 if(free<dust_children[type]){c->missed++;return 1;}
 for(unsigned j=0;j<dust_children[type];j++)for(unsigned k=0;k<12;k++){
  M2DustParticle*p=&c->particles[k];if(p->token||p->age)continue;
  *p=(M2DustParticle){.kind=type,.child=j,.age=1,.yaw=i->entry.yaw};
  for(unsigned n=0;n<3;n++)p->xyz[n]=xyz[n];break;
 }
 return 1;
}
static void dust_source_tick(Instance*i){
 M2Dust*c=dust_for(i);if(!c->ready||c->closing)return;c->ticks++;
 for(unsigned k=0;k<12;k++){
  M2DustParticle*p=&c->particles[k];if(!p->age)continue;
  unsigned age=p->age-1;int end=age>=dust_life[p->kind]||c->fault;
  const YamaDustSample*q=end?0:&dust_samples[p->kind][age][p->child];
  if(p->token&&(end||!q->visible||p->stopping)){
   if(!p->stopping){yama_storm_native_stop(p->token);p->stopping=1;}
   if(!ysr_token(p->token))p->token=p->stopping=0;
  }
  if(end){if(!p->token)*p=(M2DustParticle){0};continue;}
  if(q->visible&&!p->stopping){
   if(!p->token){
    uint32_t token=ysr_latest_token+1;
    if(!token||!yama_storm_native_create(i->actor,i->generation,token,1,4)){c->fault=3;dust_cancel(i);return;}
    p->token=token;
   }
   float m[16]={0};m[0]=q->v[0];m[1]=q->v[1];m[4]=q->v[2];m[5]=q->v[3];m[10]=q->v[4];m[15]=1.f;
   float angle=(p->yaw&65535u)*0.00009587380255199969f,ss=sn(angle),cc=cs(angle);
   float x=q->v[5],z=q->v[7];if(p->kind==2){ss=0.f;cc=1.f;}
   m[12]=p->xyz[0]+cc*x+ss*z-10110.f;m[13]=p->xyz[1]+q->v[6];m[14]=p->xyz[2]-ss*x+cc*z-9809.f;
   if(!yama_storm_render_publish_billboard(p->token,i->generation,m,q->color)){c->fault=4;dust_cancel(i);return;}
   c->published++;
  }
  p->age++;
 }
}
