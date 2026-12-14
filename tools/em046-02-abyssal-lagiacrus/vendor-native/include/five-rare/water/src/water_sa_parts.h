/* JP96 part producer2822200 -> local callback2841D24. The native GU
 * attachment pass retains its root; source local SRT replaces joints1..4
 * after the final equipment callback and before its render/upload consumer. */
#include "water_sa_part_rules.h"
#include "water_sa_material_rules.h"
#include "../build/weapon-switchaxe/water_sa_attachment_data.h"
static unsigned water_sa_part_attachment(unsigned motion,bool drawn,float frame);
/* JP REC+78 is the hunter-lifetime clock, not the request clock REC+A8.
 * GU2534 resets on283128 and therefore cannot supply it. Keep the source
 * clock from the existing hunter init/update/destroy hooks, including land. */
static struct {uint32_t actor;float clock;} sa_part_clocks[4];
static void water_sa_parts_forget(uint32_t actor) {
 for(unsigned i=0;i<4;i++)if(!actor || sa_part_clocks[i].actor==actor)
  memset(&sa_part_clocks[i],0,sizeof sa_part_clocks[i]);
}
static typeof(sa_part_clocks[0])*water_sa_parts_clock(uint32_t actor) {
 for(unsigned i=0;i<4;i++)if(sa_part_clocks[i].actor==actor)return &sa_part_clocks[i];
 for(unsigned i=0;i<4;i++)if(!sa_part_clocks[i].actor) {
  sa_part_clocks[i].actor=actor;return &sa_part_clocks[i];
 }
 return NULL;
}
/* Native cloned material constant buffers:890ADC/B0DCD4/B0DEEC.
 * Colour20 addresses material semantics; UV3 addresses a material slot. */
