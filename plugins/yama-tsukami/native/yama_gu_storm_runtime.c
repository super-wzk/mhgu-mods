/* Opt-in runtime assembly unit. Game module supplies actor/source-tick inputs;
 * no combat hooks are armed merely by compiling this unit. Resources are shared
 * within this unit and remain retained until ALL systems and native children
 * drain. Owner slots must be zero-initialized and generation changes explicit.
 */
#include "yama_gu_storm_system.c"
extern unsigned yama_fx_ready(unsigned bank);
#define YST_OWNERS 4u
static YamaStormSystem yst_systems[YST_OWNERS];
static uint32_t yst_closing[YST_OWNERS];
YSR_API int yama_storm_runtime_poll(void){
 return yama_fx_ready(1);
}
static YamaStormSystem*yst_find(uint32_t owner,uint32_t generation){
 for(unsigned k=0;k<YST_OWNERS;k++)if(yst_systems[k].owner==owner&&yst_systems[k].generation==generation)return &yst_systems[k];
 return 0;
}
YSR_API uint32_t yama_storm_runtime_open(uint32_t owner,uint32_t generation){
 const uint32_t handle=1;
 if(!owner||!generation||!handle)return 0;
 YamaStormSystem*s=yst_find(owner,generation);
 if(s)return !s->fault;
 for(unsigned k=0;k<YST_OWNERS;k++)if(!yst_systems[k].owner||
    (yst_systems[k].owner==owner&&yama_storm_system_drained(&yst_systems[k])))
  {yst_closing[k]=0;return yama_storm_system_init(&yst_systems[k],owner,generation,handle);}
 return 0;
}
YSR_API uint32_t yama_storm_runtime_billboard(uint32_t owner,uint32_t generation){
 YamaStormSystem*s=yst_find(owner,generation);if(!s||s->fault)return 0;
 s->draw_camera=1;return 1;
}
YSR_API uint32_t yama_storm_runtime_spawn(uint32_t owner,uint32_t generation){
 YamaStormSystem*s=yst_find(owner,generation);return s?yama_storm_system_spawn(s):0;
}
YSR_API uint32_t yama_storm_runtime_tick(uint32_t owner,uint32_t generation,const YamaStormSceneInput*input){
 YamaStormSystem*s=yst_find(owner,generation);return s?yama_storm_system_tick(s,input):0;
}
YSR_API void yama_storm_runtime_cancel(uint32_t owner,uint32_t generation){
 YamaStormSystem*s=yst_find(owner,generation);if(s)yama_storm_system_cancel(s);
}
YSR_API uint32_t yama_storm_runtime_release(void){
 for(unsigned k=0;k<YST_OWNERS;k++)if(yst_systems[k].owner){
  if(!yama_storm_system_drained(&yst_systems[k]))return 0;
 }
 for(unsigned k=0;k<YST_OWNERS;k++)yst_systems[k]=(YamaStormSystem){0};
 for(unsigned k=0;k<YST_OWNERS;k++)yst_closing[k]=0;
 return 1;
}
/* Called AFTER native destructors return. Pre-dtor identity notification alone
 * is not permission to unregister a PEL still used by the native teardown. */
YSR_API void yama_storm_runtime_retired_complete(void){
 for(unsigned k=0;k<YSR_CAPACITY;k++)if(ysr_live(&ysr_slots[k]))return;
 for(unsigned k=0;k<YST_OWNERS;k++)if(yst_systems[k].owner){
  if(!yst_closing[k]||!yama_storm_system_drained(&yst_systems[k]))return;
 }
 yama_storm_runtime_release();
}
YSR_API void yama_storm_runtime_detach(uint32_t owner,uint32_t generation){
 YamaStormSystem*s=yst_find(owner,generation);
 if(s){
  yama_storm_system_cancel(s);
  yama_storm_scene_init(&s->scene);
  yst_closing[s-yst_systems]=1;
 }
 yama_storm_runtime_retired_complete();
}
