/* FU3/8 selected presentation, source30Hz. Data are original MIPS curve
 * samples; allocation/rendering and the private diagnostic RNG are adapters.
 * 32/33 stay at their factory world position. Only the two attached sprites
 * follow bone2. All matrices are column-major, in FU world coordinates.
 */
#include <stdint.h>
#ifndef YAMA_MIST_EXTERNAL_MATH
#include "yama_fu_storm_presentation.c"
#endif
#include "yama_mist_presentation_data.h"
typedef struct {
 uint32_t active,visible,kind,index,color;
 int32_t age;uint32_t angle;int32_t spin;float multiplier,factory_scale,rotation,rate,xyz[3],matrix[16];
} YamaMistParticle;
typedef struct {
 uint32_t active,object_active,object_age,spawns,stops;
 YamaMistParticle particles[13];
} YamaMistScene;
typedef struct {
 const float*bone;void*context;uint32_t(*random_u)(void*);float(*random_f)(void*);
} YamaMistInput;
static float ym_rad(uint32_t angle){return ysp_mul((float)(angle&65535),ysp_bits(0x38c90fdb));}
static void ym_matrix(YamaMistParticle*p,const float*scale,float angle,unsigned axis){
 float s=ysp_sin_units(ysp_units(angle)),c=ysp_cos_units(ysp_units(angle));
 float m[9]={1,0,0,0,1,0,0,0,1};
 if(axis==1){m[0]=c;m[2]=-s;m[6]=s;m[8]=c;}
 else{m[0]=c;m[1]=s;m[3]=-s;m[4]=c;}
 for(unsigned j=0;j<3;j++)for(unsigned k=0;k<4;k++)p->matrix[j*4+k]=k<3?ysp_mul(m[j*3+k],scale[k]):0.f;
 for(unsigned k=0;k<3;k++)p->matrix[12+k]=p->xyz[k];p->matrix[15]=1.f;
}
__attribute__((visibility("default"))) void yama_mist_scene_init(YamaMistScene*s){*s=(YamaMistScene){0};}
__attribute__((visibility("default"))) void yama_mist_scene_cancel(YamaMistScene*s){
 s->active=s->object_active=0;
 for(unsigned k=0;k<13;k++){if(s->particles[k].active)s->stops++;s->particles[k].active=s->particles[k].visible=0;}
}
__attribute__((visibility("default"))) int yama_mist_scene_position(YamaMistScene*s,unsigned kind,float scale,const float*xyz,const YamaMistInput*in){
 if(!s||!xyz||!in||!in->random_u||(kind!=32&&kind!=33))return 0;
 unsigned count=kind==32?1:6,start=kind==32?0:1;
 for(unsigned k=0;k<count;k++){
  YamaMistParticle*p=&s->particles[start+k];if(p->active)return 0;
  *p=(YamaMistParticle){.active=1,.kind=kind,.index=k,.age=-(int)k,.multiplier=scale,.factory_scale=scale};
  p->angle=in->random_u(in->context)&65535;
  if(kind==33){p->spin=(int)(in->random_u(in->context)&255)-128;
   p->multiplier=ysp_mul(scale,ysp_add(1.f,ysp_mul(ysp_bits(0x3a03126f),(float)(in->random_u(in->context)&1023))));}
  for(unsigned j=0;j<3;j++)p->xyz[j]=xyz[j];s->spawns++;
 }
 s->active=1;return 1;
}
__attribute__((visibility("default"))) int yama_mist_scene_object(YamaMistScene*s){
 if(!s||s->object_active)return 0;s->active=s->object_active=1;s->object_age=0;return 1;
}
static void ym_sprite(YamaMistScene*s,unsigned index,const YamaMistInput*in){
 YamaMistParticle*p=&s->particles[7+index];
 *p=(YamaMistParticle){.active=1,.kind=77,.index=index,.age=-1,.multiplier=1};
 uint32_t random=in->random_u(in->context);p->rotation=ysp_yaw_radians(random);
 if(index!=0&&index!=5){p->factory_scale=p->rotation;p->rotation=0.f;}
 /* Source consumes this spin even when the draw flags skip its Y rotation. */
 p->rate=ysp_add(1.5f,ysp_mul(1.5f,in->random_f(in->context)));float r=in->random_f(in->context);
 p->multiplier=ysp_add(1.f,ysp_mul(.1f,r));
 if(index!=0&&index!=5)for(unsigned k=0;k<3;k++)p->xyz[k]=in->bone[12+k];
 s->spawns++;
}
__attribute__((visibility("default"))) int yama_mist_scene_tick(YamaMistScene*s,const YamaMistInput*in){
 if(!s||!in||!in->bone||!in->random_u||!in->random_f)return 0;
 if(s->object_active){
  if(s->object_age==0)ym_sprite(s,0,in);
  if(s->object_age==3)for(unsigned k=1;k<5;k++)ym_sprite(s,k,in);
  if(s->object_age==4){ym_sprite(s,5,in);s->object_active=0;}
  s->object_age++;
 }
 unsigned active=s->object_active;
 for(unsigned k=0;k<13;k++){
  YamaMistParticle*p=&s->particles[k];if(!p->active)continue;p->visible=0;p->age++;
  int life=p->kind==32?7:p->kind==33?45:30;
  if(p->age>life){p->active=0;s->stops++;continue;}active=1;
  if(p->age<=(p->kind==77?-1:0))continue;
  unsigned age=(unsigned)p->age;float pos[3],scale[3];
  if(p->kind==32||p->kind==33){
   unsigned j=p->kind==32?0:2;
   for(unsigned n=0;n<3;n++){pos[n]=mist_position_curves[j+1][age][n];scale[n]=ysp_mul(mist_position_curves[j][age][n],p->multiplier);}
   if(p->kind==33){float units=ysp_units(ym_rad(p->index*0x2aaau));float sn=ysp_sin_units(units),cs=ysp_cos_units(units);
    /* Position uses the factory multiplier, not random child scale. */
    float radius=p->factory_scale;
    float x0=ysp_mul(pos[0],radius),z0=ysp_mul(pos[2],radius);
    pos[0]=ysp_add(ysp_mul(x0,cs),ysp_mul(z0,sn));pos[2]=ysp_add(ysp_mul(-x0,sn),ysp_mul(z0,cs));
    p->angle=(p->angle+p->spin)&65535;
   }
   for(unsigned n=0;n<3;n++)pos[n]=ysp_add(pos[n],p->xyz[n]);
   float anchor[3];for(unsigned n=0;n<3;n++){anchor[n]=p->xyz[n];p->xyz[n]=pos[n];}
   ym_matrix(p,scale,ym_rad(p->angle),p->kind==32?1:2);
   for(unsigned n=0;n<3;n++)p->xyz[n]=anchor[n];
   p->color=p->kind==32?mist_color_position32[age]:mist_color_position33[age];
  }else{
   unsigned index=p->index;int attached=index==0||index==5;
   for(unsigned n=0;n<3;n++){pos[n]=mist_sprite_position[index][age][n];scale[n]=mist_sprite_scale[index][age][n]*(n==1?p->multiplier:1.f);}
   float xyz[3];
   if(attached){
    for(unsigned n=0;n<3;n++){float v=0;for(unsigned j=0;j<3;j++)v=ysp_add(v,ysp_mul(in->bone[j*4+n],pos[j]));
     xyz[n]=ysp_add(ysp_mul(v,n==1?p->multiplier:1.f),in->bone[12+n]);}
   }else{
    xyz[0]=ysp_add(p->xyz[0],pos[0]);
    xyz[1]=ysp_add(p->xyz[1],ysp_mul(pos[1],p->multiplier));
    xyz[2]=ysp_add(p->xyz[2],pos[2]);
   }
   float anchor[3];for(unsigned n=0;n<3;n++){anchor[n]=p->xyz[n];p->xyz[n]=xyz[n];}
   p->rotation=ysp_add(p->rotation,p->rate);
   ym_matrix(p,scale,p->rotation,2);
   if(!attached){
    float sn=ysp_sin_units(ysp_units(p->factory_scale)),cs=ysp_cos_units(ysp_units(p->factory_scale));
    for(unsigned j=0;j<3;j++){
     float x=p->matrix[j*4],y=p->matrix[j*4+1];
     p->matrix[j*4]=ysp_add(ysp_mul(cs,x),ysp_mul(-sn,y));
     p->matrix[j*4+1]=ysp_add(ysp_mul(sn,x),ysp_mul(cs,y));
    }
   }
   for(unsigned n=0;n<3;n++)p->xyz[n]=anchor[n];p->color=mist_sprite_color[index][age];
  }
  p->visible=1;
 }
 s->active=active;return 1;
}
