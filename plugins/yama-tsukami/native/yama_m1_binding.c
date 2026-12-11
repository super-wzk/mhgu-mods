/* Per-actor GU constant-track ownership. Caller owns allocation/lifetime and
 * must detach BEFORE destroying the actor. No guessed HP/lifecycle offsets.
 * Use only after the original native loader and animation binder have run.
 */
#include "yama_m1_pose.c"
typedef struct {
 uint32_t actor,model,cache,generation,attached,layers;
 uint32_t original[144];
 uint32_t tracks[144][9];
} Binding;
static uint32_t read32(uint32_t p){return *(uint32_t*)(uintptr_t)p;}
static uint32_t cache_slot(const Binding*b,int j,int k){return b->cache+j*0x34+k*0x10;}
static int descriptor_ok(const uint32_t*t,int j,int k){
 uint32_t expected=(k==0?2u:1u)|((uint32_t)k<<8)|((uint32_t)pose_bone_ids[j]<<24);
 return t[0]==expected&&t[1]==0x3f800000&&!t[2]&&!t[3]&&!t[8];
}
static int owner_ok(const Binding*b,uint32_t actor,uint32_t generation){
 return b->attached&&b->actor==actor&&b->generation==generation&&
  read32(actor+0xf0)==b->model&&read32(actor+0x490)==48&&
  read32(actor+0x5e0)==b->cache&&read32(actor+0x4a4)==b->layers;
}
__attribute__((visibility("default"))) unsigned entry_binding_size(void){return sizeof(Binding);}
__attribute__((visibility("default"))) void entry_binding_init(Binding*b){
 unsigned char*p=(unsigned char*)b;for(unsigned i=0;i<sizeof(*b);i++)p[i]=0;
}
__attribute__((visibility("default"))) int entry_binding_attach(Binding*b,uint32_t actor,uint32_t generation){
 if(b->attached||!actor||!generation||read32(actor+0x490)!=48)return 0;
 uint32_t layers=read32(actor+0x4a4);
 if(layers!=1&&layers!=2)return 0;
 if(layers==2&&*(uint16_t*)(uintptr_t)(actor+0x5f4)!=0xffff)return 0;
 uint32_t model=read32(actor+0xf0),cache=read32(actor+0x5e0),remap=read32(actor+0x498);
 if(!model||!cache||!remap)return 0;
 /* Validate every cache and descriptor before changing any actor pointers. */
 for(int j=0;j<48;j++){
  if(*(uint8_t*)(uintptr_t)(remap+pose_bone_ids[j])!=j)return 0;
  for(int k=0;k<3;k++){
   uint32_t p=read32(cache+j*0x34+k*0x10);
   if(!p||!descriptor_ok((const uint32_t*)(uintptr_t)p,j,k))return 0;
  }
 }
 b->actor=actor;b->model=model;b->cache=cache;b->generation=generation;b->layers=layers;
 for(int j=0;j<48;j++)for(int k=0;k<3;k++){
  int i=j*3+k;const uint32_t*p=(const uint32_t*)(uintptr_t)read32(cache_slot(b,j,k));
  b->original[i]=(uint32_t)(uintptr_t)p;
  for(int v=0;v<9;v++)b->tracks[i][v]=p[v];
 }
 for(int j=0;j<48;j++)for(int k=0;k<3;k++)
  *(uint32_t*)(uintptr_t)cache_slot(b,j,k)=(uint32_t)(uintptr_t)b->tracks[j*3+k];
 b->attached=1;return 1;
}
static int binding_write_world(Binding*b,const Bone*world,uint32_t actor,uint32_t generation){
 if(!owner_ok(b,actor,generation))return 0;
 if(b->layers==2&&*(uint16_t*)(uintptr_t)(actor+0x5f4)!=0xffff)return 0;
 for(int j=0;j<48;j++)for(int k=0;k<3;k++)
  if(read32(cache_slot(b,j,k))!=(uint32_t)(uintptr_t)b->tracks[j*3+k])return 0;
 return pose_write_world(world,b->tracks[0],144);
}
__attribute__((visibility("default"))) int entry_binding_write(Binding*b,Entry*s,uint32_t actor,uint32_t generation){
 return s->pose&&!s->pose->fault&&binding_write_world(b,s->pose->world,actor,generation);
}
__attribute__((visibility("default"))) int entry_binding_detach(Binding*b,uint32_t actor,uint32_t generation){
 if(!owner_ok(b,actor,generation))return 0;
 /* A native animation rebind may already have replaced some pointers. Keep
  * those replacements; restore only cache entries still owned by this binding.
  * The source resource must remain alive through this caller-owned lifecycle.
  */
 for(int j=0;j<48;j++)for(int k=0;k<3;k++){
  uint32_t*p=(uint32_t*)(uintptr_t)cache_slot(b,j,k);int i=j*3+k;
  if(*p==(uint32_t)(uintptr_t)b->tracks[i])*p=b->original[i];
 }
 b->attached=0;return 1;
}
