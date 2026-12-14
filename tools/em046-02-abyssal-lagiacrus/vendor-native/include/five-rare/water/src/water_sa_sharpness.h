/* JP212B944..9E0 ->212AE84. GU178030 has already selected the contact
 * category and stored its element multiplier when it calls16DC6C.
 * Change only this serial-owned melee path, before native grade, sharpness
 * consumption and final damage read the values. Other callers delegate. */
#include "../build/weapon-switchaxe/water_sa_sharpness_data.h"
static float water_sa_hitzone(float slash,float impact,unsigned slash_zone,unsigned impact_zone,
 bool hardened,bool weakness,unsigned *which) {
 float x=(float)slash_zone,y=(float)impact_zone;
 if(hardened){x=fmaxf(x-15,0);y=fmaxf(y-15,0);}
 if(weakness){if(slash>impact){if(x>=45)x+=5;}else if(y>=45)y+=5;}
 float a=(slash/100)*(x/100),b=(impact/100)*(y/100);
 *which=a<b;return a<b?b:a;
}
static void water_sa_sharpness_hook(Cpu *c) {
 uint32_t contact=c->r[4],actor=read32(contact+12);
 WaterSaPeer *peer=water_sa_peer(actor,false);
 WaterSaRuntime *runtime=actor==s.actor?&sa:peer && water_sa_net_remote(actor)?&peer->runtime:NULL;
 bool scope=actor==s.actor?water_sa_scope(actor):peer && water_sa_net_remote(actor);
 if(c->r[14]!=MAIN+0x1781f8 || !runtime || !scope || !runtime->contact_owned ||
    contact!=actor+0x3020+runtime->contact_slot*0xb8 ||
    u16(contact+0x34)!=runtime->contact_serial) {original(c,MAIN+0x16dc6c);return;}
 Cpu *old=active_cpu;bool nested=in_call;active_cpu=c;in_call=false;
 uint32_t sharp=0,hardened=0,fn=read32(read32(actor)+0x1fc);
 if(!fn || !call(fn,&actor,1,NULL,0,&sharp) || sharp>=7 ||
    !invoke(0xbad1c,c->r[1],0,0,0,&hardened)) {
  active_cpu=old;in_call=nested;original(c,MAIN+0x16dc6c);return;
 }
 float slash,impact,category;memcpy(&slash,c->simd,4);memcpy(&impact,c->simd+4,4);
 memcpy(&category,c->simd+20*4,4);
 /* The source and host table are identical above yellow. Below green,
  * GU interchanged category0/1 and category2 penalties (.6/.7). */
 if(sharp<3){if(category==.6f)category=.7f;else if(category==.7f)category=.6f;}
 unsigned which=0;
 bool weakness=water_db_element_skill(actor,146) || water_db_element_skill(actor,316);
 float result=water_sa_hitzone(slash,impact,u8(c->r[2]),u8(c->r[2]+1),hardened!=0,weakness,&which);
 *(uint8_t*)(GB+c->r[3])=(uint8_t)which;
 memcpy(c->simd,&result,4);memcpy(c->simd+20*4,&category,4);
 memcpy(c->simd+22*4,&water_sa_sharp_physical[sharp],4);
 active_cpu=old;in_call=nested;
}
