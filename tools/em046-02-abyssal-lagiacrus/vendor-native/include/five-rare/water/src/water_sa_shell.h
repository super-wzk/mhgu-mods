/* JP96 2187F98 -> uShell008 kind3/5. Native GU type46 owns allocation,
 * contact registration, hit history and destruction. Its GU motion-bound
 * lifetime and presentation are replaced with the source static capsule. */
#include "../build/weapon-switchaxe/water_sa_shell_data.h"
static bool water_sa_shell_ready(void) {
 if(sa_shell_geometry)return (read32(sa_shell_geometry+0x50)&0x51)==1;
 uint32_t manager=read32(MAIN+0x2126a64),type=0,r=0;
 uint32_t load=manager?read32(read32(manager)+0x30):0;
 if(!load || !invoke(0x16a4b8,0,0,0,0,&type) || !type)return false;
 uint32_t args[]={manager,type,scratch+1504,1};
 if(!call(load,args,4,NULL,0,&r) || !r)return false;
 if((read32(r+0x50)&0x51)!=1){invoke(0x887660,r,0,0,0,&type);return false;}
 sa_shell_geometry=r;return true;
}
static bool water_sa_shell_scope(uint32_t o) {
 if(!span(o,0x15a8))return false;
 unsigned tag=u32(o+0x15a4);
 return tag==0x53410003 || tag==0x53410005;
}
/* JP205DB54 rotates X, then Y, then Z. Shell008 uses two distinct
 * endpoints separated by local Z10, never GU's previous-position copy. */
static void water_sa_shell_rotate(uint32_t o,const float local[3],float out[3]) {
 float x=u16(o+0xfe8)*(2*PI/65536),y=u16(o+0xfec)*(2*PI/65536),z=u16(o+0xff0)*(2*PI/65536);
 float a=local[1]*cosf(x)-local[2]*sinf(x),b=local[1]*sinf(x)+local[2]*cosf(x);
 float c=local[0]*cosf(y)+b*sinf(y),d=b*cosf(y)-local[0]*sinf(y);
 out[0]=c*cosf(z)-a*sinf(z);out[1]=c*sinf(z)+a*cosf(z);out[2]=d;
}
static void water_sa_shell_endpoints(uint32_t o) {
 float delta[3];water_sa_shell_rotate(o,(float[]){0,0,10},delta);
 for(unsigned i=0;i<3;i++)putf(o+0x1000+4*i,f32(o+0x40+4*i)-delta[i]);
 putf(o+0x100c,0);
}
static bool water_sa_shell_fire(unsigned kind) {
 if((kind!=3 && kind!=5) || !water_sa_shell_ready())return false;
 water_sa_finish_fx(s.actor,kind);
 uint32_t manager=read32(MAIN+0x1892550),request=0,object=0;
 if(!manager || !invoke(0x49ae0c,0,0,0,0,&request) || !span(request,16))return false;
 /* The request vtable comes from49AE0C; never write a guessed vtable. */
 put32(request+4,46);put32(request+8,kind);put32(request+12,s.actor);
 return invoke(0x48c4f0,manager,request,0,0,&object) && object;
}
static void water_sa_shell_init_hook(Cpu *c) {
 uint32_t o=c->r[0],request=c->r[1],owner=span(request,16)?u32(request+12):0;
 unsigned kind=span(request,16)?u32(request+8):0;
 if(!owner || u32(request+4)!=46 || (kind!=3 && kind!=5) ||
    !(water_sa_scope(owner) || water_sa_net_remote(owner))) {original(c,MAIN+0x474a2c);return;}
 Cpu *old=active_cpu;bool nested=in_call;active_cpu=c;in_call=false;
 uint32_t r=0;bool ok=water_sa_shell_ready() && invoke(0x47c6c0,o,request,0,0,&r) && r==1;
 if(ok) {
  put32(o+0x15a4,0x53410000|kind);
  for(unsigned i=0;i<3;i++)put32(o+0xfe8+4*i,u32(owner+0xfe8+4*i));
  float delta[3];water_sa_shell_rotate(o,(float[]){-30,180,160},delta);
  for(unsigned i=0;i<3;i++)putf(o+0x40+4*i,f32(owner+0x40+4*i)+delta[i]);
  putf(o+0x4c,0);water_sa_shell_endpoints(o);putf(o+0x1378,4);putf(o+0x137c,4);
  unsigned random=u16(owner+0x2522),counter=u8(owner+0x2524);
  uint32_t geometry=u32(owner+0x319c);
  memcpy((void*)(GB+scratch+448),water_sa_shell_rows[kind==5],56);
  sa_shell_row_owner=owner;put32(owner+0x319c,sa_shell_geometry);
  uint32_t args[]={owner,o,owner,2,o+0x13a8,1,0,0x1c007};
  ok=call(MAIN+0x2b72d4,args,8,NULL,0,&r);
  put32(owner+0x319c,geometry);sa_shell_row_owner=0;
  if(ok) {
   *(uint8_t*)(GB+owner+0x2524)=(uint8_t)water_sa_counter_after(counter,u8(owner+0x2524));
   ok=water_sa_contact_status(owner,o+0x13a8,15,random,counter) &&
      water_sa_contact_phial(owner,o+0x13a8,15,random,counter) &&
      water_sa_contact_critical(owner,o+0x13a8,15,random) &&
      water_sa_contact_shell_raw(owner,o+0x13a8);
  }
  /* Native type2 keeps the hunter in contact+70. Raw and critical have
   * already been folded with the source truncation sequence above. */
  if(ok && u8(o+0x13fe)>0 && (water_db_element_food(owner,40) ||
     water_db_element_skill(owner,172) || water_db_element_skill(owner,265) || water_db_element_skill(owner,306)))
   *(uint8_t*)(GB+o+0x13fe)=(uint8_t)(u8(o+0x13fe)*1.1f);
 }
 if(!ok)s.fault=true;
 active_cpu=old;in_call=nested;c->r[0]=ok?1:0;
}
static void water_sa_shell_update_hook(Cpu *c) {
 uint32_t o=c->r[0];
 if(!water_sa_shell_scope(o)){original(c,MAIN+0x474d90);return;}
 Cpu *old=active_cpu;bool nested=in_call;active_cpu=c;in_call=false;
 uint32_t request=u32(o+0x136c),owner=request?u32(request+12):0,r=0;
 float before=f32(o+0x1378),after=before-f32(o+0x1c)*.5f;
 putf(o+0x137c,before);putf(o+0x1378,after);
 bool alive=owner && ((u32(owner+12)&7)==1 || (u32(owner+12)&7)==2);
 if(!alive || !u8(o+0x13ad) || (int)after<=0) {
  (void)invoke(0x4a2a50,o,0,0,0,&r);
  uint32_t destroy=read32(read32(o)+0x40);
  if(!destroy || !call(destroy,&o,1,NULL,0,&r))s.fault=true;
 } else water_sa_shell_endpoints(o);
 active_cpu=old;in_call=nested;c->r[0]=0;
}
