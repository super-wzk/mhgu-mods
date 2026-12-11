/* Source-scoped 09CB00A0 secondary storm object, flags120F/110D, mesh2,
 * lifetimes13/15. Factory supplies zero X/Y rotation and zero base Euler.
 * Position follows full bone2 orientation; drawing uses camera basis (billboard).
 * Camera input is a render transform, not a request to move the hunter camera.
 */
#include "yama_fu_storm_presentation.c"
typedef struct {
 int32_t age;uint32_t life,active;float rotation,spin,scale,position[4];uint32_t color;
} YamaStormParticle;
static float ysp_lerp(float a,float b,float t){return ysp_add(a,ysp_mul(t,ysp_add(b,-a)));}
__attribute__((visibility("default"))) int yama_storm_particle_init(YamaStormParticle*p,unsigned life,const YamaStormEmission*e){
 *p=(YamaStormParticle){0};if(life!=13&&life!=15)return 0;
 p->age=-1;p->life=life;p->active=1;p->rotation=e->rotation[2];p->spin=e->spin[2];return 1;
}
__attribute__((visibility("default"))) void yama_storm_particle_tick(YamaStormParticle*p,const float*bone2,const float*matrix){
 if(!p->active)return;
 p->age=(int16_t)(uint16_t)(p->age+1);
 if(p->age>(int)p->life){p->active=0;return;}
 unsigned age=(unsigned)p->age;float t;
 p->rotation=ysp_add(p->rotation,p->spin);
 float sy0=p->life==15?2.f:1.8f,sy1=p->life==15?1.8f:1.6f,sy2=p->life==15?1.2f:1.f;
 float y1=p->life==15?-200.f:-150.f,z0=p->life==15?2500.f:2000.f,z1=p->life==15?2200.f:1700.f,z2=p->life==15?1500.f:1300.f;
 float local[3];local[0]=0.f;
 if(age<=5){t=(float)age/5.f;p->scale=ysp_lerp(sy0,sy1,t);local[1]=ysp_lerp(-300.f,y1,t);local[2]=ysp_lerp(z0,z1,t);}
 else{t=(float)(age-5)/(float)(p->life-5);p->scale=ysp_lerp(sy1,sy2,t);local[1]=ysp_lerp(y1,0.f,t);local[2]=ysp_lerp(z1,z2,t);}
 for(unsigned k=0;k<3;k++){
  float v=0.f;for(unsigned j=0;j<3;j++)v=ysp_add(v,ysp_mul(matrix[j*4+k],local[j]));
  p->position[k]=ysp_add(v,bone2[k]);
 }
 p->position[3]=bone2[3];
 unsigned middle=p->life==15?8:7;int a,b;
 if(age<=2){a=48;b=255;t=(float)age/2.f;}
 else if(age<=middle){a=255;b=160;t=(float)(age-2)/(float)(middle-2);}
 else{a=160;b=0;t=(float)(age-middle)/(float)(p->life-middle);}
 unsigned alpha=(unsigned)(a+(int)ysp_mul(t,(float)(b-a)));
 p->color=(p->life==15?0xc8e0e0u:0xb8d0d0u)|(alpha<<24);
}
__attribute__((visibility("default"))) void yama_storm_particle_draw(const YamaStormParticle*p,const float*camera,float*out){
 float t=ysp_units(p->rotation),s=ysp_sin_units(t),c=ysp_cos_units(t);
 float v[9]={ysp_mul(c,p->scale),ysp_mul(s,p->scale),0.f,
             ysp_mul(-s,p->scale),ysp_mul(c,p->scale),0.f,0.f,0.f,p->scale};
 for(unsigned j=0;j<3;j++){
  for(unsigned k=0;k<3;k++){
   float acc=0.f;for(unsigned n=0;n<3;n++)acc=ysp_add(acc,ysp_mul(v[j*3+n],camera[n*4+k]));
   out[j*4+k]=acc;
  }out[j*4+3]=0.f;
 }
 for(unsigned k=0;k<3;k++)out[12+k]=p->position[k];out[15]=1.f;
}
