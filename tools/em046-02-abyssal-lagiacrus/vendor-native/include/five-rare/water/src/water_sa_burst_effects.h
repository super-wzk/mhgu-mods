/* Local-only JP20D16A0 -> class7. Finish effects retain their own controller. */
#include "water_sa_burst_rules.h"
static struct {uint32_t actor,unit;unsigned phial,layer;float z;WaterSaBurstLife life;} sa_burst_fx[8];
static struct {unsigned generation,motion;float previous;} sa_burst_clock;
static void water_sa_burst_stop(uint32_t a) {
 for(unsigned i=0;i<8;i++)if(sa_burst_fx[i].unit && (!a || sa_burst_fx[i].actor==a)) {
  uint32_t unit=sa_burst_fx[i].unit,r=0;memset(&sa_burst_fx[i],0,sizeof sa_burst_fx[i]);
  invoke(0x32a400,unit,1,0,0,&r);
 }
 if(!a || a==s.actor)memset(&sa_burst_clock,0,sizeof sa_burst_clock);
}
static bool water_sa_burst_pose(uint32_t a,unsigned selector,float z,float matrix[16]) {
 uint32_t r=0,at=scratch+1008;
 if(selector==5) {
  if(!invoke(0xc1660,a,12,at,0,&r))return false;
  float base[16];memcpy(base,(void*)(GB+at),64);memcpy(matrix,base,64);
  for(unsigned col=0;col<3;col++)for(unsigned row=0;row<3;row++) {
   matrix[col*4+row]=0;
   for(unsigned k=0;k<3;k++)matrix[col*4+row]+=base[k*4+row]*water_sa_burst_dragon_rotation[col*4+k];
  }
 } else {
  uint32_t model=read32(a+0x23a0);
  if(!model || !invoke(0x53aad8,model,0,0,0,&r) || !r)return false;
  memcpy(matrix,(void*)(GB+r),64);
 }
 for(unsigned row=0;row<3;row++)matrix[12+row]+=-10*matrix[row]+z*matrix[8+row];
 return true;
}
static bool water_sa_burst_apply(uint32_t unit,const float matrix[16]) {
 uint32_t r=0;memcpy((void*)(GB+scratch+1008),matrix,64);
 if(!invoke(0x72ea8,scratch+944,scratch+1008,0,0,&r))return false;
 memcpy((void*)(GB+unit+0x70),(void*)(GB+scratch+944),16);
 memcpy((void*)(GB+unit+0x90),matrix+12,12);
 memcpy((void*)(GB+scratch+960),matrix+12,12);
 if(!invoke(0x32a45c,unit,scratch+960,0,0,&r))return false;
 for(unsigned i=0;i<u32(unit+0x15c);i++) {
  uint32_t instance=read32(unit+0x150+i*4);
  if(instance)memcpy((void*)(GB+instance+0x50),(void*)(GB+scratch+944),16);
 }
 return true;
}
/* GU32AA44 world initialization passes identity at SP to9BD638. Supply
 * the source quaternion before its real9B62E0 constructor consumes it. */
static void water_sa_fx_world_pose_hook(Cpu *c) {
 uint32_t unit=c->r[5]-0x50;
 bool custom=false;
 for(unsigned i=0;i<8;i++)if(sa_burst_fx[i].unit==unit)custom=true;
 for(unsigned i=0;i<32;i++)if(sa_hit_fx[i].unit==unit)custom=true;
 if(c->r[14]==MAIN+0x32ab50 && custom) {
  uint32_t sp=c->r[13],before=u32(sp);put32(sp,unit+0x70);
  original(c,MAIN+0x9bd638);put32(sp,before);return;
 }
 original(c,MAIN+0x9bd638);
}
static void water_sa_burst_spawn(uint32_t a,unsigned phial,unsigned kind,unsigned layer,float z) {
 unsigned slot=0;while(slot<8 && sa_burst_fx[slot].unit)slot++;
 uint32_t manager=read32(MAIN+0x188a0d4),handle=0,unit=0,r=0,proof=scratch+704;
 if(slot==8 || !sa_fx_bank || !manager || !read32(MAIN+0x2126f48))return;
 unsigned selector=kind+(phial==3);float matrix[16];
 if(!water_sa_burst_pose(a,selector,z,matrix) || !invoke(0x40b10,proof,0,0,0,&r))return;
 put32(proof+0x14,0x40000001);memcpy((void*)(GB+proof+0x20),matrix+12,12);
 for(unsigned i=0;i<3;i++)putf(proof+0x40+4*i,1);
 if(!invoke(0x3268d8,manager,sa_fx_bank,0,0,&handle) || !handle)return;
 uint32_t id=read32(handle+4);unsigned index=phial==3?7:5+layer;
 if(id!=UINT32_MAX && invoke(0x3288c4,416,16,0,0,&unit) && unit) {
  invoke(0x328900,unit,0,0,0,&r);uint32_t args[]={manager,unit,id,2,index,proof+16};
  if(call(MAIN+0x3267d0,args,6,NULL,0,&r) && r) {
   sa_burst_fx[slot]=(typeof(sa_burst_fx[slot])){a,unit,phial,layer,z,{selector,1,0,kind==4?7:0,0}};
   (void)water_sa_burst_apply(unit,matrix);
  } else {uint32_t destroy=read32(read32(unit)+4);if(destroy)call(destroy,&unit,1,NULL,0,&r);}
 }
 invoke(0x326c78,manager,handle,0,0,&r);
}
static void water_sa_burst_tick(uint32_t a,float dt) {
 /* JP20D16A0 rejects any actor whose network identity is not local. */
 if(a!=s.actor)return;
 unsigned group=sa.mode==SA_ACTION?4:0,request=sa.request;
 float current=f32(a+0x500);
 for(unsigned i=0;i<8;i++) {
  typeof(sa_burst_fx[0])*f=&sa_burst_fx[i];if(!f->unit || f->actor!=a)continue;
  unsigned flags=water_sa_burst_step(&f->life,group,request,current,dt);uint32_t r=0;
  if(flags&2)invoke(0x32a400,f->unit,1,0,0,&r);
  if(flags&4){uint32_t unit=f->unit;memset(f,0,sizeof *f);invoke(0x32a400,unit,1,0,0,&r);continue;}
  if(flags&1){float matrix[16];if(water_sa_burst_pose(a,f->life.selector,f->z,matrix))(void)water_sa_burst_apply(f->unit,matrix);}
 }
 unsigned motion=sa.logical;
 float previous=sa_burst_clock.previous;
 if(sa_burst_clock.generation!=s.plays || sa_burst_clock.motion!=motion || current<previous)previous=-1;
 if(group==4 && request>=77 && request<=80 && motion==1172) {
  uint32_t fn=read32(read32(a)+0x15c),phial=0,args[]={a,27};
  if(fn && call(fn,args,2,NULL,0,&phial) && phial<6) {
   /* Equipment-specific offset is bound by the source identity table. */
   float z=water_sa_burst_special_offset(a)?50:-10;
   if(previous<42 && current>=42)for(unsigned layer=0;layer<(phial==3?1u:2u);layer++)water_sa_burst_spawn(a,phial,4,layer,z);
   if(previous<78 && current>=78)for(unsigned layer=0;layer<(phial==3?1u:2u);layer++)water_sa_burst_spawn(a,phial,6,layer,z);
  }
 }
 sa_burst_clock=(typeof(sa_burst_clock)){s.plays,motion,current};
}
