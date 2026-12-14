/* JP2128390 emits common effects before classD26/27. GU folds them into
 * one final packet; never discard that packet when it contains common bits. */
static uint32_t sa_hit_dispatch;
/* Original22DD494..624 scales Giggi, Felyne/Melynx, Altaroth and all four
 * Bnahabra species by.5. GU notes162D9F0 proves the host IDs below; source
 * species numbers must never be copied into GU's b5f0. Giggi has no GU
 * counterpart. The installed Abyssal host46 is source69: scale1. */
static float water_sa_hit_target_scale(uint32_t contact) {
 /* SA melee has source attacker class0. Source target class3 therefore
  * takes the half-size branch22DD624, independently of GU bounce grade. */
 if(u8(contact+0xb4)==3)return .5f;
 if(u8(contact+0xb4)!=1)return 1;
 uint32_t victim=read32(contact+0xb0);
 if(!victim)return 1;
 unsigned species=u16(victim+0xb5f0);
 return species==4103 || species==4104 || species==4122 || species==4123?.5f:1;
}
static void water_sa_hit_dispatch_hook(Cpu *c) {
 /* ARM17AC64..17AFF8: bits13/14/15 are element/status/critical.
  * SP+C8 is context+68 (context begins at SP+60), not context+C8.
  * Keep the native submask, pose, area, target reference and lifetime. */
 if(sa_hit_dispatch) {
  uint32_t proof=c->r[3],common=read32(proof+0x68)&0xe000;
  if(!common){c->r[0]=0;return;}
  put32(proof+0x68,common);
 }
 original(c,MAIN+0x40978);
}
static void water_sa_hit_spawn(uint32_t a,unsigned phial,unsigned selector,bool feedback,uint32_t pos,float scale) {
 unsigned slot=0;while(slot<32 && sa_hit_fx[slot].unit)slot++;
 uint32_t manager=read32(MAIN+0x188a0d4),handle=0,unit=0,r=0,proof=scratch+704;
 if(slot==32 || !sa_fx_bank || !manager || !read32(MAIN+0x2126f48))return;
 if(!invoke(0x40b10,proof,0,0,0,&r))return;
 put32(proof+0x14,0x40000001);memcpy((void*)(GB+proof+0x20),(void*)(GB+pos),12);
 putf(proof+0x40,scale);putf(proof+0x44,scale);putf(proof+0x48,scale*(selector==26?1.5f:1));
 if(!invoke(0x3268d8,manager,sa_fx_bank,0,0,&handle) || !handle)return;
 uint32_t id=read32(handle+4);unsigned index=selector==27?10:feedback?9:8;
 if(id!=UINT32_MAX && invoke(0x3288c4,416,16,0,0,&unit) && unit) {
  invoke(0x328900,unit,0,0,0,&r);uint32_t args[]={manager,unit,id,2,index,proof+16};
  if(call(MAIN+0x3267d0,args,6,NULL,0,&r) && r) {
   sa_hit_fx[slot]=(typeof(sa_hit_fx[slot])){a,unit,phial,0};
   float matrix[16]={0};matrix[15]=1;
   for(unsigned col=0;col<3;col++) {
    float basis[3]={0},rotated[3];basis[col]=1;water_sa_shell_rotate(a,basis,rotated);
    for(unsigned row=0;row<3;row++)matrix[4*col+row]=rotated[row];
   }
   memcpy(matrix+12,(void*)(GB+pos),12);(void)water_sa_burst_apply(unit,matrix);
  } else {uint32_t destroy=read32(read32(unit)+4);if(destroy)call(destroy,&unit,1,NULL,0,&r);}
 }
 invoke(0x326c78,manager,handle,0,0,&r);
}
static void water_sa_hit_effect_hook(Cpu *c) {
 uint32_t contact=c->r[1],a=read32(contact+12),pos=c->r[2];unsigned kind=u8(contact+0x52);
 WaterSaPeer *peer=water_sa_peer(a,false);
 WaterSaRuntime *runtime=a==s.actor?&sa:peer && water_sa_net_remote(a)?&peer->runtime:NULL;
 bool scope=a==s.actor?water_sa_scope(a):peer && water_sa_net_remote(a);
 if(!runtime || !scope || !runtime->contact_owned ||
    contact!=a+0x3020+runtime->contact_slot*0xb8 || u16(contact+0x34)!=runtime->contact_serial ||
    (kind!=36 && kind!=37) || u8(contact+7)!=u8(a+0x1054) ||
    (u8(contact+0xb4)!=0 && u8(contact+0xb4)!=1 && u8(contact+0xb4)!=3)) {
  original(c,MAIN+0x1798cc);return;
 }
 Cpu *old=active_cpu;bool nested=in_call;active_cpu=c;in_call=false;
 uint32_t fn=read32(read32(a)+0x15c),phial=0,args[]={a,27};
 bool valid=fn && call(fn,args,2,NULL,0,&phial) && phial<6;
 uint32_t previous=sa_hit_dispatch;sa_hit_dispatch=valid?contact:0;
 /* Native36 skips common aggregation entirely. Native1 executes it for
  * both source selectors; the dispatcher removes only its physical layers. */
 if(valid)*(uint8_t*)(GB+contact+0x52)=1;
 original(c,MAIN+0x1798cc);
 if(valid)*(uint8_t*)(GB+contact+0x52)=kind;
 sa_hit_dispatch=previous;
 /* JP21284C4 r28 is local attacker ownership, with monster target class1.
  * GU contact+B4 is TARGET class (17A884 is reached through class1),
  * and therefore cannot supply that local-feedback boolean. */
 if(valid)water_sa_hit_spawn(a,phial,kind-10,a==s.actor && u8(contact+0xb4)==1,pos,water_sa_hit_target_scale(contact));
 active_cpu=old;in_call=nested;
}
