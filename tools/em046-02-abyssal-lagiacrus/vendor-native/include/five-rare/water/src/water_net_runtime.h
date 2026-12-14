/* GU1FED90 packs,20552C describes the wire fields,1FF308 applies them.
 *1FFC7C sends through the existing room channel (no sockets/new transport).
 * Private slot: marker15,family13..14,guard12,play serial8..11,clip0..7.
 * Private record C=frame,3A=rate/overlay/hold,3C=overlay frame.
 * These fields are restored before native consumers see a private record. */
typedef struct {
 uint32_t actor;
 unsigned bank[3],key;
 bool active,event_seen;
 unsigned event_serial;
 WaterGsRuntime gs;
 WaterGlRuntime gl;
 __typeof__(gl_fx) fx;
} WaterNetPeer;
typedef struct {
 unsigned kind,serial,flags;
 int value;
 float position[3],rotation[3],scale[3];
} WaterNetEvent;
static WaterNetPeer water_peers[3];
static struct {
 WaterNetEvent queue[64],pending;
 unsigned head,count,serial,last_key,last_meta;
 float elapsed;
 bool sending;
} water_net;
static WaterNetPeer *water_net_peer(uint32_t a,bool create) {
 WaterNetPeer *free_peer=NULL;
 for(unsigned i=0;i<3;i++) {
  if(water_peers[i].actor==a)return &water_peers[i];
  if(!water_peers[i].actor)free_peer=&water_peers[i];
 }
 if(create && free_peer){free_peer->actor=a;return free_peer;}
 return NULL;
}
static void water_net_reset(void) {
 memset(water_peers,0,sizeof water_peers);memset(&water_net,0,sizeof water_net);
}
static bool water_net_remote(uint32_t a) {
 WaterNetPeer *p=water_net_peer(a,false);
 return p && p->active && private_action(a) && u8(a+0x1054)>0 && u8(a+0x1054)<4;
}
static bool water_net_remote_gl(uint32_t a) {
 return water_net_remote(a) && water_gl_type(a);
}
static bool water_net_remote_play(uint32_t a,unsigned motion) {
 WaterNetPeer *p=water_net_peer(a,false);unsigned bank=motion/1000;
 if(!p || bank<8 || bank>=16)return false;
 for(unsigned i=0;i<3;i++)if(p->bank[i]==bank && p->bank[i])return true;
 return false;
}
static void water_net_remote_heat(uint32_t a) {
 WaterNetPeer *p=water_net_peer(a,false);if(!p)return;
 if(!p->gl.heat_owned) {
  for(unsigned i=0;i<5;i++)p->gl.heat_before[i]=u32(a+0x3360+i*4);
  p->gl.heat_owned=true;
 }
 for(unsigned i=0;i<5;i++)put32(a+0x3360+i*4,0);
}
/* Reuse the combat adapters for events, with peer ownership scoped to this
 * synchronous callback. Input, integration and camera never run for a peer. */
