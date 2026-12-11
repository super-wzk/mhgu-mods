/* Development integration: FU scene -> private native GU effects.
 * Explicit inputs remain: retained PEL, source tick, bone2/camera and RNG.
 * Caller owns the resource lease and native ready/destructor hooks. This is
 * NOT enabled in the installed combat module until those hooks are verified.
 */
#include "yama_fu_storm_scene.c"
#include "yama_sdk_particles.c"
typedef struct {uint32_t source_token,native_token,stopping;} YamaStormSystemLink;
typedef struct {
 uint32_t owner,generation,pel,fault,spawns,stops;
 YamaStormScene scene;
 YamaStormSystemLink links[YSR_CAPACITY];
 uint32_t draw_camera;
} YamaStormSystem;
YSR_API uint32_t yama_storm_system_size(void){return sizeof(YamaStormSystem);}
YSR_API uint32_t yama_storm_system_init(YamaStormSystem*s,uint32_t owner,uint32_t generation,uint32_t pel){
 if(!s||!owner||!generation||!pel)return 0;
 /* Reinitialization is legal only after explicit drain. */
 if(s->owner&&yama_storm_render_outstanding(s->owner,s->generation))return 0;
 *s=(YamaStormSystem){.owner=owner,.generation=generation,.pel=pel};
 yama_storm_scene_init(&s->scene);return 1;
}
YSR_API uint32_t yama_storm_system_spawn(YamaStormSystem*s){
 if(!s||!s->owner||s->fault)return 0;
 return yama_storm_scene_spawn(&s->scene);
}
static YamaStormSceneObject*yss_source(YamaStormSystem*s,uint32_t token){
 for(unsigned k=0;k<YSS_CAPACITY;k++)if(s->scene.objects[k].token==token)return &s->scene.objects[k];
 return 0;
}
static void yss_stop_link(YamaStormSystem*s,YamaStormSystemLink*l){
 if(!l->stopping){yama_storm_native_stop(l->native_token);l->stopping=1;s->stops++;}
}
static void yss_sync(YamaStormSystem*s){
 for(unsigned k=0;k<YSR_CAPACITY;k++){
  YamaStormSystemLink*l=&s->links[k];if(!l->native_token)continue;
  YamaStormSceneObject*p=yss_source(s,l->source_token);
  if(!p||p->phase==2||s->fault)yss_stop_link(s,l);
  if(!ysr_token(l->native_token)){
   /* Unexpected native loss must not silently restart a source effect. */
   if(!l->stopping){s->fault=4;yama_storm_scene_cancel(&s->scene);}
   *l=(YamaStormSystemLink){0};
  }
 }
 if(s->fault)return;
 /* Preserve source newest-first order; no random draws here. */
 for(unsigned index=s->scene.head;index!=YSS_NONE;index=s->scene.objects[index].next){
  YamaStormSceneObject*p=&s->scene.objects[index];if(p->phase==2)continue;
  YamaStormSystemLink*l=0,*empty=0;
  for(unsigned j=0;j<YSR_CAPACITY;j++){
   if(s->links[j].source_token==p->token)l=&s->links[j];
   if(!s->links[j].native_token&&!empty)empty=&s->links[j];
  }
  if(!l){
   if(!empty||ysr_latest_token==0xffffffffu){s->fault=2;return;}
   uint32_t token=ysr_latest_token+1;
   uint32_t parent=yama_storm_native_create(s->owner,s->generation,token,p->kind,s->pel);
   if(!parent){s->fault=3;return;}
   l=empty;*l=(YamaStormSystemLink){p->token,token,0};s->spawns++;
  }
  if(p->visible&&!l->stopping){
   float matrix[16];for(unsigned j=0;j<16;j++)matrix[j]=p->matrix[j];
   if(p->kind&&s->draw_camera){
    const float identity[16]={1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
    yama_storm_particle_draw(&p->particle,identity,matrix);
   }
   matrix[12]-=10110.f;matrix[14]-=9809.f;
   uint32_t ok=p->kind&&s->draw_camera?
    yama_storm_render_publish_billboard(l->native_token,s->generation,matrix,p->color):
    yama_storm_render_publish(l->native_token,s->generation,matrix,p->color);
   if(!ok){s->fault=5;return;}
  }
 }
}
YSR_API void yama_storm_system_cancel(YamaStormSystem*s){
 if(!s)return;yama_storm_scene_cancel(&s->scene);
 for(unsigned k=0;k<YSR_CAPACITY;k++)if(s->links[k].native_token)yss_stop_link(s,&s->links[k]);
}
YSR_API uint32_t yama_storm_system_tick(YamaStormSystem*s,const YamaStormSceneInput*in){
 if(!s||!s->owner)return 0;
 if(s->fault){yama_storm_system_cancel(s);return 0;}
 yama_storm_scene_tick(&s->scene,in);
 if(s->scene.fault)s->fault=1;
 yss_sync(s);
 if(s->fault){yama_storm_system_cancel(s);return 0;}
 return 1;
}
YSR_API uint32_t yama_storm_system_drained(YamaStormSystem*s){
 return s&&s->scene.head==YSS_NONE&&!yama_storm_render_outstanding(s->owner,s->generation);
}
