#include "water_sa_attack_rules.h"
static bool water_sa_any_skill(uint32_t a,const unsigned short *ids,unsigned count) {
 for(unsigned i=0;i<count;i++)if(water_db_element_skill(a,ids[i]))return true;
 return false;
}
#define SA_SKILLS(a,...) water_sa_any_skill(a,(unsigned short[]){__VA_ARGS__},sizeof((unsigned short[]){__VA_ARGS__})/sizeof(unsigned short))
static unsigned water_sa_challenger(uint32_t a) {
 if(!(u32(a+0x2840)&0x4000000))return 0;
 /* Source249 precedes250, including the corresponding native composites. */
 if(SA_SKILLS(a,182,280))return 1;
 return SA_SKILLS(a,181,273,291,298)?2:0;
}
static bool water_sa_booster(uint32_t a) {
 if(u32(a+0x13c8)!=0 || !water_db_element_food(a,53))return false;
 uint32_t rate=read32(MAIN+0x2126764),task=read32(MAIN+0x188ad90);
 if(!rate || !task)return false;
 unsigned fps=(unsigned)f32(rate+0x38);
 return fps && (u32(task+0xcc)*60*fps-u32(task+0x1c))/fps<600;
}
static unsigned water_sa_effective_raw(uint32_t a) {
 uint32_t e=read32(a+0x13c4),result=0;
 if(!e)return 0;
 WaterSaRaw x={.base=u16(e+0x150),.buff1=(int8_t)u8(a+0x2800),
  .buff2=(int8_t)u8(a+0x2802),.hp=(int16_t)u16(a+0x13d6),
  .maxhp=(int16_t)u16(a+0x13d8),.deaths=u32(a+0x2870)};
 x.charm=invoke(0x28813c,a,40,0,0,&result) && result;
 x.talon=invoke(0x28813c,a,41,0,0,&result) && result;
 x.booster=water_sa_booster(a);
 if(water_db_element_skill(a,309))x.up=20;
 else if(water_db_element_skill(a,31))x.up=10;
 else if(water_db_element_skill(a,30))x.up=15;
 else if(SA_SKILLS(a,29,274,292,283,301))x.up=20;
 if(water_db_element_skill(a,32))x.down=5;
 else if(water_db_element_skill(a,33))x.down=10;
 else if(water_db_element_skill(a,34))x.down=15;
 x.challenger=water_sa_challenger(a);
 /* Source28641C8 gives Challenger priority over Peak Performance. */
 x.peak=!x.challenger && SA_SKILLS(a,183,318) && x.hp==x.maxhp;
 x.fortify=SA_SKILLS(a,189,302,291);
 if(u32(a+0x2858)&2)x.song=u8(a+0x29dd);
 x.heroics=water_db_element_food(a,18);
 x.worry=water_db_element_skill(a,188);
 x.adrenaline=SA_SKILLS(a,186,269,287,312);
 return water_sa_raw_value(&x);
}
static int16_t water_sa_effective_affinity(uint32_t a) {
 uint32_t e=read32(a+0x13c4);int eye=0;
 if(water_db_element_skill(a,142))eye=10;
 else if(SA_SKILLS(a,141,316))eye=20;
 else if(SA_SKILLS(a,140,272,290,280,298))eye=30;
 else if(water_db_element_skill(a,143))eye=-5;
 else if(water_db_element_skill(a,144))eye=-10;
 else if(water_db_element_skill(a,145))eye=-15;
 unsigned song=u32(a+0x2858),challenger=water_sa_challenger(a),latent=0;
 /* Source LatentPower is suppressed by active Challenger/Peak. */
 bool peak=!challenger && SA_SKILLS(a,183,318) &&
  u16(a+0x13d6)==u16(a+0x13d8);
 if(!challenger && !peak && (u32(a+0x2840)&0x2000000)) {
  if(water_db_element_skill(a,180))latent=1;
  else if(SA_SKILLS(a,179,275,293))latent=2;
 }
 return water_sa_affinity_value(e?(int16_t)u16(e+0x152):0,eye,
  song&0x100000?(song&0x4000000?2:1):0,challenger,latent);
}
#undef SA_SKILLS
/* GU169548 type0 reads the real hunter at contact+C. Both local and
 * received source contacts retain their serial-owned runtime. Type2 shells
 * have already folded the source ratio and continue through native code. */
static void water_sa_raw_hook(Cpu *c) {
 uint32_t contact=c->r[0],a=read32(contact+12);
 WaterSaPeer *peer=water_sa_peer(a,false);
 WaterSaRuntime *runtime=a==s.actor?&sa:peer && water_sa_net_remote(a)?&peer->runtime:NULL;
 bool scope=a==s.actor?water_sa_scope(a):peer && water_sa_net_remote(a);
 if(!a || !runtime || !scope || !runtime->contact_owned ||
    contact!=a+0x3020+runtime->contact_slot*0xb8 ||
    u16(contact+0x34)!=runtime->contact_serial || !(u32(contact+0x30)&0x20)) {
  original(c,MAIN+0x169548);return;
 }
 Cpu *old=active_cpu;bool nested=in_call;active_cpu=c;in_call=false;
 unsigned raw=water_sa_effective_raw(a);float ratio=(raw<700?raw:700)/100.f;
 memcpy(c->simd,&ratio,4);active_cpu=old;in_call=nested;
}