static void water_net_apply_event(WaterNetPeer *p,const WaterNetEvent *e) {
 Swim local=s;WaterGsRuntime local_gs=gs;WaterGlRuntime local_gl=gl;
 __typeof__(gl_fx) local_fx=gl_fx;
 s=(Swim){.actor=p->actor,.actor_valid=true,.swimming=true,.area=u8(p->actor+0x1054)};
 gs=p->gs;gl=p->gl;gl_fx=p->fx;gl_fx.resource=local_fx.resource;
 gs.bank=p->bank[1];gl.bank=p->bank[2];
 switch(e->kind) {
 case WATER_NET_GS_HIT: (void)water_gs_submit(e->value);break;
 case WATER_NET_GL_HIT: (void)water_gl_submit(e->value);break;
 case WATER_NET_CLEAR:water_gs_clear_contact();water_gl_clear_contact();break;
 case WATER_NET_GL_FX:
  gl_fx.emitter=(WaterGlEmitter){.selector=(unsigned)e->value};
  memcpy(gl_fx.emitter.position,e->position,12);
  memcpy(gl_fx.emitter.rotation,e->rotation,12);memcpy(gl_fx.emitter.scale,e->scale,12);
  gl_fx.body_pose=(e->flags&0x100)!=0;gl_fx.joint_pose=(e->flags&0x200)!=0;
  water_gl_fx_emit((unsigned)e->value,e->flags&7,(e->flags&8)!=0);
  gl_fx.body_pose=gl_fx.joint_pose=false;break;
 case WATER_NET_GL_FX_STOP:water_gl_fx_stop();break;
 case WATER_NET_GS_FX:
  if(!gs.charge_fx_handle){gs.charge_fx_started=false;gs.charge_fx_disabled=false;gs.charge_fx_peak=0;}
  gs.mode=GS_CHARGE;water_gs_charge_fx((unsigned)e->value);break;
 case WATER_NET_GS_FX_STOP:water_gs_charge_fx_stop(e->value!=0);gs.mode=GS_OFF;break;
 case WATER_NET_SHELL: {
  unsigned slot=3;for(unsigned i=0;i<3;i++)if(!u8(s.actor+0x332c+i)){slot=i;break;}
  if(slot<3) {
   uint32_t r=0,args[]={s.actor,e->value==3?0:(unsigned)e->value,0,0};float fp[]={1};
   (void)call(MAIN+(e->value==3?0x11b086c:0x11b0544),args,4,fp,1,&r);
   if(u8(s.actor+0x332c+slot)) {
    gl.queue_descriptor[slot]=u32(s.actor+0x3330+slot*4);gl.queue_owned[slot]=true;
   }
  }
  break;
 }
 }
 p->gs=gs;p->gl=gl;p->fx=gl_fx;
 s=local;gs=local_gs;gl=local_gl;gl_fx=local_fx;
}
static void water_net_forget_actor(uint32_t a) {
 WaterNetPeer *p=water_net_peer(a,false);
 if(p)memset(p,0,sizeof *p); /* constructor: old object may be destroyed */
}
static void water_net_effect_released(uint32_t unit) {
 for(unsigned i=0;i<3;i++)if(water_peers[i].fx.held==unit)water_peers[i].fx.held=0;
}
static void water_net_release(WaterNetPeer *p) {
 WaterNetEvent e={.kind=WATER_NET_CLEAR};water_net_apply_event(p,&e);
 e.kind=WATER_NET_GL_FX_STOP;water_net_apply_event(p,&e);
 e.kind=WATER_NET_GS_FX_STOP;e.value=1;water_net_apply_event(p,&e);
 /* Unconsumed queues belong to the interrupted peer request. Emitted native
  * projectiles retain their own lifetime, just as for the local controller. */
 for(unsigned i=0;i<3;i++)if(p->gl.queue_owned[i] &&
   u32(p->actor+0x3330+i*4)==p->gl.queue_descriptor[i])
  *(uint8_t*)(GB+p->actor+0x332c+i)=0;
 uint32_t r=0,args[]={p->actor};float rate[]={1};
 (void)invoke(0x28321c,p->actor,0,0x10,0,&r);
 (void)call(MAIN+0x53a0f8,args,1,rate,1,&r);
 putf(p->actor+0x16ec,0);putf(p->actor+0x638,0);putf(p->actor+0x4f8,1);
 if(p->gl.heat_owned) {
  for(unsigned i=0;i<5;i++)put32(p->actor+0x3360+i*4,p->gl.heat_before[i]);
  p->gl.heat_owned=false;
 }
 memset(p->gl.queue_owned,0,sizeof p->gl.queue_owned);p->active=false;p->key=0;
}
static void water_net_destroy_hook(Cpu *c) {
 uint32_t a=c->r[0];WaterNetPeer *p=water_net_peer(a,false);
 if(p) {
  Cpu *old=active_cpu;bool outer=in_call;active_cpu=c;in_call=false;
  if(p->active)water_net_release(p);
  memset(p,0,sizeof *p);active_cpu=old;in_call=outer;
 }
 original(c,MAIN+0x2b2928);
}
static bool water_net_charge_policy(Cpu *c) {
 for(unsigned i=0;i<3;i++) {
  WaterNetPeer *p=&water_peers[i];WaterGsRuntime *g=&p->gs;
  if(p->actor && water_net_remote(p->actor) && !forced(p->actor) && g->charge_fx_handle &&
     c->r[0]==g->charge_fx_unit && c->r[1]==g->charge_fx_peak && c->r[2]==0 &&
     c->r[3]==g->charge_fx_handle) {
   uint32_t slots=read32(g->charge_fx_unit+0x15a8);
   if(slots && read32(slots)==g->charge_fx_handle){c->r[0]=0;return true;}
  }
 }
 return false;
}
static void water_net_event(unsigned kind,int value,unsigned flags) {
 if(s.actor!=local_actor || !s.actor_valid || !s.swimming)return;
 /* GU accepts up to three simultaneous shell descriptors; a complete five
  * shell burst and its proofs fit in this bounded game-thread queue. */
 if(water_net.count==64)return;
 WaterNetEvent *e=&water_net.queue[(water_net.head+water_net.count++)%64];
 *e=(WaterNetEvent){.kind=kind,.value=value,.flags=flags,.serial=++water_net.serial&31};
 if(kind==WATER_NET_GL_FX) {
  memcpy(e->position,gl_fx.emitter.position,12);memcpy(e->rotation,gl_fx.emitter.rotation,12);
  memcpy(e->scale,gl_fx.emitter.scale,12);
 }
}
static bool water_net_snapshot(unsigned *key,unsigned *meta) {
 if(!s.actor_valid || s.area<1 || s.area>3 || forced(s.actor) ||
    !(s.swimming || s.native_item || s.native_carve || s.hurt_active || s.evading || gl.public_active))return false;
 unsigned packed=u16(s.actor+0x4b4),bank=packed>>8,clip=packed&255,family=3;
 uint32_t res=u32(s.actor+0xf04+bank*4);
 if(res==resource && resource && clip<109)family=0;
 else if(res==gs_resource && gs_resource && clip<43)family=1;
 else if(res==gl_resource && gl_resource && clip<61)family=2;
 if(family==3)return false;
 *key=0x8000|(family<<13)|((u32(s.actor+0x2510)&0x10)?0x1000:0)|((s.plays&15)<<8)|clip;
 unsigned overlay=63;
 if(family==2 && gl.overlay_owned)overlay=gl.overlay_clip;
 float rate=f32(s.actor+0x50c);
 *meta=(unsigned)fminf(fmaxf(rate*64,0),511)|(overlay<<9)|
  (f32(s.actor+0x16ec)>0?0x8000:0);
 return true;
}
static void water_net_pack_hook(Cpu *c) {
 uint32_t record=c->r[0],actor=c->r[1];original(c,MAIN+0x1fed90);
 if(actor!=local_actor || !s.actor_valid || !span(record,0x98))return;
 unsigned key,meta;
 if(water_net.sending) {
  WaterNetEvent *e=&water_net.pending;
  *(uint16_t*)(GB+record+0x36)=GROUP;
  *(uint16_t*)(GB+record+0x38)=(uint16_t)(0xe000|(e->serial<<8)|e->kind);
  *(uint16_t*)(GB+record+0x3a)=(uint16_t)e->flags;
  *(uint16_t*)(GB+record+0x3c)=(uint16_t)e->value;
  for(unsigned k=0;k<3;k++) {
   putf(record+0x20+k*4,e->position[k]);putf(record+0x40+k*4,e->rotation[k]);
   putf(record+0x50+k*4,e->scale[k]);
  }
 } else if(water_net_snapshot(&key,&meta)) {
  *(uint16_t*)(GB+record+0x36)=GROUP;
  *(uint16_t*)(GB+record+0x38)=(uint16_t)key;
  *(uint16_t*)(GB+record+0x3a)=(uint16_t)meta;
  unsigned frame=(unsigned)fminf(fmaxf(f32(actor+0x640)*2,0),511);
  unsigned weight=(unsigned)fminf(fmaxf(f32(actor+0x638)*100,0),100);
  *(uint16_t*)(GB+record+0x3c)=(uint16_t)(frame|(weight<<9));
  putf(record+0xc,f32(actor+0x500));
 }
}
static unsigned water_net_bind(WaterNetPeer *p,unsigned family) {
 uint32_t res=family==0?resource:family==1?gs_resource:gl_resource,a=p->actor,r=0;
 if((family==1 && !gs_resource) || (family==2 &&
    (!gl_resource || !gl_shell_geometry || !gl_fx.resource))) {
  Swim saved=s;WaterGsRuntime saved_gs=gs;WaterGlRuntime saved_gl=gl;
  s=(Swim){.actor=a,.actor_valid=true,.area=u8(a+0x1054)};gs=p->gs;gl=p->gl;
  /* Mixed GS/GL rooms must load the peer's weapon even when the local
   * hunter uses the other weapon. Reuse each weapon's validated preload. */
  if(family==1) {if(water_gs_bind())p->bank[1]=gs.bank;p->gs=gs;}
  else {
   if(water_gl_bind())p->bank[2]=gl.bank;
   (void)water_gl_shell_geometry_ready();(void)water_gl_fx_ready();p->gl=gl;
  }
  s=saved;gs=saved_gs;gl=saved_gl;res=family==1?gs_resource:gl_resource;
 }
 if(!res)return 0;
 unsigned bank=p->bank[family];
 if(bank>=8 && bank<16 && u32(a+0xf04+bank*4)==res)return bank;
 unsigned free_bank=0;
 for(bank=16;bank-->8;) {
  uint32_t value=u32(a+0xf04+bank*4);
  if(value==res){p->bank[family]=bank;return bank;}
  if(!value && !free_bank)free_bank=bank;
 }
 if(!free_bank || !invoke(0x957400,a,res,free_bank,0,&r))return 0;
 p->bank[family]=free_bank;return free_bank;
}
static void water_net_receive_hook(Cpu *c) {
 uint32_t record=c->r[0],a=c->r[1];
 if(!quest_active() || a==local_actor || !span(record,0x98) || !span(a,0x3400)) {
  original(c,MAIN+0x1ff308);return;
 }
 unsigned key=u16(record+0x38),family=(key>>13)&3;
 WaterNetPeer *p=water_net_peer(a,false);
 if(u16(record+0x36)!=GROUP || !(key&0x8000)) {
  if(p && p->active) {
   Cpu *old=active_cpu;bool outer=in_call;active_cpu=c;in_call=false;
   water_net_release(p);active_cpu=old;in_call=outer;
  }
  original(c,MAIN+0x1ff308);return;
 }
 p=water_net_peer(a,true);if(!p)return;
 Cpu *old=active_cpu;bool outer=in_call;active_cpu=c;in_call=false;
 if(family==3) {
  unsigned serial=(key>>8)&31;
  if(!p->event_seen || p->event_serial!=serial) {
   WaterNetEvent e={.kind=key&255,.serial=serial,.flags=u16(record+0x3a),.value=(int16_t)u16(record+0x3c)};
   for(unsigned k=0;k<3;k++) {
    e.position[k]=f32(record+0x20+k*4);e.rotation[k]=f32(record+0x40+k*4);e.scale[k]=f32(record+0x50+k*4);
   }
   if(u8(a+0x1054)>0 && u8(a+0x1054)<4)water_net_apply_event(p,&e);
   p->event_seen=true;p->event_serial=serial;
  }
 } else {
  unsigned clip=key&255,meta=u16(record+0x3a),overlay=meta>>9&63;
  float frame=f32(record+0xc),overlay_frame=(u16(record+0x3c)&511)*.5f;
  float overlay_weight=(u16(record+0x3c)>>9)*.01f;
  if(clip<(family==0?109:family==1?43:61)) {
   unsigned bank=water_net_bind(p,family);
   bool new_pose=!p->active || p->key!=key;
   p->active=true;p->key=key;
   /* Retain native position/inventory/status/equipment accounting. Metadata
    * cannot leak into GU request flags, combo parameter or secondary weight. */
   uint32_t saved_c=u32(record+0xc);uint16_t saved_param=u16(record+0x3c),saved_flags=u16(record+0x3a);
   *(uint16_t*)(GB+record+0x38)=SLOT;*(uint16_t*)(GB+record+0x3a)=0;
   *(uint16_t*)(GB+record+0x3c)=0;put32(record+0xc,0);
   original(c,MAIN+0x1ff308);
   *(uint16_t*)(GB+record+0x38)=(uint16_t)key;*(uint16_t*)(GB+record+0x3a)=saved_flags;
   *(uint16_t*)(GB+record+0x3c)=saved_param;put32(record+0xc,saved_c);
   if(bank) {
    uint32_t r=0,args[]={a,0,bank*1000+clip,0};float fp[]={2,frame,1};
    if(new_pose || u16(a+0x4b4)!=bank*256+clip || fabsf(f32(a+0x500)-frame)>6)
     (void)call(MAIN+0x53a06c,args,4,fp,3,&r);
    float rate[]={ (meta&511)/64.f };
    (void)call(MAIN+0x53a0f8,args,1,rate,1,&r);
    putf(a+0x16ec,(meta&0x8000)?8:0);
    if(key&0x1000)(void)invoke(0x283238,a,0,0x10,0,&r);
    else (void)invoke(0x28321c,a,0,0x10,0,&r);
    if(family==2 && overlay<61) {
     uint32_t secondary[]={a,1,bank*1000+overlay,0};float pose[]={0,overlay_frame,1};
     (void)call(MAIN+0x53a06c,secondary,4,pose,3,&r);
     putf(a+0x638,overlay_weight);putf(a+0x4f8,1-overlay_weight);
    } else {putf(a+0x638,0);putf(a+0x4f8,1);}
    *(uint8_t*)(GB+a+0x2505)=2;p->active=true;p->key=key;
    if(water_gl_type(a))water_net_remote_heat(a);
   }
  }
 }
 active_cpu=old;in_call=outer;
}
static void water_net_remote_tick(uint32_t a) {
 WaterNetPeer *p=water_net_peer(a,false);if(!p)return;
 if(p->active && (!private_action(a) || forced(a) || u8(a+0x1054)==0 || u8(a+0x1054)>3))water_net_release(p);
 if(water_net_remote(a)) {
  orientation(a,(int16_t)u16(a+0xfe8));
  __typeof__(gl_fx) saved=gl_fx;gl_fx=p->fx;
  water_gl_fx_tick(f32(a+0x1c));p->fx=gl_fx;gl_fx=saved;
 }
}
static void water_net_tick(void) {
 if(!s.actor_valid)return;
 unsigned key=0,meta=0;bool private_state=water_net_snapshot(&key,&meta);
 water_net.elapsed+=f32(s.actor+0x1c);
 if(!water_net.count && (!private_state || (water_net.last_key==key && water_net.last_meta==meta && water_net.elapsed<6)))return;
 /* Exact native admission/channel split, GU2AC0DC..14C. */
 uint32_t manager=read32(MAIN+0x18571e8),channel=0,r=0,flags=0;
 if(!manager || !invoke(0x2f722c,s.actor,0,0,0,&flags) ||
    (!(flags&4) && (int32_t)u32(s.actor+0x2940)<=0) ||
    !invoke(0x227b3c,manager,(flags&4)?2:1,0,0,&channel) || !channel) {
  water_net.count=0;water_net.head=0;return;
 }
 uint32_t sender=(flags&4)?0x1ffd2c:0x1ffc7c;
 /* Snapshot first establishes equipment, bank and pose for same-frame events. */
 if(private_state) {
  (void)invoke(sender,channel,s.actor,0,0,&r);
  water_net.last_key=key;water_net.last_meta=meta;water_net.elapsed=0;
 }
 while(water_net.count) {
  water_net.pending=water_net.queue[water_net.head];water_net.head=(water_net.head+1)%64;water_net.count--;
  water_net.sending=true;(void)invoke(sender,channel,s.actor,0,0,&r);water_net.sending=false;
 }
}
