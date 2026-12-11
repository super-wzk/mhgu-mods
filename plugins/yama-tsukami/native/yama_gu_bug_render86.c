/* Source movement remains30Hz. Interpolate the final native MODEL root only,
 * then restore it after native skeletal FK. Neither body coordinates nor FU
 * feedback, collision, decisions, lifetime or attack clocks are rewritten. */
typedef struct {
 uint32_t actor,identity,ready,previous_yaw,submissions;
 float previous_xyz[3];
} YamaBugRender86;
static YamaBugRender86 bug_render86[CAPACITY][4];
EXPORT const YamaBugRender86*m86_bug_render(void){return &bug_render86[0][0];}
EXPORT unsigned m86_bug_render_size(void){return sizeof(YamaBugRender86);}
static void bug_render86_capture(YamaGuBugLife*s){
 for(unsigned j=0;j<CAPACITY;j++)for(unsigned k=0;k<4;k++)if(s==&bug_lives[j][k]){
  YamaBugRender86*r=&bug_render86[j][k];r->actor=s->actor;r->identity=s->identity;r->ready=1;
  r->previous_yaw=*(uint32_t*)(s->source+0x1f4);
  for(unsigned q=0;q<3;q++)r->previous_xyz[q]=ye_f(s->source,0x200+4*q);
  return;
 }
}
EXPORT void m86_bug_root_begin(uint32_t actor,uint32_t*backup){
 backup[16]=0;
 for(unsigned j=0;j<CAPACITY;j++)for(unsigned k=0;k<4;k++){
  YamaGuBugs*n=&bug_states[j].native;YamaGuBugLife*s=&bug_lives[j][k];
  YamaGuBugAi*c=&bug_ai_states[j][k];YamaBugRender86*r=&bug_render86[j][k];
  if(actor!=r->actor||!r->ready||r->identity!=s->identity||s->exiting||
     !c->active||c->fault||s->spawn_anchor!=3||!ygb_stable(n)||!ygb_actor(n,k)||
     ygb8(actor+0x73e5)||ygb8(actor+0x73e0)!=3||ygb8(actor+0x73e1)!=3||
     (int32_t)ygb32(s->body+0x370)<=0||ygb16(s->body+0x3ae))continue;
  float*m=(float*)(uintptr_t)(actor+0xb0);
  for(unsigned q=0;q<16;q++)backup[q]=((uint32_t*)m)[q];backup[16]=1;
  float t=c->credit;if(t<0.f)t=0.f;if(t>1.f)t=1.f;
  unsigned yaw=*(uint32_t*)(s->source+0x1f4)&65535u;
  int change=(int)((yaw-r->previous_yaw+32768u)&65535u)-32768;
  float delta=-(float)change*(1.f-t)*0.00009587380255199969f;
  float ss=sn(delta),cc=cs(delta);
  for(unsigned q=0;q<3;q++){
   float x=m[4*q],z=m[4*q+2];m[4*q]=cc*x+ss*z;m[4*q+2]=-ss*x+cc*z;
  }
  for(unsigned q=0;q<3;q++)m[12+q]+=(r->previous_xyz[q]-ye_f(s->source,0x200+4*q))*(1.f-t);
  r->submissions++;return;
 }
}
EXPORT void m86_bug_root_end(uint32_t actor,const uint32_t*backup){
 if(backup[16])for(unsigned q=0;q<16;q++)*(uint32_t*)(uintptr_t)(actor+0xb0+4*q)=backup[q];
}
