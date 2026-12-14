/* JP type3 model and EFL producers. The GU constructors/matrix/PEL ABI is
 * the accepted W3 implementation; source identities and clocks are separate. */
#include "../build/weapon-lance/effects/water_lance_effect_data.h"
static bool water_lance_fx_position(uint32_t a,unsigned joint,float length,float pos[3]);
#include "water_lance_models.h"
typedef struct {uint32_t actor,unit;unsigned selector;float age,remaining;} WaterLanceFx;
static WaterLanceFx lance_fx[32];
static uint32_t lance_fx_bank;
static struct {uint32_t actor;unsigned generation,motion;float previous;} lance_fx_clocks[4];
static bool water_lance_fx_position(uint32_t a,unsigned joint,float length,float pos[3]) {
 return water_ls_fx_position(a,joint,length,pos);
}
static void water_lance_fx_stop(uint32_t a) {
 water_lance_models_stop(a);
 for(unsigned i=0;i<32;i++)if(lance_fx[i].unit && (!a || lance_fx[i].actor==a)) {
  uint32_t r=0,unit=lance_fx[i].unit;memset(&lance_fx[i],0,sizeof lance_fx[i]);invoke(0x32a400,unit,1,0,0,&r);
 }
 for(unsigned i=0;i<4;i++)if(!a || lance_fx_clocks[i].actor==a)memset(&lance_fx_clocks[i],0,sizeof lance_fx_clocks[i]);
}
static void water_lance_fx_cleanup_hook(Cpu *c) {
 for(unsigned i=0;i<32;i++)if(lance_fx[i].unit==c->r[0])memset(&lance_fx[i],0,sizeof lance_fx[i]);
}
static void water_lance_fx_prewarm(void) {
 if(!lance_fx_bank)lance_fx_bank=water_lance_audio_load(MAIN+0x1889fdc,"water\\lancefx\\bank");
 water_lance_models_prewarm();
}
static void water_lance_fx_colour_hook(Cpu *c) {
 uint32_t child=c->r[0],parent=read32(child+528);
 for(unsigned i=0;i<32;i++)if(lance_fx[i].unit==parent && (lance_fx[i].selector==19 || lance_fx[i].selector==21)) {
  unsigned frame=(unsigned)(lance_fx[i].age*2);if(frame>160)frame=160;
  put32(child+724,lance_fx[i].selector==19?water_lance_counter_colour[frame]:water_lance_finish_colour);
  *(uint8_t*)(GB+child+695)=0;*(uint8_t*)(GB+child+738)=1;*(uint8_t*)(GB+child+739)=0;break;
 }
}
static void water_lance_fx_spawn_one(uint32_t a,unsigned selector,unsigned index,float age,float scale) {
 unsigned slot=0;while(slot<32 && lance_fx[slot].unit)slot++;
 uint32_t manager=read32(MAIN+0x188a0d4),handle=0,unit=0,r=0,proof=scratch+704;
 if(slot==32 || !manager || !lance_fx_bank || !read32(MAIN+0x2126f48))return;
 float pos[3];if(!water_lance_fx_position(a,selector==18?12:1,0,pos))return;
 if(selector==24) {
  /* JP233282C rotates the authored(0,0,200) by actor Euler angles,
   * then adds joint1 translation; joint orientation is not the reference. */
  float x=(int16_t)u16(a+0xfe8)*(2*PI/65536),y=(int16_t)u16(a+0xfec)*(2*PI/65536),z=(int16_t)u16(a+0xff0)*(2*PI/65536);
  float sx=sinf(x),cx=cosf(x),sy=sinf(y),cy=cosf(y),sz=sinf(z),cz=cosf(z);
  pos[0]+=200*(cx*sy*cz+sx*sz);pos[1]+=200*(cx*sy*sz-sx*cz);pos[2]+=200*cx*cy;
 }
 if(!invoke(0x40b10,proof,0,0,0,&r))return;
 put32(proof+0x14,1);memcpy((void*)(GB+proof+0x20),pos,12);
 if(selector==18 || selector==24) {
  /* JP22E7154/22E7DDC: joint12 translation, actor Euler rotation,
   * event rotation/offset zero. The resulting unit is a fixed one-shot. */
  put32(proof+0x14,3);
  for(unsigned i=0;i<3;i++)putf(proof+0x30+i*4,(int16_t)u16(a+0xfe8+i*4)*(360.f/65536));
 }
 if(selector!=24) {
  put32(proof+0x14,u32(proof+0x14)|0x40000000);
  putf(proof+0x40,scale);putf(proof+0x44,scale);putf(proof+0x48,selector==18?scale:1);
 }
 if(!invoke(0x3268d8,manager,lance_fx_bank,0,0,&handle) || !handle)return;
 uint32_t id=read32(handle+4);
 if(id!=UINT32_MAX && invoke(0x3288c4,416,16,0,0,&unit) && unit) {
  invoke(0x328900,unit,0,0,0,&r);
  uint32_t args[]={manager,unit,id,2,index,proof+16};
  if(call(MAIN+0x3267d0,args,6,NULL,0,&r) && r)lance_fx[slot]=(WaterLanceFx){a,unit,selector,age,selector==24?40-age:-1};
  else {uint32_t destroy=read32(read32(unit)+4);if(destroy)call(destroy,&unit,1,NULL,0,&r);}
 }
 invoke(0x326c78,manager,handle,0,0,&r);
}
static void water_lance_fx_tick(uint32_t a) {
 unsigned motion=water_lance_audio_motion(a);
 if(!motion){water_lance_fx_stop(a);return;}
 float dt=f32(a+0x1c)*.5f;if(!(dt>0))return;
 water_lance_fx_prewarm();water_lance_models_tick(a,dt);
 for(unsigned i=0;i<32;i++) {
  WaterLanceFx *f=&lance_fx[i];if(!f->unit || f->actor!=a)continue;
  bool end=f->selector==19 && motion!=1170;
  if(f->selector==24){f->remaining-=dt;end=f->remaining<0;}
  if(end){uint32_t unit=f->unit,r=0;memset(f,0,sizeof *f);invoke(0x32a400,unit,1,0,0,&r);continue;}
  float pos[3];uint32_t r=0;
  if(f->selector!=24 && f->selector!=18 && water_lance_fx_position(a,1,0,pos)) {
   memcpy((void*)(GB+scratch+944),pos,12);memcpy((void*)(GB+f->unit+144),pos,12);
   invoke(0x32a45c,f->unit,scratch+944,0,0,&r);
  }
  if(f->selector==19) {
   unsigned frame=(unsigned)(f->age*2);if(frame>160)frame=160;
   /* Same verified32AA44/32AC64 anchor and live instance consumers as GL.
    * There is no native scale setter call at32A49C. */
   uint32_t instance=u32(f->unit+0x15c)?read32(f->unit+(u8(f->unit+0x158)==0?0x150:0x154)):0;
   float scale=water_lance_counter_scale[frame];
   for(unsigned j=0;j<3;j++) {
    float value=j==2?1:scale;putf(f->unit+0xb0+4*j,value);
    if(instance)putf(instance+0x60+4*j,value);
   }
  }
  f->age+=dt;
 }
 unsigned generation=a==s.actor?s.plays:water_lance_peer(a,false)->generation,slot=4;
 for(unsigned i=0;i<4;i++)if(lance_fx_clocks[i].actor==a){slot=i;break;}
 if(slot==4)for(unsigned i=0;i<4;i++)if(!lance_fx_clocks[i].actor){slot=i;break;}
 if(slot==4)return;
 float current=f32(a+0x500),previous=lance_fx_clocks[slot].previous;
 if(lance_fx_clocks[slot].motion!=motion || lance_fx_clocks[slot].generation!=generation || current<previous)previous=-1;
 for(unsigned i=0;i<sizeof water_lance_model_events/sizeof water_lance_model_events[0];i++) {
  const WaterLanceModelEvent *e=&water_lance_model_events[i];
  if(e->motion==motion && previous<e->frame && current>=e->frame)water_lance_model_spawn(a,e);
 }
 for(unsigned i=0;i<sizeof water_lance_fx_events/sizeof water_lance_fx_events[0];i++) {
  const WaterLanceFxEvent *e=&water_lance_fx_events[i];
  if(e->motion==motion && previous<e->frame && current>=e->frame) {
   water_lance_fx_spawn_one(a,e->selector,e->selector==18?4:e->selector==24?0:e->selector==19?1:2,current-e->frame,e->scale);
   if(e->selector==21)water_lance_fx_spawn_one(a,21,3,current-e->frame,e->scale);
  }
 }
 lance_fx_clocks[slot].actor=a;lance_fx_clocks[slot].motion=motion;
 lance_fx_clocks[slot].generation=generation;lance_fx_clocks[slot].previous=current;
}
