/* JP96 source19 finish102/103: fixed world anchors, three independent EFL
 * groups, original bottle colours and scale. Native PEL owns retirement. */
#include "../build/weapon-switchaxe/effects/water_sa_effect_data.h"
static uint32_t sa_fx_bank;
/* GU DF814 equipment slot0 ->record+14;13F03C reads its level index+6.
 * resident weapon08LevelData367/368 are Tyrannos levels1/2.369 is
 * Terror Tyrannos, sharing model27 but not JP equipped record14. */
static bool water_sa_burst_special_offset(uint32_t actor) {
 uint32_t equipment=read32(actor+0x13c4);
 unsigned index=equipment?u16(equipment+0x14+6):~0u;
 return index==367 || index==368;
}
static struct {uint32_t actor,unit;unsigned phial;float age;} sa_hit_fx[32];
#include "water_sa_burst_effects.h"
#include "water_sa_hit_effects.h"
static struct {uint32_t actor,unit;unsigned phial,layer;bool dragon;float age;} sa_finish_fx[32];
static void water_sa_fx_prewarm(void) {
 if(!sa_fx_bank)sa_fx_bank=water_sa_audio_load(MAIN+0x1889fdc,"water\\safx\\bank");
}
static void water_sa_fx_stop(uint32_t a) {
 water_sa_burst_stop(a);
 for(unsigned i=0;i<32;i++)if(sa_hit_fx[i].unit && (!a || sa_hit_fx[i].actor==a)) {
  uint32_t unit=sa_hit_fx[i].unit,r=0;memset(&sa_hit_fx[i],0,sizeof sa_hit_fx[i]);invoke(0x32a400,unit,1,0,0,&r);
 }
 for(unsigned i=0;i<32;i++)if(sa_finish_fx[i].unit && (!a || sa_finish_fx[i].actor==a)) {
  uint32_t unit=sa_finish_fx[i].unit,r=0;memset(&sa_finish_fx[i],0,sizeof sa_finish_fx[i]);
  invoke(0x32a400,unit,1,0,0,&r);
 }
}
static void water_sa_fx_cleanup_hook(Cpu *c) {
 for(unsigned i=0;i<32;i++)if(sa_hit_fx[i].unit==c->r[0])memset(&sa_hit_fx[i],0,sizeof sa_hit_fx[i]);
 for(unsigned i=0;i<8;i++)if(sa_burst_fx[i].unit==c->r[0])memset(&sa_burst_fx[i],0,sizeof sa_burst_fx[i]);
 for(unsigned i=0;i<32;i++)if(sa_finish_fx[i].unit==c->r[0])memset(&sa_finish_fx[i],0,sizeof sa_finish_fx[i]);
}
static void water_sa_fx_colour_hook(Cpu *c) {
 uint32_t child=c->r[0],parent=read32(child+528);
 for(unsigned i=0;i<32;i++)if(sa_hit_fx[i].unit==parent) {
  unsigned tick=(unsigned)(sa_hit_fx[i].age*2);if(tick>40)tick=40;
  put32(child+724,water_sa_hit_colours[sa_hit_fx[i].phial][tick]);
  *(uint8_t*)(GB+child+695)=0;*(uint8_t*)(GB+child+738)=1;*(uint8_t*)(GB+child+739)=0;return;
 }
 for(unsigned i=0;i<8;i++)if(sa_burst_fx[i].unit==parent && sa_burst_fx[i].phial!=3) {
  put32(child+724,water_sa_burst_colours[sa_burst_fx[i].phial][sa_burst_fx[i].layer]);
  *(uint8_t*)(GB+child+695)=0;*(uint8_t*)(GB+child+738)=1;*(uint8_t*)(GB+child+739)=0;return;
 }
 for(unsigned i=0;i<32;i++)if(sa_finish_fx[i].unit==parent && !sa_finish_fx[i].dragon) {
  unsigned frame=(unsigned)(sa_finish_fx[i].age*2);if(frame>160)frame=160;
  put32(child+724,water_sa_finish_colours[sa_finish_fx[i].phial][sa_finish_fx[i].layer][frame]);
  *(uint8_t*)(GB+child+695)=0;*(uint8_t*)(GB+child+738)=1;*(uint8_t*)(GB+child+739)=0;break;
 }
}
static void water_sa_finish_fx_spawn(uint32_t a,unsigned phial,unsigned layer,float scale,const float pos[3]) {
 unsigned slot=0;while(slot<32 && sa_finish_fx[slot].unit)slot++;
 uint32_t manager=read32(MAIN+0x188a0d4),handle=0,unit=0,r=0,proof=scratch+704;
 if(slot==32 || !sa_fx_bank || !manager || !read32(MAIN+0x2126f48))return;
 if(!invoke(0x40b10,proof,0,0,0,&r))return;
 put32(proof+0x14,0x40000001);memcpy((void*)(GB+proof+0x20),pos,12);
 for(unsigned i=0;i<3;i++)putf(proof+0x40+4*i,scale);
 if(!invoke(0x3268d8,manager,sa_fx_bank,0,0,&handle) || !handle)return;
 uint32_t id=read32(handle+4);unsigned index=layer?(phial==3?layer+2:layer):0;
 if(id!=UINT32_MAX && invoke(0x3288c4,416,16,0,0,&unit) && unit) {
  invoke(0x328900,unit,0,0,0,&r);uint32_t args[]={manager,unit,id,2,index,proof+16};
  if(call(MAIN+0x3267d0,args,6,NULL,0,&r) && r)
   sa_finish_fx[slot]=(typeof(sa_finish_fx[slot])){a,unit,phial,layer,phial==3,0};
  else {uint32_t destroy=read32(read32(unit)+4);if(destroy)call(destroy,&unit,1,NULL,0,&r);}
 }
 invoke(0x326c78,manager,handle,0,0,&r);
}
static void water_sa_finish_fx(uint32_t a,unsigned kind) {
 if(!sa_fx_bank)return; /* Stable-operation path never loads resources. */
 uint32_t fn=read32(read32(a)+0x15c),phial=0,query[]={a,27};
 if(!fn || !call(fn,query,2,NULL,0,&phial) || phial>5)return;
 /* Original284D564..600 uses(-30,180,150), while shell008 adds Z10. */
 float offset[3],pos[3];water_sa_shell_rotate(a,(float[]){-30,180,150},offset);
 for(unsigned i=0;i<3;i++)pos[i]=f32(a+0x40+4*i)+offset[i];
 water_sa_finish_fx_spawn(a,phial,0,kind==5?.8f:1,pos);
 /* Original2122E48 returns eye->target, then2309D9C normalizes it.
  * Secondary groups snapshot a five-unit offset toward the camera. */
 uint32_t cm=read32(MAIN+0x2126504),camera=cm?read32(cm+84):0;
 if(!camera)return;
 float direction[3],length=0;
 for(unsigned i=0;i<3;i++){direction[i]=f32(camera+96+4*i)-f32(camera+64+4*i);length+=direction[i]*direction[i];}
 length=sqrtf(length);if(!(length>0))return;
 for(unsigned i=0;i<3;i++)pos[i]-=5*direction[i]/length;
 water_sa_finish_fx_spawn(a,phial,1,kind==5?.8f:1,pos);
 water_sa_finish_fx_spawn(a,phial,2,(kind==5?.8f:1)*1.6f,pos);
}
static void water_sa_fx_tick(uint32_t a) {
 bool local=a==s.actor && s.actor_valid && !s.fault && water_sa_type(a) &&
  u8(a+0x1054)==s.area && (s.swimming || s.reaction_pending || s.hurt_active || sa.public_active);
 if(!(local || water_sa_net_remote(a))){water_sa_fx_stop(a);return;}
 float dt=f32(a+0x1c)*.5f;
 if(dt>0)water_sa_burst_tick(a,dt);
 if(dt>0)for(unsigned i=0;i<32;i++)if(sa_hit_fx[i].unit && sa_hit_fx[i].actor==a)sa_hit_fx[i].age+=dt;
 if(dt>0)for(unsigned i=0;i<32;i++)if(sa_finish_fx[i].unit && sa_finish_fx[i].actor==a)sa_finish_fx[i].age+=dt;
}