static uint32_t water_sa_material_cb(uint32_t material,unsigned id) {
 uint32_t records=read32(material+0x34),indices=read32(material+0x84);
 for(unsigned i=0;i<u32(material+0x94);i++) {
  uint32_t entry=records+12*u32(indices+4*i);
  if(u32(entry)>>20==id)return read32(entry+4)&~15u;
 }
 return 0;
}
static void water_sa_parts_material(uint32_t model,uint32_t actor,unsigned motion,
 unsigned variant,bool alpha_update) {
 bool sword=water_sa_sword(actor),drawn=(u8(actor+0x2749)&1)!=0;
 const WaterSaMaterialKey *key=water_sa_material_sample(variant,motion,sword,drawn,
  f32(actor+0x4f4)>0,f32(actor+0x500));
 put32(model+0x110,(u32(model+0x110)&~key->write)|key->value);
 typeof(sa_part_clocks[0])*clock=water_sa_parts_clock(actor);
 unsigned phase=clock?(unsigned)clock->clock:0;
 uint32_t materials=read32(model+0xf8);
 uint32_t first=0;float rgba[4]={0};
 for(unsigned i=0;i<u32(model+0xfc);i++) {
  uint32_t mat=read32(materials+4*i);
  if(mat && ((u32(mat+0x18)>>22)&255)==20){first=mat;break;}
 }
 if(first && key->alpha && alpha_update) {
  uint32_t cb=water_sa_material_cb(first,0x214),glob=water_sa_material_cb(first,0x16d);
  if(cb && glob) {
   for(unsigned k=0;k<3;k++)rgba[k]=water_sa_material_byte(f32(glob+4+4*k))*(1.f/255);
   rgba[3]=water_sa_material_alpha(water_sa_material_byte(f32(cb+12)),water_sa_material_reset(motion))*(1.f/255);
  } else alpha_update=false;
 }
 for(unsigned i=0;i<u32(model+0xfc);i++) {
  uint32_t mat=read32(materials+4*i);
  if(!mat)continue;
  unsigned semantic=(u32(mat+0x18)>>22)&255;
  if(mat==first && (variant==6 || variant==14)) {
   uint32_t cb=water_sa_material_cb(mat,0x16d);
   if(cb) {
    unsigned word=variant==6?water_sa_material_colours[phase%91]:
     drawn && water_sa_part_attachment(motion,drawn,f32(actor+0x500))!=2 && sword?0xffffff:0x7f7f7f;
    for(unsigned k=0;k<3;k++)putf(cb+208+4*k,((word>>(8*k))&255)*(1.f/255));
   }
  }
  if(semantic==20 && key->alpha && alpha_update) {
   uint32_t cb=water_sa_material_cb(mat,0x214);
   if(cb) {
    uint32_t glob=water_sa_material_cb(mat,0x16d);
    if(glob)for(unsigned k=0;k<3;k++)putf(glob+4+4*k,rgba[k]);
    putf(cb+12,rgba[3]);
   }
  }
  if(variant==16 && i==3) {
   uint32_t cb=water_sa_material_cb(mat,0x214);
   if(cb) {
    const float *uv=water_sa_material_uv[phase%61];
    /* Source scale/position setters replace xx,yy,tx,ty, retaining other
     * matrix components. V-flip is the accepted AW12 conversion. */
    putf(cb+32,uv[3]);putf(cb+52,uv[4]);
    putf(cb+44,uv[0]-f32(cb+36));putf(cb+60,1-uv[4]-uv[1]);
   }
  }
 }
}
static unsigned water_sa_part_attachment(unsigned motion,bool drawn,float frame) {
 unsigned value=drawn?1:2;
 for(unsigned i=0;i<sizeof water_sa_attachments/sizeof water_sa_attachments[0];i++) {
  const typeof(water_sa_attachments[0])*e=&water_sa_attachments[i];
  if(e->motion==motion && e->drawn==drawn && frame>=e->frame)value=e->value;
 }
 return value;
}
static bool water_sa_abyssal_model(uint32_t resource) {
 const char *path=(const char*)(GB+resource+8),*name=path;
 for(unsigned i=0;i<64 && path[i];i++)if(path[i]=='\\' || path[i]=='/')name=path+i+1;
 return !strcmp(name,"axe162");
}
static bool water_sa_parts_actor(uint32_t model,uint32_t *actor,unsigned *motion,unsigned *variant) {
 uint32_t a=read32(model+0x30);
 if(!a || (a!=s.actor && !water_sa_net_remote(a)))return false;
 if(!water_sa_type(a) || forced(a) || read32(a+0x23a0)!=model)return false;
 if(!water_sa_model_water(a))return false;
 unsigned logical=a==s.actor?sa.logical:water_sa_net_motion(a);
 /* Public reactions release the weapon request and swimming owner. Their
  * original source identity still feeds the equipment producer. The source
  * part sampler's verified default1050 branch covers ordinary reactions;
  * item356 retains its explicit material-alpha reset. */
 if(a==s.actor && !logical)
  logical=water_ls_common_source(water_gl_hurt_original(s.clip));
 if(!logical)return false;
 uint32_t resource=read32(model+0xf0);
 if(!resource || !span(resource+8,64))return false;
 const char *path=(const char*)(GB+resource+8),*name=path;
 for(unsigned i=0;i<64 && path[i];i++)if(path[i]=='\\' || path[i]=='/')name=path+i+1;
 /* AW12's actual converted JP axe028 is GU axe162. Native numeric model28
  * denotes another mesh/skeleton; the equipment conversion register is the
  * identity authority for this appended weapon. */
 if(water_sa_abyssal_model(resource)) {*actor=a;*motion=logical;*variant=9;return true;}
 if(water_sa_source_model_variant(resource,variant)) {*actor=a;*motion=logical;return true;}
 /* Native models are bound only after complete normal-mesh geometry and
  * bind-matrix correspondence. Source/GU numeric names are not identities. */
 for(unsigned i=0;i<sizeof water_sa_part_models/sizeof water_sa_part_models[0];i++) {
  if(!strncmp(name,water_sa_part_models[i].name,32)) {
   *actor=a;*motion=logical;*variant=water_sa_part_models[i].variant;return true;
  }
 }
 return false;
}
static void water_sa_parts_apply(uint32_t model,uint32_t actor,unsigned motion,unsigned variant) {
 uint32_t resource=read32(model+0xf0);
 water_sa_parts_material(model,actor,motion,variant,false);
 WaterSaPartPose pose;
 water_sa_part_sample(variant,motion,water_sa_sword(actor),(u8(actor+0x2749)&1)!=0,
  f32(actor+0x4f4)>0,f32(actor+0x500),&pose);
 uint32_t bind=read32(resource+0x6c);
 uint32_t bones=read32(model+0x494),order=read32(model+0x49c),count=u32(model+0x490),r=0;
 if(!bind || !bones || !order)return;
 bool changed[256]={0};
 for(unsigned i=0;i<count;i++) {
  unsigned index=u8(order+i);uint32_t bone=bones+index*0xa0;
  unsigned joint=u8(bone+0x93),parent=(u32(bone+0x90)>>8)&255;
  if(joint>=1 && joint<=4) {
   const float *p=pose.value[joint-1];float matrix[16];
   water_sa_part_matrix((const float*)(GB+bind+index*64),p+6,matrix);
   memcpy((void*)(GB+scratch+1008),matrix,64);
   if(!invoke(0x72ea8,bone+0x60,scratch+1008,0,0,&r))return;
   memcpy((void*)(GB+bone+0x70),p,12);
   for(unsigned j=0;j<3;j++)putf(bone+0x80+j*4,f32(bind+index*64+48+j*4)+p[3+j]);
   changed[index]=true;
  } else if(parent!=255 && changed[parent])changed[index]=true;
  if(changed[index] && !invoke(0x94e7b4,model,bone,0,0,&r))return;
 }
}
static void water_sa_parts_tick(uint32_t actor) {
 if(!water_sa_type(actor))return;
 typeof(sa_part_clocks[0])*clock=water_sa_parts_clock(actor);
 if(!clock)return;
 float dt=f32(actor+0x1c)*.5f;
 clock->clock+=dt;
 uint32_t model=read32(actor+0x23a0),owner=0;unsigned motion=0,variant=0;
 bool water=model && water_sa_parts_actor(model,&owner,&motion,&variant);
 /* Source2820EB8 ->28410D4 ->2822200 runs per equipment update. Alpha
  * subtracts10 per invocation, including a fractional lifetime-clock tick.
  * The colour/UV clock advances separately by actor1C*.5 (284761C). */
 if(water && dt>0)water_sa_parts_material(model,owner,motion,variant,true);
}
static void water_sa_parts_hook(Cpu *c) {
 uint32_t model=c->r[0],actor=0;unsigned motion=0,variant=0;
 bool water=water_sa_parts_actor(model,&actor,&motion,&variant);
 original(c,MAIN+0x94e2a4);
 if(!water)return;
 Cpu *before=active_cpu;bool nested=in_call;active_cpu=c;in_call=false;
 water_sa_parts_apply(model,actor,motion,variant);
 active_cpu=before;in_call=nested;
}
