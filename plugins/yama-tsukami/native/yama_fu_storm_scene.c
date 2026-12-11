/* FU-scoped storm object manager projection. The caller supplies ONE source
 * tick after actor update (09A62868), never a GU render tick. 09C2D3E0 traverses
 * newest-first via +4; factories prepend, so newly emitted particles start on
 * the NEXT pass. Initializers execute their first update in that pass.
 * Source retirement (hide, then next-pass unlink) is independent of GU native
 * effect destruction. This unit owns no GU object/resource pointers.
 */
#include "yama_fu_storm_timeline.c"
#include "yama_fu_storm_particle.c"
#define YSS_API __attribute__((visibility("default")))
#define YSS_CAPACITY 32u
#define YSS_NONE YSS_CAPACITY
typedef struct {
 uint32_t token,kind,phase,next,visible,color;
 uint32_t body[32];
 YamaStormParticle particle;
 YamaStormEmission emission;
 float matrix[16];
} YamaStormSceneObject;
typedef struct {
 uint32_t head,next_token,ticks,created,retired,fault;
 YamaStormSceneObject objects[YSS_CAPACITY];
} YamaStormScene;
typedef struct {
 uint32_t animation;int32_t yaw;
 float bone[4],bone_matrix[16],camera[16];
 void*random_context;
 uint32_t(*random_u)(void*);
 float(*random_f)(void*);
} YamaStormSceneInput;
YSS_API uint32_t yama_storm_scene_size(void){return sizeof(YamaStormScene);}
YSS_API void yama_storm_scene_init(YamaStormScene*s){
 *s=(YamaStormScene){0};s->head=YSS_NONE;
}
static YamaStormSceneObject*yss_allocate(YamaStormScene*s,unsigned kind){
 if(s->fault)return 0;
 if(s->next_token==0xffffffffu){s->fault=2;return 0;}
 for(unsigned k=0;k<YSS_CAPACITY;k++)if(!s->objects[k].token){
  YamaStormSceneObject*p=&s->objects[k];
  *p=(YamaStormSceneObject){.token=++s->next_token,.kind=kind,.next=s->head};
  s->head=k;s->created++;return p;
 }
 s->fault=1;return 0; /* report exhaustion; never evict a live native effect */
}
YSS_API uint32_t yama_storm_scene_spawn(YamaStormScene*s){
 YamaStormSceneObject*p=yss_allocate(s,0);return p?p->token:0;
}
static void yss_unlink(YamaStormScene*s,unsigned index){
 uint32_t*link=&s->head;
 while(*link!=YSS_NONE){
  YamaStormSceneObject*p=&s->objects[*link];
  if(*link==index){*link=p->next;*p=(YamaStormSceneObject){0};s->retired++;return;}
  link=&p->next;
 }
}
YSS_API void yama_storm_scene_tick(YamaStormScene*s,const YamaStormSceneInput*in){
 if(s->fault)return;
 if(!in||!in->random_u||!in->random_f){s->fault=3;return;}
 uint32_t index=s->head;
 while(index!=YSS_NONE){
  YamaStormSceneObject*p=&s->objects[index];uint32_t next=p->next;
  if(p->phase==2){yss_unlink(s,index);index=next;continue;}
  if(p->kind==0){
   uint8_t*b=(uint8_t*)p->body;
   if(p->phase==0){
    *(uint16_t*)(b+0x62)=(uint16_t)in->animation;
    *(uint32_t*)(b+0x48)=0x11;p->phase=1;
   }
   YamaStormFrame frame;yama_storm_tick(b,in->animation,&frame);
   if(frame.retire){p->visible=0;p->phase=2;}
   else{
    /* Native body update emits before increment/draw; constructor parameters
     * are evaluated now, but particle initialization waits for next traversal. */
    for(unsigned bit=0;bit<2;bit++)if(frame.emit_mask&(1u<<bit)){
     unsigned life=bit?13:15;
     uint32_t ru=in->random_u(in->random_context);float rf=in->random_f(in->random_context);
     YamaStormSceneObject*q=yss_allocate(s,1);if(!q)return;
     yama_storm_emission(life,ru,rf,&q->emission);q->particle.life=life;
    }
    YamaStormPresentation draw;
    yama_storm_presentation(in->yaw,*(uint16_t*)(b+0x64),in->bone,frame.scale,&draw);
    for(unsigned k=0;k<16;k++)p->matrix[k]=draw.matrix[k];
    p->visible=1;p->color=frame.color;
   }
  }else{
   if(p->phase==0){
    yama_storm_particle_init(&p->particle,p->particle.life,&p->emission);p->phase=1;
   }
   yama_storm_particle_tick(&p->particle,in->bone,in->bone_matrix);
   if(!p->particle.active){p->phase=2;p->visible=0;}
   else{
    yama_storm_particle_draw(&p->particle,in->camera,p->matrix);
    p->color=p->particle.color;p->visible=1;
   }
  }
  index=next;
 }
 s->ticks++;
}
/* Explicit teardown policy, not FU attack-selection logic. Caller must stop
 * GU instances by their saved tokens, and await parent AND child retirement. */
YSS_API void yama_storm_scene_cancel(YamaStormScene*s){
 for(unsigned k=0;k<YSS_CAPACITY;k++)if(s->objects[k].token){
  s->objects[k]=(YamaStormSceneObject){0};s->retired++;
 }
 s->head=YSS_NONE;
}
