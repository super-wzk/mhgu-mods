/* Source secondary effects -> private GU carriers. Include after projectile_runtime.c.
 * Caller zero-initializes storage before first begin, owns one dispatch per step,
 * and supplies current inverse
 * view, source position, RNG and source-to-GU world transform explicitly.
 * Production scheduling is in projectile_secondary_manager.c.
 */
#ifndef SHEN_SECONDARY_RUNTIME_IMPL
#define SHEN_SECONDARY_RUNTIME_IMPL
#include "fu_projectile_trail.c"
#include "fu_projectile_trail_draw.c"
#include "fu_projectile_impact1.c"
#include "fu_projectile_impact1_draw.c"
#include "fu_projectile_impact_b.c"
#include "fu_projectile_impact_b_draw.c"
#include "fu_projectile_impact11.c"
#include "fu_projectile_impact11_draw.c"
typedef struct {
 unsigned kind,owner;float scale,position[4],unit,origin[3];unsigned random[15];
 ShenTrail27Direction direction;
} ShenSecondarySeed; /* kind:27=trail,1/4/9/11=contact local types */
typedef struct {
 unsigned active,error,owner,kind,count,tokens[3],steps;
 float unit,origin[3];ShenTrail27Direction direction;
 union {ShenTrail27 trail;ShenImpact1 one;ShenImpactB b;ShenImpact11 eleven;} source;
} ShenSecondary;
unsigned shen_secondary_size(void){return sizeof(ShenSecondary);}
void shen_secondary_stop(void*state){
 ShenSecondary*s=state;if(!s)return;
 for(unsigned i=0;i<3;i++)if(s->tokens[i]){pv_stop(s->tokens[i]);s->tokens[i]=0;}
 s->active=0;
}
unsigned shen_secondary_begin(void*state,const ShenSecondarySeed*in){
 ShenSecondary*s=state;if(!s||s->active||!in||!in->owner||!ysr_finite(in->scale)||!(in->scale>0)||
  !ysr_finite(in->unit)||!(in->unit>0))return 0;
 *s=(ShenSecondary){0};s->owner=in->owner;s->kind=in->kind;s->unit=in->unit;
 for(unsigned j=0;j<3;j++)s->origin[j]=in->origin[j];s->direction=in->direction;
 if(in->kind==27){
  ShenTrail27Seed seed={0};for(unsigned j=0;j<4;j++)seed.position[j]=in->position[j];
  seed.scale=in->scale;for(unsigned j=0;j<3;j++)seed.random[j]=in->random[j];
  shen_trail27_init(&s->source.trail,&seed);s->count=1;
 }else if(in->kind==1){
  ShenImpact1Seed seed={0};for(unsigned j=0;j<4;j++)seed.position[j]=in->position[j];
  seed.scale=in->scale;for(unsigned j=0;j<13;j++)seed.random[j]=in->random[j];
  shen_impact1_init(&s->source.one,&seed);s->count=3;
 }else if(in->kind==4||in->kind==9){
  ShenImpactBSeed seed={0};for(unsigned j=0;j<4;j++)seed.position[j]=in->position[j];
  seed.scale=in->scale;seed.kind=in->kind;for(unsigned j=0;j<15;j++)seed.random[j]=in->random[j];
  shen_impact_b_init(&s->source.b,&seed);s->count=in->kind==4?3:2;
 }else if(in->kind==11){
  ShenImpact11Seed seed={0};for(unsigned j=0;j<4;j++)seed.position[j]=in->position[j];seed.scale=in->scale;
  shen_impact11_init(&s->source.eleven,&seed);s->count=2;
 }else return 0;
 s->active=1;return 1;
}
unsigned shen_secondary_step(void*state,const float*camera){
 ShenSecondary*s=state;if(!s||!s->active)return 0;
 if(!camera)goto failed;for(unsigned j=0;j<16;j++)if(!ysr_finite(camera[j]))goto failed;
 unsigned mask,phase;
 if(s->kind==27){mask=shen_trail27_step(&s->source.trail,&s->direction);phase=s->source.trail.phase;}
 else if(s->kind==1){mask=shen_impact1_step(&s->source.one,camera);phase=s->source.one.phase;}
 else if(s->kind==11){mask=shen_impact11_step(&s->source.eleven);phase=s->source.eleven.phase;}
 else{mask=shen_impact_b_step(&s->source.b,camera);phase=s->source.b.phase;}
 s->steps++;
 for(unsigned i=0;i<s->count;i++){
  if(!(mask&(1u<<i))){if(s->tokens[i])pv_stop(s->tokens[i]);s->tokens[i]=0;continue;}
  ShenProjectileDraw p;const float*pos;
  if(s->kind==27){shen_trail27_draw_parameters(s->source.trail.child,&p);pos=(const float*)(s->source.trail.child+0x30);}
  else if(s->kind==1){shen_impact1_draw_parameters(s->source.one.child[i],&p);pos=s->source.one.world[i];}
  else if(s->kind==11){shen_impact11_draw_parameters(s->source.eleven.child[i],&p);pos=(const float*)(s->source.eleven.child[i]+0x20);}
  else{ShenImpactBDrawInput in={s->kind,s->source.b.scale};shen_impact_b_draw_parameters(s->source.b.child[i],&in,&p);pos=s->source.b.world[i];}
  if(!p.supported||p.depth_write)goto failed;
  ShenProjectileTransform t={0};float matrix[16];
  for(unsigned j=0;j<3;j++){
   t.position[j]=pos[j]*s->unit+s->origin[j];p.scale[j]*=s->unit;
   t.trig[2*j]=((PvTrig)(SHEN_GAME_BASE+0x13efde8))(p.angles[j]);
   t.trig[2*j+1]=((PvTrig)(SHEN_GAME_BASE+0x13efdf4))(p.angles[j]);
  }
  for(unsigned j=0;j<4;j++)t.camera[5*j]=1.f;
  shen_projectile_draw_matrix(&p,&t,matrix);
  if(s->tokens[i] && !shen_fx_publish(s->tokens[i],matrix,p.color,p.uv,p.billboard))
   s->tokens[i]=0;
  if(!s->tokens[i]) {
   unsigned id=p.mesh==35?0:p.mesh==59?1:p.mesh==74?2:p.mesh==78?3:p.mesh==81?4:p.mesh==2?5:~0u;
   if(id==~0u)goto failed;
   s->tokens[i]=shen_fx_emit(1,id,t.position);
   if(s->tokens[i])shen_fx_publish(s->tokens[i],matrix,p.color,p.uv,p.billboard);
  }
 }
 if(!phase)shen_secondary_stop(s);return s->active;
failed:
 s->error=1;shen_projectile_visual_errors++;shen_secondary_stop(s);return 0;
}
#endif
