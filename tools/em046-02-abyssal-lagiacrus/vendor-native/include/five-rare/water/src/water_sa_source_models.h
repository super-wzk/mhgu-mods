/* Eight named 3U items whose GU re-export changed the mesh/binds. Keep the
 * native equipment object, attachment owner and contact joint IDs; replace
 * its resource using the real uModel setter939DA4. Land restores that same
 * object's original resource, not another weapon object or a drawn proxy. */
#include <stdio.h>
#include "../build/weapon-switchaxe/water_sa_source_models.h"
static uint32_t sa_source_resources[sizeof water_sa_source_models/sizeof water_sa_source_models[0]];
static struct {uint32_t actor,model,original;unsigned index;} sa_source_owners[4];
static void water_sa_source_models_prewarm(void) {
 for(unsigned i=0;i<sizeof sa_source_resources/sizeof sa_source_resources[0];i++)
  if(!sa_source_resources[i])sa_source_resources[i]=water_sa_audio_load(MAIN+0x21251c8,water_sa_source_models[i].resource);
}
static unsigned water_sa_source_model_index(uint32_t resource) {
 const char *path=(const char*)(GB+resource+8),*name=path;
 for(unsigned i=0;i<64 && path[i];i++)if(path[i]=='\\' || path[i]=='/')name=path+i+1;
 for(unsigned i=0;i<sizeof sa_source_resources/sizeof sa_source_resources[0];i++) {
  char native[16];snprintf(native,sizeof native,"axe%03u",water_sa_source_models[i].host);
  if(!strcmp(name,native))return i;
 }
 return ~0u;
}
static bool water_sa_source_model_set(uint32_t model,uint32_t resource) {
 uint32_t r=0;
 /* 939DA4 rebuilds the bone array when descriptors change and clears +4
  * even when it can reuse the allocation. These weak callback owners are
  * native equipment objects, not resource-owned bones. Preserve them by
  * semantic joint ID, never by array index or an old bone pointer. */
 uint32_t callbacks[256]={0},bones=read32(model+0x494);
 for(unsigned i=0;bones && i<u32(model+0x490);i++)
  callbacks[u8(bones+i*0xa0+0x93)]=read32(bones+i*0xa0+4);
 if(!invoke(0x939da4,model,resource,0,0,&r) || read32(model+0xf0)!=resource)return false;
 bones=read32(model+0x494);
 for(unsigned i=0;bones && i<u32(model+0x490);i++)
  put32(bones+i*0xa0+4,callbacks[u8(bones+i*0xa0+0x93)]);
 /* Setter sorted with cleared callbacks. Refresh the original ancestor
  * callback flags/order after restoring those owners (94F4D4). */
 if(bones && !invoke(0x94f4d4,model,0,0,0,&r))return false;
 /* Same cloned-material initialization as accepted AW12/LANCE. */
 uint32_t materials=read32(model+0xf8);
 for(unsigned i=0;i<u32(model+0xfc);i++) {
  uint32_t mat=read32(materials+4*i),set=mat?read32(mat+116):0;
  for(unsigned slot=0;set && slot<4;slot++) {
   uint32_t index=read32(mat+80+8*slot);
   if(index!=UINT16_MAX)invoke(0xb0cab0,mat,slot,index,0,&r);
  }
 }
 return true;
}
static void water_sa_source_models_forget(uint32_t actor,bool restore) {
 for(unsigned i=0;i<4;i++) {
  typeof(sa_source_owners[0])*o=&sa_source_owners[i];
  if(!o->actor || (actor && o->actor!=actor))continue;
  uint32_t r=0;
  if(restore && read32(o->actor+0x23a0)==o->model &&
     read32(o->model+0xf0)==sa_source_resources[o->index])
   (void)water_sa_source_model_set(o->model,o->original);
  invoke(0x887660,o->original,0,0,0,&r);memset(o,0,sizeof *o);
 }
}
static bool water_sa_model_water(uint32_t actor) {
 bool local=actor==s.actor && s.actor_valid && !s.fault &&
  u8(actor+0x1054)==s.area && (s.swimming || s.reaction_pending || s.hurt_active || sa.public_active);
 return (local || water_sa_net_remote(actor)) && water_sa_type(actor);
}
static void water_sa_source_models_tick(uint32_t actor) {
 bool water=water_sa_model_water(actor);
 uint32_t model=read32(actor+0x23a0),resource=model?read32(model+0xf0):0;
 for(unsigned i=0;i<4;i++)if(sa_source_owners[i].actor==actor) {
  typeof(sa_source_owners[0])*o=&sa_source_owners[i];
  if(!water || o->model!=model || resource!=sa_source_resources[o->index])
   water_sa_source_models_forget(actor,true);
  else return;
 }
 if(!water || !resource || !span(resource+8,64))return;
 unsigned index=water_sa_source_model_index(resource);
 if(index==~0u || !sa_source_resources[index])return;
 unsigned slot=0;while(slot<4 && sa_source_owners[slot].actor)slot++;
 if(slot==4)return;
 uint32_t r=0;
 if(!invoke(0x887648,resource,0,0,0,&r))return;
 if(water_sa_source_model_set(model,sa_source_resources[index]))
  sa_source_owners[slot]=(typeof(sa_source_owners[slot])){actor,model,resource,index};
 else invoke(0x887660,resource,0,0,0,&r);
}
static bool water_sa_source_model_variant(uint32_t resource,unsigned *variant) {
 for(unsigned i=0;i<sizeof sa_source_resources/sizeof sa_source_resources[0];i++)
  if(resource && resource==sa_source_resources[i]){*variant=water_sa_source_models[i].variant;return true;}
 return false;
}
