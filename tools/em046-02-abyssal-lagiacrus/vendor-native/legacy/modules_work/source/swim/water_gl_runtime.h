/* Gunlance-specific JP96 state rules using the existing native services. */
#include "../build/weapon-gunlance/motion-development/water_gl_data.development.h"
#include "../build/weapon-gunlance/motion-development/water_gl_roots.development.h"
#include "../build/weapon-gunlance/motion-development/water_gl_surface.development.h"
#include "water_gl_shell_rules.h"
static void water_gl_reaction_set(float ticks) {
 /* JP28A5A28 writes both938 and93C, including a shorter replacement. */
 gl.reaction_remaining=gl.reaction_previous=ticks;
}
static void water_gl_reaction_clock(float tick) {
 /* Source stores the previous positive value and subtracts its clock;
  * it does not clamp an overshoot to zero. */
 if(gl.reaction_remaining>0) {
  gl.reaction_previous=gl.reaction_remaining;
  gl.reaction_remaining-=tick*.5f;
 }
}
static void water_gl_reaction_refresh(const WaterGlRecipe *r) {
 if(r->handler==0x2879018 || r->handler==0x287a550 ||
    r->handler==0x287a878 || (r->handler==0x2879dcc && r->variant>=2) ||
    (r->handler==0x2878738 && r->variant==10))water_gl_reaction_set(2);
}
static bool water_gl_rate(float rate) {
 uint32_t r=0,args[]={s.actor};
 if(!gl.rate_owned){gl.rate_before=f32(s.actor+0x50c);gl.rate_owned=true;}
 float fp[]={rate};return call(MAIN+0x53a0f8,args,1,fp,1,&r);
}
static bool water_gl_restore_rate(void) {
 if(!gl.rate_owned)return true;
 bool ok=water_gl_rate(gl.rate_before);gl.rate_owned=false;return ok;
}
static void water_gl_animation_hold(float ticks) {
 /* JP SELF+D18 and GU16EC have the same consumer: decrement the timer,
  * set channel bit1, then update the native animation. GU11AB374/474
  * independently uses these exact writes for delayed/charged shelling. */
 putf(s.actor+0x16ec,ticks);gl.animation_hold_owned=true;
}
static void water_gl_release_animation_hold(void) {
 if(!gl.animation_hold_owned)return;
 /* JP2894A48 clears D18 at the request boundary, before the next owner. */
 putf(s.actor+0x16ec,0);
 gl.animation_hold_owned=false;
}
static bool water_gl_guard_clear(void) {
 if(!gl.guard_owned)return true;
 uint32_t r=0;gl.guard_owned=false;return invoke(0x28321c,s.actor,0,0x10,0,&r);
}
static bool water_gl_type(uint32_t actor) {
 uint32_t equipment=read32(actor+0x13c4);
 return equipment && (read32(equipment+0x4d4)&255)==9;
}
static void water_gl_hitstop_clear(void) {
 if(!gl.hitstop_owned)return;
 /* JP2894D98.. clears698/69C/6A4/6A8 on accepted requests. Native
  *27AC/27B0 are the corresponding contact animation timers. */
 putf(s.actor+0x27ac,0);putf(s.actor+0x27b0,0);gl.hitstop_owned=false;
}
static bool water_gl_scope(uint32_t actor) {
 /* The water rule belongs to the hunter's area, including sheathed and
  * native hurt/status updates. Action ownership is deliberately separate. */
 return actor==s.actor && s.actor_valid && s.swimming && water_gl_type(actor) &&
  u8(actor+0x1054)>0 && u8(actor+0x1054)<4;
}
/* Input/camera state outlives an individual weapon request, including
 * sheathing and native hurt owners. It belongs to the local water actor. */
static bool water_gl_surface_height(float *height);
static struct {
 uint32_t actor,camera;
 WaterGlInputGate menu;
 float manual_pitch_delay;
 unsigned surface_state;
} gl_boundary;
static void water_gl_boundary_reset(void) {memset(&gl_boundary,0,sizeof gl_boundary);}
static void water_gl_boundary_tick(uint32_t actor) {
 if(!water_gl_scope(actor)) {memset(&gl_boundary,0,sizeof gl_boundary);return;}
 if(gl_boundary.actor!=actor) {
  memset(&gl_boundary,0,sizeof gl_boundary);gl_boundary.actor=actor;
 }
 water_gl_input_gate_tick(&gl_boundary.menu,f32(actor+0x1c)*.5f);
}
static void water_gl_menu_close(Cpu *c,uint32_t rva,unsigned offset) {
 uint32_t ui=c->r[0];
 /*27EB80 GOT1838DA8 -> singleton18991A0. The same UI owns both
  * close setters5584E0/558500. Do not use the camera-veto return value
  * as a menu-close event: it also includes the chat keyboard. */
 bool own=water_gl_scope(s.actor) && ui==read32(MAIN+0x18991a0) && u8(ui+offset)!=0;
 original(c,MAIN+rva);
 if(own)water_gl_input_gate_close(&gl_boundary.menu);
}
static void water_gl_menu_close19_hook(Cpu *c){water_gl_menu_close(c,0x5584e0,0x19);}
static void water_gl_menu_close1a_hook(Cpu *c){water_gl_menu_close(c,0x558500,0x1a);}
static void water_gl_surface_camera_update(uint32_t camera) {
 if(gl_boundary.camera!=camera) {
  gl_boundary.camera=camera;gl_boundary.manual_pitch_delay=0;
 }
 /*GU255CC queries control3/4 through285EE8, i.e. actor1434 bits3/4.
  * Native manual motion runs first. Keep it and its chosen inversion. */
 bool manual=(u32(s.actor+0x1434)&0x18)!=0;
 float tick=f32(camera+0x1c)*.5f;
 if(manual)gl_boundary.manual_pitch_delay=30;
 else if(gl_boundary.manual_pitch_delay>0)gl_boundary.manual_pitch_delay-=tick;
 float height;
 bool surface=water_gl_surface_height(&height) && f32(s.actor+0x44)>height-50;
 int16_t pitch=(int16_t)u16(camera+0x9e8);
 gl_boundary.surface_state=water_gl_surface_camera_step(surface,manual,
  gl_boundary.manual_pitch_delay,tick,&pitch);
 if(gl_boundary.surface_state)put32(camera+0x9e8,(uint16_t)pitch);
}
static void water_gl_camera_control_hook(Cpu *c) {
 /* Final UI veto in GU27E970's camera-key producer. Control bits1434
  * are distinct from attack/common tokens1414. GU control6 corresponds
  * to JP control11; it is not the GU special-attack token6. */
 bool lbg_own=c->r[14]==MAIN+0x27eb90 && owned(c->r[4]) && water_lbg_type(c->r[4]);
 bool bow_own=c->r[14]==MAIN+0x27eb90 && owned(c->r[4]) && water_bow_type(c->r[4]);
 bool own=c->r[14]==MAIN+0x27eb90 && water_gl_scope(c->r[4]);
 original(c,MAIN+0x5584a0);
 if(!own && !bow_own && !lbg_own)return;
 if(lbg_own){lbg.camera_control_blocked=false;water_lbg_capture_dpad(c);}
 if(own)gl.camera_control_blocked=false;
 if(bow_own)bow.camera_control_blocked=false;
 /* This call is between GU's raw-pad copy and BOTH native consumers:
  *2A7CA0 D-pad -> art controls64/65/66, then27D5C4 -> camera controls1..4.
  * Reserve it before either runs, without changing the user's key scheme.
  * Keep right-stick held data13FC/1410 intact for manual camera movement. */
 if(bow_own) {
  bow.aim_dpad_actor=0;bow.aim_dpad=0;
  if(private_action(s.actor) && !forced(s.actor) && (u8(s.actor+0x2749)&1)) {
   Cpu *saved=active_cpu;bool nested=in_call;active_cpu=c;in_call=false;
   uint32_t shoulder=0;bool queried=invoke(0x65f93c,0,0,0,0,&shoulder);
   active_cpu=saved;in_call=nested;
   if(!queried)water_set_fault(__FILE__,__LINE__);
   else if(u16(s.actor+0x13f4)&shoulder) {
    bow.aim_dpad_actor=s.actor;bow.aim_dpad=u16(s.actor+0x13f4)&15;
    *(uint16_t*)(GB+s.actor+0x13f4)&=(uint16_t)~15u;
    *(uint16_t*)(GB+s.actor+0x13f8)&=(uint16_t)~15u;
    /* Alternative schemes read fresh direction events from full1404.
     * Held right-stick directions13FC are a separate camera producer. */
    put32(s.actor+0x1404,u32(s.actor+0x1404)&~0x00f00000u);
   }
  }
 }
 if(c->r[0]==1)return; /* Native producer clears control6 after this call. */
 Cpu *before=active_cpu;bool outer=in_call;active_cpu=c;in_call=false;
 uint32_t mask=0;
 if(!invoke(0x65f8ec,0,0,0,0,&mask))water_set_fault(__FILE__,__LINE__);
 else {
  /* Both hold timers begin at1. GU1450 then advances in60Hz units,
   * source input+C4 in30Hz units: source=(GU+1)/2. JP threshold is
   * strictly8, independent of target-camera selection. */
  bool blocked=(u32(s.actor+0x1434)&0x40)!=0 ||
   ((u16(s.actor+0x13f4)&mask)!=0 && f32(s.actor+0x1450)>15);
  if(own)gl.camera_control_blocked=blocked;
  if(bow_own)bow.camera_control_blocked=blocked;
  if(lbg_own)lbg.camera_control_blocked=blocked;
 }
 active_cpu=before;in_call=outer;
}
static void water_gl_hitstop_hook(Cpu *c) {
 uint32_t contact=c->r[1];
 bool resets=u8(contact+0x6e)==0 && (u8(contact+0x30)&8) &&
  read32(contact+0x70)==s.actor;
 bool own=water_gl_scope(s.actor) && gl.contact_owned &&
  contact==s.actor+0x3020+gl.contact_slot*0xb8 &&
  u16(contact+0x34)==gl.contact_serial && resets;
 /* Keep native admission and timer reset. Every imported GL melee row
  * has type1 and flags36=0, so no GU-only forced-stop branch applies. */
 unsigned grade=own?u8(contact+6):0,amount=own?u8(contact+0x6c):0;
 /* A later native contact may replace both timers. It takes ownership;
  * cancelling our previous attack must not clear its new stop. */
 if(resets)gl.hitstop_owned=false;
 original(c,MAIN+0x16db68);
 if(!own)return;
 gl.hitstop_owned=(grade==3 || grade==4) && amount!=0;
 if(grade==4) {
  /* JP2129794 doubles before signed-byte narrowing; GU16DC10 uses1.5.
   * The native setter converts source30Hz units to its60Hz timer. */
  Cpu *before=active_cpu;bool outer=in_call;active_cpu=c;in_call=false;
  uint32_t r=0,args[]={s.actor};float fp[]={(float)(int8_t)(amount*2)};
  if(!call(MAIN+0x2ae598,args,1,fp,1,&r))water_set_fault(__FILE__,__LINE__);
  active_cpu=before;in_call=outer;
 }
}
static void water_gl_food_contact_hook(Cpu *c) {
 /* Only the later GU Bulldozer multiplier for our retained melee contact.
  *The request already installed the source factor; other food queries and
  *native actors keep their own rules. */
 if(c->r[14]==MAIN+0x178238 && c->r[1]==38 && water_gl_scope(c->r[0]) &&
    gl.contact_owned && c->r[4]==s.actor+0x3020+gl.contact_slot*0xb8 &&
    u16(c->r[4]+0x34)==gl.contact_serial) {
  c->r[0]=0;return;
 }
 original(c,MAIN+0x2864d4);
}
static bool water_gl_reaction_protected(unsigned type) {
 /* JP2896BC8 ->2896B10: action938 does not protect every hit class. */
 return gl.reaction_remaining>0 && (type==1 || (type>=6 && type<=8) ||
  type==17 || type==18 || type==24 || (type>=27 && type<=31) || type==48);
}
static unsigned water_gl_source_reaction_type(unsigned native) {
 /* GU2F2874 wind4/5/6/7 corresponds to JP2898570 wind6/7/8/9.
  * GU30/31 launch/knockback corresponds to JP32/33, not source no-op30/31.
  * GU21/22 paired debuff timers correspond to JP23/24. GU24 is a
  * separate forced reaction, and GU48 has a real status reaction unlike
  * JP48's no-reaction route; neither inherits source protection by number. */
 switch(native) {
  case 4:return 6;case 5:return 7;case 6:return 8;case 7:return 9;
  case 21:return 23;case 22:return 24;
  case 30:return 32;case 31:return 33;
  case 1:case 17:case 18:case 19:case 27:case 28:case 29:return native;
  default:return 0; /* Other GU classes retain their native admission. */
 }
}
static void water_gl_reaction_hook(Cpu *c) {
 /* Function entry only.2EE508 has already accounted for the hit here;
  * its caller still checks stun/status after a protected reaction. */
 if(c->r[14]==MAIN+0x2ef28c && !s.fault && water_gl_scope(c->r[0]) &&
    water_gl_active() && water_gl_reaction_protected(water_gl_source_reaction_type(c->r[1]))) {
  c->r[0]=1;return;
 }
 original(c,MAIN+0x2f147c);
}
static void water_gl_muzzle_matrix(const float matrix[16],const float offset[3],float out[16]) {
 /* JP2874C08: preserve the weapon axes, translate by its model-local muzzle.
  * Keep the original FMA/rounding order, including the fourth component. */
 memcpy(out,matrix,64);
 for(unsigned k=0;k<4;k++)out[12+k]=matrix[12+k]+
  fmaf(matrix[8+k],offset[2],fmaf(matrix[k],offset[0],matrix[4+k]*offset[1]));
}
static void water_gl_muzzle_hook(Cpu *c) {
 /* Only4758C0's ordinary GL projectile branch asks actorD0(8) here.
  * Return an ephemeral muzzle matrix before native code copies it to15B0;
  * later shell updates retain that firing pose through cancellation. */
 if(c->r[14]!=MAIN+0x475c88 || c->r[1]!=8 || !(water_gl_scope(c->r[0]) || water_net_remote_gl(c->r[0]))) {
  original(c,MAIN+0x53aad8);return;
 }
 Cpu *before=active_cpu;bool outer=in_call;active_cpu=c;in_call=false;
 uint32_t equipment=read32(c->r[0]+0x23a0),matrix=0,category=0;
 uint32_t getter=equipment?read32(read32(equipment)+0xd0):0;
 uint32_t manager=read32(MAIN+0x1856b18);
 bool ok=getter && manager && invoke(getter-MAIN,equipment,1,0,0,&matrix) && matrix &&
  invoke(0x13f614,manager,9,u32(equipment+0x1380),2,&category);
 if(ok) {
  /* Host weapon meshes retain their native pivots and muzzle vectors.
   * GU model indices are never treated as JP96 model-table indices. */
  float offset[3],world[16],out[16];
  for(unsigned k=0;k<3;k++)offset[k]=f32(MAIN+0x1890250+category*16+k*4);
  for(unsigned k=0;k<16;k++)world[k]=f32(matrix+k*4);
  water_gl_muzzle_matrix(world,offset,out);
  memcpy((void*)(GB+scratch+608),out,64);c->r[0]=scratch+608;
 } else {water_set_fault(__FILE__,__LINE__);original(c,MAIN+0x53aad8);}
 active_cpu=before;in_call=outer;
}
#include "water_gl_effects.h"
#include "water_gl_camera.h"
static void water_gl_heat_begin(void) {
 if(gl.heat_owned)return;
 for(unsigned i=0;i<5;i++){gl.heat_before[i]=u32(s.actor+0x3360+4*i);put32(s.actor+0x3360+4*i,0);}
 gl.heat_owned=true;
}
static void water_gl_heat_release(void) {
 if(!gl.heat_owned)return;
 for(unsigned i=0;i<5;i++)put32(s.actor+0x3360+4*i,gl.heat_before[i]);
 gl.heat_owned=false;
}
static void water_gl_heat_sync(void) {
 if(water_gl_scope(s.actor))water_gl_heat_begin();
 else water_gl_heat_release();
}
static void water_gl_add_heat_hook(Cpu *c) {
 if(water_net_remote_gl(c->r[0])){water_net_remote_heat(c->r[0]);c->r[0]=0;return;}
 if(water_gl_scope(c->r[0])){water_gl_heat_begin();c->r[0]=0;return;}
 original(c,MAIN+0x11aa480);
}
static void water_gl_heat_tick_hook(Cpu *c) {
 bool remote=water_net_remote_gl(c->r[0]);
 if(remote || water_gl_scope(c->r[0])) {
  /* Keep cooldown's real native decrement; do not run GU-only heat timers. */
  if(remote)water_net_remote_heat(c->r[0]);else water_gl_heat_begin();
  uint32_t r=0,args[]={c->r[0],c->r[0]+0x3328};float fp[]={1};
  if(!call(MAIN+0x53aa84,args,2,fp,1,&r))water_set_fault(__FILE__,__LINE__);
  c->r[0]=r;return;
 }
 if(c->r[0]==s.actor && gl.heat_owned)water_gl_heat_release();
 original(c,MAIN+0x11aa34c);
}
static bool water_gl_shell_scope(uint32_t object) {
 if(!s.actor_valid)return false;
 uint32_t payload=read32(object+0x136c);
 if(!payload || u32(payload+4)!=0x30 || u8(payload+8)>=12)return false;
 uint32_t owner=read32(payload+12);
 return owner && ((u32(owner+12)&7)==1 || (u32(owner+12)&7)==2) && (water_gl_scope(owner) || water_net_remote_gl(owner));
}
static void water_gl_shell_contact_hook(Cpu *c) {
 if(water_bow_native_contact(c))return;
 /* Native shell virtual140 ->168E98 receives its retained HTS on stack.
  * Replace only this contact's argument, never the shared resource graph. */
 if(c->r[1]==2 && gl_shell_geometry && water_gl_shell_scope(c->r[2])) {
  uint32_t sp=c->r[13],before=u32(sp);
  put32(sp,gl_shell_geometry);original(c,MAIN+0x168e98);put32(sp,before);return;
 }
 original(c,MAIN+0x168e98);
}
static void water_gl_shell_geometry_hook(Cpu *c) {
 uint32_t bow_geometry=water_bow_native_geometry(c->r[0]);
 if(bow_geometry){c->r[0]=bow_geometry;return;}
 uint32_t wave_geometry=water_hm_wave_geometry(c->r[0]);
 if(wave_geometry){c->r[0]=wave_geometry;return;}
 if(sa_shell_geometry && water_sa_shell_scope(c->r[0])){c->r[0]=sa_shell_geometry;return;}
 /* Position/second-stage endpoints use the same native resource as contact. */
 if(gl_shell_geometry && water_gl_shell_scope(c->r[0])){c->r[0]=gl_shell_geometry;return;}
 original(c,MAIN+0x4a2210);
}
static bool water_gl_shell_geometry_ready(void) {
 if(gl_shell_geometry)return (read32(gl_shell_geometry+0x50)&0x51)==1;
 uint32_t manager=read32(MAIN+0x2126a64),type=0;
 uint32_t load=manager?read32(read32(manager)+0x30):0;
 if(!load || !invoke(0x16a4b8,0,0,0,0,&type) || !type)return false;
 uint32_t args[]={manager,type,scratch+528,1};
 return call(load,args,4,NULL,0,&gl_shell_geometry) && gl_shell_geometry &&
  (read32(gl_shell_geometry+0x50)&0x51)==1;
}
static void water_gl_hud_hook(Cpu *c) {
 /* Keep the complete native ammo/cooldown HUD. Underwater heat mechanics
  * are disabled independently by the heat hooks, not by hiding UI panes. */
 original(c,MAIN+0x6487cc);
}
static void water_gl_shell_damage_hook(Cpu *c) {
 uint32_t object=c->r[0],payload=read32(object+0x136c);
 unsigned descriptor=payload?u8(payload+8):255;
 if(descriptor>=12 || !s.actor_valid) {original(c,MAIN+0x47631c);return;}
 Cpu *old=active_cpu;active_cpu=c;
 uint32_t owner=0,sharp=0,skill=0,result=0;
 bool ok=invoke(0x4a1b6c,object,0,0,0,&owner);
 if(!ok || !(water_gl_scope(owner) || water_net_remote_gl(owner))) {
  active_cpu=old;original(c,MAIN+0x47631c);return;
 }
 uint32_t sharp_entry=read32(u32(owner)+0x1fc);
 ok=sharp_entry && invoke(sharp_entry-MAIN,owner,0,0,0,&sharp) &&
  invoke(0x2864c4,owner,176,0,0,&result);
 if(ok && result==1)skill=215;
 else if(ok) {
  ok=invoke(0x2864c4,owner,175,0,0,&result);
  if(ok && result)skill=216;
  else if(ok) {
   ok=invoke(0x2864c4,owner,287,0,0,&result);
   if(ok && result==1)skill=216;
  }
 }
 if(ok)ok=invoke(0x2864d4,owner,42,0,0,&result);
 if(ok) {
  unsigned kind=descriptor/3,type=descriptor%3;
  float scaled[2],base=(int16_t)u16(object+0x13e0);
  if(kind==3)base+=5; /* GU's selected HDS is exactly five below JP96. */
  water_gl_shell_scale(base,u16(object+0x13f8),kind,type,sharp,skill,result==1,scaled);
  *(int16_t*)(GB+object+0x13e0)=(int16_t)scaled[0];
  *(uint16_t*)(GB+object+0x13f8)=(uint16_t)scaled[1];
  c->r[0]=(uint32_t)(int32_t)scaled[0];
 } else {water_set_fault(__FILE__,__LINE__);original(c,MAIN+0x47631c);}
 active_cpu=old;
}
static void water_gl_clear_contact(void) {
    /* 168984 sets contact+5=1. Only this adapter's primary blade is owned. */
    unsigned offset=gl.contact_slot*0xb8;
    if(gl.contact_owned && u16(s.actor+0x3054+offset)==gl.contact_serial)
        *(uint8_t*)(GB+s.actor+0x3025+offset)=0;
    if(gl.contact_owned)water_net_event(WATER_NET_CLEAR,0,0);
    gl.contact_owned=false;
}
static bool water_gl_equipment(bool draw) {
    uint32_t entry=read32(u32(s.actor)+0x46c),r=0,args[]={s.actor,draw};
    if(!entry || !call(entry,args,2,NULL,0,&r))return false;
    gl.drawn=draw;return true;
}
static bool water_gl_bind(void) {
    uint32_t r=0,a=s.actor;
    /* Usual redraw: one pointer check. Loading and validation are done before
     * input activation when possible, never 27 guest calls on every draw. */
    if(gl_resource && gl_validated_resource==gl_resource && gl.bank>=8 && gl.bank<16 &&
       u32(a+0xf04+gl.bank*4)==gl_resource)return true;
    LARGE_INTEGER begun,end,freq;QueryPerformanceCounter(&begun);
    bool loaded=false,validated=false;
    if(!gl_resource) {
        uint32_t manager=read32(MAIN+0x2126a64);
        uint32_t load=manager?read32(read32(manager)+0x30):0;
        uint32_t args[]={manager,MAIN+0x2125210,scratch+400,1};
        if(!load || !call(load,args,4,NULL,0,&gl_resource) || !gl_resource)return false;
        if(!(read32(gl_resource+0x50)&1)) {
            invoke(0x887660,gl_resource,0,0,0,&r);gl_resource=0;return false;
        }
        loaded=true;
    }
    if(gl_validated_resource!=gl_resource) {
        for(unsigned clip=0;clip<61;clip++)
            if(!invoke(0xb49e54,gl_resource,clip,0,0,&r) || !r)return false;
        gl_validated_resource=gl_resource;validated=true;
    }
    unsigned available=0;
    for(unsigned bank=16;bank-->8;) {
        uint32_t value=u32(a+0xf04+bank*4);
        if(value==gl_resource){gl.bank=bank;return true;}
        if(!value && !available)available=bank;
    }
    if(!available || !invoke(0x957400,a,gl_resource,available,0,&r) ||
       u32(a+0xf04+available*4)!=gl_resource)return false;
    gl.bank=available;
    QueryPerformanceCounter(&end);QueryPerformanceFrequency(&freq);
    if(log_line && event_count++<160)
        log_line("[WaterWeapon] bank-ready bank=%u load=%u validate=%u cost_ms=%.3f\n",
            gl.bank,loaded,validated,(end.QuadPart-begun.QuadPart)*1000.0/freq.QuadPart);
    return true;
}
static void water_gl_prewarm(void) {
    if(!WATER_GS_ENABLED || !s.actor_valid || !scratch)return;
    uint32_t equipment=read32(s.actor+0x13c4);
    if(!equipment || (read32(equipment+0x4d4)&255)!=9)return;
    /* Resource-only preparation in the existing quest callback. Not-ready
     * resources can retry at entry/draw; swimming must not fault on preload. */
    (void)water_gl_bind();
    (void)water_gl_shell_geometry_ready();
    (void)water_gl_fx_ready();
}
static bool water_gl_overlay_weights(float primary,float secondary) {
 /* Source2864D04 channel0/1 ->298/3D8. Native954640 uses stride140,
  * frame500 and channel weight4F8.53A454 changes only channel1/638. */
 uint32_t r=0,args[]={s.actor};float fp[]={secondary};
 putf(s.actor+0x4f8,primary);
 return call(MAIN+0x53a454,args,1,fp,1,&r);
}
static bool water_gl_overlay_clear(void) {
 if(!gl.overlay_owned)return true;
 gl.overlay_owned=false;
 return water_gl_overlay_weights(1,0);
}
static bool water_gl_overlay(bool firing) {
 WaterGlOverlay pose=water_gl_aim_overlay(gl.aim_tilt,firing,f32(s.actor+0x500));
 if(pose.logical) {
  uint32_t r=0;gl.overlay_clip=water_gl_clip(pose.logical);
  uint32_t args[]={s.actor,1,gl.bank*1000+gl.overlay_clip,0};float fp[]={0,(float)pose.start,1};
  gl.overlay_call=true;
  bool ok=call(MAIN+0x53a06c,args,4,fp,3,&r) && r &&
   u16(s.actor+0x5f4)==gl.bank*256+gl.overlay_clip;
  gl.overlay_call=false;if(!ok)return false;
 }
 gl.overlay_owned=true;
 return water_gl_overlay_weights(pose.primary,pose.secondary);
}
static bool water_gl_aim(uint32_t tokens,float tick) {
 /* A previous-update direction token must not bypass native input
  * inhibition after the current raw stick has been cleared. */
 if(gl.camera_control_blocked || f32(s.actor+0x1464)>0 || u32(s.actor+0x1470)!=0)
  return water_gl_overlay(false);
 /* Retain GU's selected aim inversion: original2A1350..13B8 reads68
  * from this settings object and swaps the same two pairs as JP211B4F4. */
 uint32_t settings=read32(MAIN+0x188ca48);
 unsigned option=settings?u8(settings+0x68):0;
 WaterGlAim next=water_gl_aim_step((WaterGlAim){s.target_yaw,gl.aim_tilt},
  tokens|gl.previous_tokens,option,tick);
 s.target_yaw=next.yaw;gl.aim_tilt=next.tilt;
 return water_gl_overlay(false);
}
static bool water_gl_play(unsigned logical,float blend,float start) {
    unsigned clip=water_gl_clip(logical);uint32_t r=0;
    if(clip==~0u || !water_gl_overlay_weights(1,0))return false;
    gl.overlay_owned=false; /* JP2864D14 resets both weights on primary play. */
    uint32_t args[]={s.actor,0,gl.bank*1000+clip,0};float fp[]={blend,start,1};
    LARGE_INTEGER begun,end,freq;QueryPerformanceCounter(&begun);
    if(!call(MAIN+0x53a06c,args,4,fp,3,&r) || !r ||
       u16(s.actor+0x4b4)!=gl.bank*256+clip)return false;
    QueryPerformanceCounter(&end);QueryPerformanceFrequency(&freq);
    gl.logical=logical;gl.clip=clip;gl.previous=start;s.plays++;
    if(log_line && event_count++<160)
        log_line("[WaterWeapon] play request=%u motion=%u bank=%u clip=%u start=%.1f blend=%.1f area=%u drawn=%u\n",
            gl.request,logical,gl.bank,clip,start,blend,s.area,gl.drawn);
    if(log_line && clip>=10 && clip<=13 && event_count++<160)
        log_line("[WaterWeapon] equipment-transition motion=%u native_play_ms=%.3f\n",
            logical,(end.QuadPart-begun.QuadPart)*1000.0/freq.QuadPart);
    return true; /* Explicit request may replay same clip; stable idle may not. */
}
static void water_gl_root_sample(WaterGlRoot root,float frame,float out[3]) {
    float t=fminf(fmaxf(frame*2,0),(float)root.count-1);
    unsigned i=(unsigned)t,j=i+1<root.count?i+1:i;
    for(unsigned k=0;k<3;k++)out[k]=root.xyz[i][k]+(root.xyz[j][k]-root.xyz[i][k])*(t-i);
}
static bool water_gl_move(float tick,float current,bool moving) {
    WaterGlRoot root=water_gl_root(gl.clip);float before[3]={0},after[3]={0};
    if(!root.count || !isfinite(current) || !isfinite(gl.previous))return false;
    water_gl_root_sample(root,gl.previous,before);water_gl_root_sample(root,current,after);
    float local[3];
    for(unsigned i=0;i<3;i++) {
        local[i]=after[i]-before[i];
        if(current<gl.previous)local[i]+=root.xyz[root.count-1][i]-root.xyz[0][i];
    }
    (void)moving; /* JP28C7518: type9 motion1053 uses its root, no additive speed. */
    const WaterGlRecipe *recipe=NULL;
    if(gl.mode==GL_ACTION) {
        for(unsigned i=0;i<sizeof water_gl_recipes/sizeof water_gl_recipes[0];i++)
            if(water_gl_recipes[i].request==gl.request)recipe=&water_gl_recipes[i];
        /* JP287863C: phase2, [0,44), all reachable variants. */
        if(recipe && recipe->handler==0x2878404 && gl.phase==2 && current<44)
            local[2]+=4*tick*.5f;
    }
    /* JP28CCE88..F1C: scripted recoil is separate from the LMT root.
     * Variant0 has no scripted integration; variants1/2 use this curve. */
    if(gl.mode==GL_GUARD_IMPACT && gl.guard_slot!=3 && current<90) {
        float recoil=-10*sinf((current/104)*90*(2*PI)/360);
        if(gl.guard_slot==4)recoil*=.75f;
        local[2]+=recoil*tick*.5f;
    }
    /* JP28B8B74: request149 (variant8/r6=1), until frame28. */
    if(gl.mode==GL_EVADE && gl.request==149 && current<28)local[2]-=4*tick*.5f;
    memcpy(gl.move_local,local,sizeof local);gl.previous=current;
    return true;
}
static void water_gl_turn(float tick) {
 WaterGlTurn out=water_gl_turn_step((WaterGlTurn){u16(s.actor+0xfec),u16(s.actor+0xff0),
  (int16_t)s.pitch,gl.turn_lean},s.target_yaw,s.target_pitch,
  gl.mode==GL_IDLE || gl.mode==GL_SWIM || gl.mode==GL_GUARD_SWIM,tick);
 gl.turn_lean=out.lean;s.pitch=out.pitch;
 put32(s.actor+0xfec,out.yaw);put32(s.actor+0x14a0,out.yaw);
 put32(s.actor+0xfe8,(uint16_t)out.pitch);put32(s.actor+0xff0,out.roll);
}
static bool water_gl_integrate(float tick) {
    const float *local=gl.move_local;
    float yaw=u16(s.actor+0xfec)*(2*PI/65536),pitch=s.pitch*(2*PI/65536);
    float x=local[0],y=local[1]*cosf(pitch)-local[2]*sinf(pitch);
    float z=local[1]*sinf(pitch)+local[2]*cosf(pitch),dt=tick*.5f;
    stop_water_velocity();
    putf(s.actor+0x1010,(x*cosf(yaw)+z*sinf(yaw))/dt);
    putf(s.actor+0x1014,y/dt);putf(s.actor+0x1018,(z*cosf(yaw)-x*sinf(yaw))/dt);
    uint32_t r=0,args[]={s.actor};float fp[]={dt};
    return call(MAIN+0x280428,args,1,fp,1,&r);
}
static void water_gl_cancel(void) {
 gl.public_active=false;
 gl.public_motion=0;
 water_gl_hitstop_clear();
 if(water_gl_active())gl.interrupts++;
 if(gl.mode==GL_EVADE || gl.mode==GL_EVADE_RECOVERY)water_evade_window_cancel();
 water_gl_clear_contact();
 water_gl_fx_stop();
 gl_camera.active=false;
 water_gl_release_animation_hold();
 if(!water_gl_overlay_clear())water_set_fault(__FILE__,__LINE__);
 gl.aim_tilt=0;
 water_gl_reaction_set(0);
 if(!water_gl_guard_clear() || !water_gl_restore_rate())water_set_fault(__FILE__,__LINE__);
 /* Only unconsumed queue entries created by this controller are ours.
  * Emitted native objects retain their normal collision and retirement. */
 for(unsigned i=0;i<3;i++) {
  if(gl.queue_owned[i] && u32(s.actor+0x3330+4*i)==gl.queue_descriptor[i])
   *(uint8_t*)(GB+s.actor+0x332c+i)=0;
  gl.queue_descriptor[i]=0;gl.queue_owned[i]=false;
 }
 water_gl_heat_sync();gl.mode=GL_OFF;gl.logical=0;gl.table=0;
 gl.command_table=0;gl.previous_tokens=0;
 memset(gl.common,0,sizeof gl.common);
 memset(gl.previous_common,0,sizeof gl.previous_common);
 memset(gl.buffered,0,sizeof gl.buffered);
 gl.native_guard_reaction=false;gl.row_override=false;gl.chord=(WaterAttackChord){0};
 gl.turn_lean=0;
 gl.swim_remaining=0;
 gl.b_input=(WaterGlBInput){0};gl.b_tokens=0;
 gl.request_flags=0;gl.bounce_count=0;
 gl.drawn=(u8(s.actor+0x2749)&1)!=0;
}
static bool water_gl_submit(int source_index) {
 unsigned index=(unsigned)(source_index<0?-source_index:source_index);
 const WaterGlAttack *row=NULL;
 for(unsigned i=0;i<sizeof water_gl_attacks/sizeof water_gl_attacks[0];i++)
  if(water_gl_attacks[i].source==index)row=&water_gl_attacks[i];
 uint32_t native=0,r=0;
 if(!row || !u32(s.actor+0x319c) ||
  !invoke(0x2a8a88,s.actor,row->host,0,0,&native) || !span(native,56))return false;
 memcpy((void*)(GB+scratch+464),(void*)(GB+native),56);
 for(unsigned i=0;i<56;i++)if(water_gl_attack_mask[i])
  *(uint8_t*)(GB+scratch+464+i)=row->mapped[i];
 gl.row_template=row->host;gl.row_override=true;
 unsigned draw=u8(s.actor+0x2749)&8;
 if(source_index<0)*(uint8_t*)(GB+s.actor+0x2749)|=8;
 bool ok=invoke(0x2b7240,s.actor,row->contact,row->host,0,&r);
 if(source_index<0)*(uint8_t*)(GB+s.actor+0x2749)=(u8(s.actor+0x2749)&~8u)|draw;
 gl.row_override=false;
 if(ok){water_net_event(WATER_NET_GL_HIT,source_index,0);gl.contact_slot=row->contact;gl.contact_serial=u16(s.actor+0x3054+row->contact*0xb8);
  gl.contact_owned=true;gl.attacks++;*(uint8_t*)(GB+s.actor+0x3026+row->contact*0xb8)=255;}
 return ok;
}
static bool water_gl_row(Cpu *c) {
 if(gl.row_override && c->r[0]==s.actor && c->r[1]==gl.row_template && water_gl_scope(s.actor)) {
  c->r[0]=scratch+464;return true;
 }
 return false;
}
static bool water_gl_shell(unsigned kind) {
 if(!gl_shell_geometry || (read32(gl_shell_geometry+0x50)&0x51)!=1)return false;
 unsigned available=3;
 for(unsigned i=0;i<3;i++)if(!u8(s.actor+0x332c+i)){available=i;break;}
 if(available==3)return false;
 uint32_t r=0,args[]={s.actor,kind==3?0:kind,0,0};float fp[]={1};
 /* GU11A9A54 consumes queued descriptors independently of motion identity.
  * Its native type30 projectile owns collision, equipment scaling and exit. */
 if(!call(MAIN+(kind==3?0x11b086c:0x11b0544),args,4,fp,1,&r))return false;
 if(!u8(s.actor+0x332c+available))return false;
 gl.queue_descriptor[available]=u32(s.actor+0x3330+4*available);gl.queue_owned[available]=true;gl.shots++;
 water_net_event(WATER_NET_SHELL,(int)kind,0);
 if(kind==3) {
  /* JP2879B18/BB8: 3600 or2700 source ticks. GU's timer decrements
   * at60Hz. GU11B0990..A04 proves Artillery Expert/its composite IDs. */
  if(!invoke(0x2864c4,s.actor,0xaf,0,0,&r))return false;
  bool expert=r!=0;
  if(!expert){if(!invoke(0x2864c4,s.actor,0x11f,0,0,&r))return false;expert=r==1;}
  putf(s.actor+0x3328,expert?5400:7200);
  water_gl_camera_emit(65);
 }
 /* Source damage and presentation services are independent. Full-burst
  * visuals are emitted later at2/6/8, not at the damage queue's2/4/6. */
 if(kind!=2) {
  unsigned type=0,entry=read32(u32(s.actor)+0x15c);
  if(!entry || !invoke(entry-MAIN,s.actor,0x1b,0,0,&type))return false;
  static const unsigned source[]={16,18,17};
  water_gl_fx_emit(kind==3?15:source[type%3],kind==3?4:kind,false);
 }
 return true;
}
static const WaterGlRecipe *water_gl_recipe(unsigned request) {
 for(unsigned i=0;i<sizeof water_gl_recipes/sizeof water_gl_recipes[0];i++)
  if(water_gl_recipes[i].request==request)return &water_gl_recipes[i];
 return NULL;
}
static bool water_gl_contact_defaults(void) {
 /* JP2894D6C calls2894868(FF,FF) on every accepted request. Direct
  * private motion playback bypasses the corresponding GU request reset.
  *29B12C supplies the equipped type's coefficients and its existing
  *4000 state multiplier; do not inherit the previous land action's pair.
  *Source2894CE4 preserves8DC only for flags4000. */
 /* JP2894B74/84 and2894D28 reset per-request state even when the next
  *handler installs the same command table. Input history is separate. */
 /* Every accepted request follows the same cleanup, including swim and
  * guard entries. Preserve938/93C: source reset does not erase that timer. */
 water_gl_hitstop_clear();water_gl_clear_contact();
 water_gl_release_animation_hold();water_gl_fx_stop();
 if(!water_gl_guard_clear() || !water_gl_restore_rate())return false;
 gl.contact_feedback_consumed=false;
 memset(gl.buffered,0,sizeof gl.buffered);gl.command_table=0;
 gl.swim_remaining=0;gl.aim_tilt=0;
 if(!(gl.request_flags&0x4000))gl.bounce_count=0;
 gl.request_flags=0;
 uint32_t r=0;
 if(!invoke(0x29b12c,s.actor,255,255,0,&r))return false;
 if(gl.bounce_count) {
  /* GU food38 is the same repeated-bounce1.05 rule at178234..278.
   *Use its equipped skill query but retain the source byte arithmetic. */
  if(!invoke(0x2864d4,s.actor,38,0,0,&r))return false;
  if(r)*(uint8_t*)(GB+s.actor+0x2b70)=
   water_gl_bounce_coefficient(u8(s.actor+0x2b70)==110,gl.bounce_count);
 }
 return true;
}
static bool water_gl_idle_blend(float blend) {
 if(!water_gl_contact_defaults())return false;
 gl.b_input.state=0; /* JP28B32B8: ordinary return resets604. */
 gl.contact_feedback_consumed=false;gl.mode=GL_IDLE;gl.table=0x102acec0;gl.returns++;
 return water_gl_play(1050,blend,0);
}
static bool water_gl_idle(void) {return water_gl_idle_blend(4);}
static bool water_gl_swim(void) {
 if(!water_gl_contact_defaults())return false;
 /* JP28CA260 ->28C7244(0): drawn1053,20 source ticks before stopping.
  * The same interval feeds extra401C's594 gate. */
 gl.mode=GL_SWIM;gl.table=0x102acec0;gl.swim_remaining=20;
 return water_gl_play(1053,4,0);
}
static bool water_gl_guard_variant(unsigned variant) {
 if(!water_gl_contact_defaults())return false;
 bool hold=variant==1 || variant==3;
 uint32_t r=0;stop_water_velocity();
 gl.contact_feedback_consumed=false;
 if(variant==3 || !hold || (gl.mode!=GL_GUARD_START && gl.mode!=GL_GUARD))gl.guard_elapsed=0;
 gl.mode=hold?GL_GUARD:GL_GUARD_START;gl.table=hold?0x102aca00:0;
 if(!(u32(s.actor+0x2510)&0x10)) {
  if(!invoke(0x283238,s.actor,0,0x10,0,&r))return false;
  gl.guard_owned=true;
 }
 return water_gl_play(hold?1055:variant==2?1070:1054,variant==3?4:2,variant==3?4:0);
}
static bool water_gl_guard(bool hold) {return water_gl_guard_variant(hold?1:0);}
static bool water_gl_guard_swim(void) {
 /* JP28CD358 ->1059/4/0, guard610=50, minimum10 source ticks.
  * Its six command rows are byte-identical to the stationary guard table. */
 if(!water_gl_contact_defaults())return false;
 
 if(!(u32(s.actor+0x2510)&0x10)) {
  uint32_t r=0;
  if(!invoke(0x283238,s.actor,0,0x10,0,&r))return false;
  gl.guard_owned=true;
 }
 gl.mode=GL_GUARD_SWIM;gl.table=0x102acae0;gl.guard_elapsed=10;
 gl.contact_feedback_consumed=false;
 return water_gl_play(1059,4,0);
}
static bool water_gl_segment(const WaterGlRecipe *r,bool main) {
 gl.phase=main?2:1;unsigned phase=main?1:0;
 if(r->tp==phase)gl.table=r->table;
 if(main && r->handler==0x2878404)gl.table=0x102ac600;
 if(!water_gl_play(main?r->main:r->prefix,main?r->mb:r->pb,main?r->ms:r->ps))return false;
 /* Source handlers install these timers on descriptor entry, not when
  * the attack first contacts a target or reaches its visual hit frame. */
 if((r->request==51 && !main) || (r->request==71 && main))water_gl_reaction_set(40);
 else if(r->request==73 && main)water_gl_reaction_set(33);
 else if(r->request==66 && main)water_gl_reaction_set(30);
 else if((r->request==67 || r->request==68 || r->request==77) && main)water_gl_reaction_set(25);
 if(r->ap==phase && r->attack && !water_gl_submit(r->attack))return false;
 if(r->handler==0x2878738 && gl.variant!=10 && !gl.fired &&
   (main || gl.variant==0 || gl.variant==3 || gl.variant==5)) {
  if(gl.variant!=2){gl.fired=true;return water_gl_shell(gl.variant>=7 && gl.variant<=9?1:0);}
 }
 return true;
}
static bool water_gl_request(unsigned request) {
 const WaterGlRecipe *r=water_gl_recipe(request);uint32_t result=0;
 if(!water_gl_contact_defaults())return false;
 stop_water_velocity();gl.table=0;gl.request=request;gl.starts++;
 gl.elapsed=0;gl.phase=0;gl.fired=false;gl.burst_index=gl.burst_fired=0;
 gl.burst_fx_index=gl.burst_fx_fired=0;gl.reload_fx_fired=gl.prepare_fx_fired=false;
 gl.contact_feedback_consumed=false; /* JP2894D98: reset once per request. */
 if(request==2 || request==46 || request==83+1000) {
  bool draw=request==2;gl.mode=draw?GL_DRAW:GL_SHEATHE;
  return water_gl_equipment(draw) && water_gl_play(draw?1051:request==46?1052:1057,4,0);
 }
 if(!r)return false;
 gl.mode=GL_ACTION;gl.variant=r->variant;
 water_gl_reaction_refresh(r);
 if(r->handler==0x2879018){gl.phase=1;return water_gl_play(request==90?1184:1156,4,0);}
 if(r->handler==0x2878738) {
  gl.saved_ammo=u8(s.actor+0x2b82);
  unsigned consume=gl.variant==10?gl.saved_ammo:1;
  if(!gl.saved_ammo || !invoke(0x2ad4f4,s.actor,(uint32_t)-(int)consume,0,0,&result))return false;
  if(gl.variant==10){water_gl_fx_burst_entry(gl.saved_ammo);water_gl_camera_emit(65);}
 } else if(r->handler==0x2879dcc) {
  if(!invoke(0x2ad4f4,s.actor,gl.variant<2?u8(s.actor+0x2b84):1,0,0,&result))return false;
 }
 bool ok=water_gl_segment(r,r->prefix==65535);
 if(ok && r->handler==0x2878294 && r->variant==4 && gl.bounce_count<100)
  gl.bounce_count++; /* JP2878348 ->28A5844, after descriptor entry. */
 return ok;
}
/* JP286B13C..260 weapon tokens. Common shoulder/X/A flags are supplied by
 * the already-existing GU producer and two-source-tick chord resolver. */
static uint32_t water_gl_tokens(unsigned latch,uint16_t held,uint16_t angle,bool moving) {
 uint32_t out=(latch&0xb)?1u<<14:0;
 if(latch&8){out|=(1u<<9)|(1u<<5)|(1u<<6);if(held&0x80)out|=1u<<17;}
 if(latch&1){out|=(1u<<0)|(1u<<1)|(1u<<8)|(1u<<13)|(1u<<16);if(held&0x80)out|=1u<<7;}
 if(latch&2){out|=(1u<<12)|(1u<<2);if(held&0x80)out|=1u<<3;
  if(gl.stick.magnitude>=50 && water_gl_angle_in(gl.direction_angle,0xa000,0xe000))out|=1u<<15;}
 if((held&0xa0)==0xa0)out|=1u<<4;
 if(gl.stick.magnitude>=50 && water_gl_angle_in(gl.direction_angle,0x6000,0xa000))out|=1u<<10;
 else if(gl.stick.magnitude>=50 && water_gl_angle_in(gl.direction_angle,0xe000,0x2000))out|=1u<<11;
 if(moving && angle>=0x2000 && angle<=0x6000)out|=1u<<18;
 else if(moving && angle>=0xa000 && angle<=0xe000)out|=1u<<19;
 return out;
}
static bool water_gl_evade(unsigned request) {
 if(!water_gl_contact_defaults())return false;
 bool slam=gl.mode==GL_ACTION && (gl.request==86 || gl.request==92 || gl.request==93);
 unsigned logical=request==23?1064:request==24?1066:request==100?1068:request==101?1069:
  request==140?(slam?1072:1061):request==141?(slam?1071:1060):(slam?1073:1062);
 
 gl.contact_feedback_consumed=false;
 gl.mode=GL_EVADE;gl.table=(request==23 || request==24)?0:0x102acbc0;
 gl.request=request;gl.chord=(WaterAttackChord){0};
 return water_gl_play(logical,4,0) && water_evade_window_begin();
}
static bool water_gl_contact_grade(unsigned *grade) {
 /* JP2899DB0 aggregates both active contacts. GU2A87A8 additionally applies
  * styles, contact flags and later-game skills, so it is not the source rule. */
 *grade=255;
 for(unsigned i=0;i<2;i++) {
  uint32_t contact=s.actor+0x3020+i*0xb8;unsigned value=u8(contact+6);
  if(u8(contact+5) && value!=255 && (*grade==255 || value>*grade))*grade=value;
 }
 if(*grade!=0)return true;
 /* Native base Mind's Eye87 and its equipment composites supply source24.
  * Each uses the same native skill query; do not import GU's bounce cycle88. */
 const unsigned skills[]={87,303,278,296};uint32_t r=0;
 for(unsigned i=0;i<sizeof skills/sizeof skills[0];i++) {
  if(!invoke(0x2864c4,s.actor,skills[i],0,0,&r))return false;
  if(r){*grade=2;return true;}
 }
 /* JP285F268(mask1)/REC+D74: the native state bit and counter getters are
  * virtual208 (26941C) and virtual20C (269430), respectively. */
 if((u32(s.actor+0x2858)&1) && u8(s.actor+0x29dc)>=2)*grade=2;
 return true;
}
static bool water_gl_contact_feedback(void) {
 if(gl.contact_feedback_consumed)return true;
 unsigned grade=255;
 if(!water_gl_contact_grade(&grade))return false;
 if(grade>5)return true;
 gl.contact_feedback_consumed=true;
 /* JP2877FD8 with the slam's threshold -1 has no AF2 timeout branch. */
 if(grade<=1 || grade==5)water_gl_camera_emit(0);
 return true;
}
static bool water_gl_surface_test(bool valid,float height,float y) {
 /* JP2866F48, inclusive endpoints. No plane means no near-surface gate. */
 return valid && y>=height-50 && y<=height+50;
}
static bool water_gl_surface_height(float *height) {
 /* JP289084C/28A2CF4 obtain query-class4 from the current scene. This map
  * retains the source collision coordinates; use its actual water polygons,
  * including their XZ extent. Camp's ledge probe Y50 is a different class.
  * Only the predicate is bridged here; no collision/position writes. */
 unsigned area=u8(s.actor+0x1054);
 if(area>=4)return false;
 float x=f32(s.actor+0x40),z=f32(s.actor+0x48);
 for(unsigned i=water_gl_surface_ranges[area];i<water_gl_surface_ranges[area+1];i++) {
  const float *t=water_gl_surface_triangles[i];float side[3];
  for(unsigned k=0;k<3;k++) {
   unsigned next=(k+1)%3;
   side[k]=(t[2*next]-t[2*k])*(z-t[2*k+1])-(t[2*next+1]-t[2*k+1])*(x-t[2*k]);
  }
  if((side[0]>=0 && side[1]>=0 && side[2]>=0) || (side[0]<=0 && side[1]<=0 && side[2]<=0)) {
   *height=water_gl_surface_heights[area];return true;
  }
 }
 return false;
}
static bool water_gl_near_surface(void) {
 float height;
 return water_gl_surface_height(&height) && water_gl_surface_test(true,height,f32(s.actor+0x44));
}
static void water_gl_late_weapon_event(unsigned logical,float previous,float current) {
 if(gl.logical!=logical)return;
 /* JP287C0C4..100: actor strictly80 below the actual water plane AND
  * camera below it. Do not replace the map query with an infiniteY0 plane. */
 float height;uint32_t manager=read32(MAIN+0x2126504),camera=manager?read32(manager+84):0;
 if(!water_gl_surface_height(&height) || !(f32(s.actor+0x44)<height-80) ||
    !camera || !(f32(camera+68)<height))return;
 static const struct {unsigned motion,frame,selector;float scale;} events[]={
  {1150,6,25,1},{1151,6,25,1},{1152,28,25,1},
  {1155,32,26,1},{1155,35,25,1},{1157,4,25,1.6f},
  {1158,50,26,1},{1158,52,25,1},{1177,50,26,1},
  {1177,52,25,1},{1178,5,25,1}
 };
 /*1187/1188 are the two aiming overlays of1157. The source motion
  * identity bridge retains1157, so this emits once for all three poses. */
 for(unsigned i=0;i<sizeof events/sizeof events[0];i++) {
  if(events[i].motion==logical && previous<events[i].frame && current>=events[i].frame)
   water_gl_fx_common(events[i].selector,events[i].scale);
 }
 if(logical==1177 && previous<63 && current>=63)water_gl_fx_late_weapon();
}
/* The three public idle rows belong to GU's shared quest/interaction/script
 * owners. Keep their selection and accounting in the native systems; these
 * owners use GU presentation until their water clips are adapted separately. */
static uint32_t water_gl_quest(void) {return u32(MAIN+0x188ad90);}
static bool water_weapon_public_request(unsigned request,bool *accepted,
        bool *public_active,void (*cancel)(void)) {
 *accepted=false;
 uint32_t a=s.actor,r=0;unsigned group=1,slot=18;
 if(request==248) {
  if(!invoke(0x2b98dc,a,0,0,0,&r))return false;
  group=2048;slot=r;
 } else if(request==246) {
  unsigned phase=u8(water_gl_quest()+0x50);
  if(phase!=4 && phase!=5 && phase!=6 && phase!=7 && phase!=9)return true;
  uint32_t special=0,alternate=0;
  uint32_t entry=read32(u32(a)+0x270);
  if(!invoke(entry-MAIN,a,0,0,0,&special))return false;
  if(special==1) {group=1;slot=186;}
  else {
   entry=read32(u32(a)+0x310);
   if(!invoke(entry-MAIN,a,0,0,0,&alternate))return false;
   group=512;
   if(phase==4 || phase==9)slot=alternate==1?3:2;
   else if(phase==7)slot=alternate==1?10:9;
   else if(alternate==1) {group=4;slot=19;}
   else slot=phase==5?4:5;
  }
 }
 if(!release_running())return false;
 cancel();stop_water_velocity();
 s.swimming=false;s.reaction_pending=false;s.clip=~0u;s.pitch=0;
 put32(a+0xfe8,0);orientation(a,0);
 /* These GU handlers have no native underwater mode. Avoid GU air rules. */
 *(uint8_t*)(GB+a+0x2505)=0;
 if(!invoke(0x2831e0,a,group,slot,0,&r))return false;
 *public_active=true;
 *accepted=true;
 return true;
}
static bool water_gl_public_request(unsigned request,bool *accepted) {
 return water_weapon_public_request(request,accepted,&gl.public_active,water_gl_cancel);
}
static bool water_gl_public_owner(void) {
 unsigned group=u16(s.actor+0x2506),slot=u16(s.actor+0x250a);
 return group==512 || group==2048 || (group==1 && (slot==186 || (slot>=18 && slot<=20))) ||
  (group==4 && slot==19);
}
static bool water_gl_public_interaction(uint32_t actor) {
 return gl.public_active && actor==s.actor && s.actor_valid && !s.fault &&
  !forced(actor) && u8(actor+0x1054)==s.area && water_gl_type(actor) &&
  u16(actor+0x2506)==1 && (u16(actor+0x250a)==18 || u16(actor+0x250a)==19);
}
static bool water_gl_extra(unsigned condition) {
 unsigned grade=255;
 switch(condition) {
 case 0:return true;
 case 1:return f32(s.actor+0x13e0)>=150;
 case 2:return gl.mode!=GL_GUARD_SWIM; /* sole extra2 row targets5:15 */
 case 16:return u8(s.actor+0x2b82)<u8(s.actor+0x2b84);
 case 18:return (int32_t)u32(s.actor+0x2898)>=50; /* source signed stun768 */
 case 22:return !water_gl_near_surface();
 case 23:return f32(s.actor+0x13e0)>=150 && !water_gl_near_surface();
 case 39:return (u8(s.actor+0x26d8)&1)!=0;
 case 46:
  /* JP BD1 is written even when BD0 is empty. GU2548/2544 retain this
   * producer/consumer contract; GU1068 bit5 reserves native traversal. */
  if(u8(s.actor+0x1068)&0x20)return false;
  *(uint8_t*)(GB+s.actor+0x2548)=1;
  return u32(s.actor+0x2544)!=0;
 case 47: {
  uint32_t result=0;
  if(u32(s.actor+0x2770)&4)return false;
  return invoke(0x3a5ed0,water_gl_quest(),5,1,0,&result) && result!=0;
 }
 case 0x401c:
  /* Original28A2098/285D814 clears E00 for type9 owned families.
   * The special common68/69/71 owners do not enter this branch. */
  return (gl.mode==GL_IDLE || gl.mode==GL_SWIM) && gl.swim_remaining<=0;
 case 57:
  return !gl.contact_feedback_consumed && water_gl_contact_grade(&grade) &&
   (grade<=1 || grade==5);
 case 58:case 59: {
  uint32_t sharp=0,entry=read32(u32(s.actor)+0x1fc);
  if(!entry || !invoke(entry-MAIN,s.actor,0,0,0,&sharp))return false;
  bool loaded=u8(s.actor+0x2b82)>0 && sharp!=0;
  return condition==58?loaded:!loaded;
 }
 case 60: {
  float now=f32(s.actor+0x3328),prev=gl.cooldown_previous;
  return !((prev<0 && now>=0) || (now<=0 && prev>0) || (now==0 && prev==0));
 }
 default:return false;
 }
}
static void water_gl_read_stick(bool restricted) {
 /* GU3DE258 reads the selected native controller before dividing each axis
  * by256 and discarding precision. Read those same raw fields, then apply
  * JP20DF604. actor1410 is a radius capped at127, not a JP32767 value. */
 /* This raw-device read bypasses GU27C97C's zeroed input record. Apply
  * its timer/state gate before using the stick for movement or aiming. */
 gl.stick=restricted?(WaterGlStick){0}:water_weapon_raw_stick();
}
static void water_gl_read_direction(void) {
 /* GU2A79F4/27E690: nonzero2540 selects the raw reference. JP286B640
  * stores the inverse option at279. Retain the chosen reference semantics,
  * not the numeric option value. No GU282F58 extra direction gate. */
 gl.direction_projected=u32(s.actor+0x2540)==0;
 WaterGlRequestAngles camera=water_weapon_camera_angles();
 uint16_t camera_yaw=camera.yaw;gl.camera_pitch=camera.pitch;
 gl.camera_yaw=camera_yaw;
 /* JP28698F0 uses REC180 (target), not REC120 (body). The common
  * swimmer retains that target separately while its body catches up. */
 gl.direction_angle=water_gl_relative_angle(gl.stick.angle,gl.direction_projected,s.target_yaw,camera_yaw);
}
static bool water_gl_common_token(unsigned token,uint16_t fresh,uint16_t held,bool moving,uint16_t angle) {
 (void)angle;
 uint16_t direction=gl.direction_angle;
 bool directional=gl.stick.magnitude>=50;
 switch(token) {
 case 4:return (fresh&0x80)!=0;
 case 13:return (fresh&0x10)!=0;
 case 14:return (fresh&0x10)!=0; /* JP286A088..094: same fresh Y as13. */
 case 17:return (held&0x40)!=0; /* source common shoulder, GU option resolved below */
 case 28:return (held&0x40)!=0; /* JP286A194..1F8: held source shoulder80. */
 case 32:case 48:return (gl.b_tokens&1)!=0;
 case 33:case 49:return (gl.b_tokens&2)!=0;
 case 79:return (gl.b_tokens&4)!=0;
 case 62:return (fresh&0x80) && directional && water_gl_angle_in(direction,0xdc72,0x238e);
 case 63:return (fresh&0x80) && directional && water_gl_angle_in(direction,0x5c72,0xa38e);
 case 64:return (fresh&0x80) && (gl.direction_projected?directional:moving) && water_gl_angle_in(direction,0x238e,0x5c72);
 case 65:return (fresh&0x80) && (gl.direction_projected?directional:moving) && water_gl_angle_in(direction,0xa38e,0xdc72);
 case 80:return (fresh&0x80) && directional && direction>0xa38e && direction<0xdc72 && gl.stick.magnitude<20000;
 default:return false;
 }
}
static const unsigned water_gl_common_ids[]={4,13,14,17,28,32,33,48,49,62,63,64,65,79,80};
static bool water_gl_common_has(const uint32_t *bits,unsigned token) {
 return token<96 && (bits[token/32]&(1u<<(token%32)))!=0;
}
static unsigned water_gl_sheathed_evade(bool moving) {
 /* JP102B8290 rows11..14, after draw guard and before ordinary draw.
  * Common query2869D98 accepts either update; condition23 uses today's
  * movement magnitude. All four rows require at least150 stamina. */
 if(!water_gl_extra(1))return 0;
 const unsigned ids[]={4,79,32,33},requests[]={27,27,23,24};
 for(unsigned i=0;i<4;i++) {
  if(i!=1 && !moving)continue;
  if(!water_gl_common_has(gl.common,ids[i]) && !water_gl_common_has(gl.previous_common,ids[i]))continue;
  if(i==2 && !water_gl_extra(23))continue;
  return requests[i];
 }
 return 0;
}
static void water_gl_swim_target(void) {
 /* JP28C7618/28CD450: only the moving owner calls286C130 then28C7110.
  * In the neutral43/44 path, pitch decays300 after camera projection.
  * JPHD v96 has no43/44 producer (input-reachability.json). The source
  * camera+12A surface-state bridge remains separate from these keys. */
 WaterGlRequestAngles target=water_gl_camera_target(gl.camera_yaw,gl.camera_pitch,
  gl.stick.angle,gl_boundary.surface_state!=0,s.target_pitch);
 s.target_yaw=target.yaw;
 s.target_pitch=water_gl_pitch_adjust(target.pitch,false,false,false);
}
static void water_gl_common_produce(uint16_t fresh,uint16_t held,bool moving,uint16_t angle) {
 /* JP2869D98 queries the complete current/previous token arrays. In
  * particular a directional token cannot be reconstructed with today's
  * angle, and a held token must survive its release for one source update. */
 memset(gl.common,0,sizeof gl.common);
 for(unsigned i=0;i<sizeof water_gl_common_ids/sizeof water_gl_common_ids[0];i++) {
  unsigned id=water_gl_common_ids[i];
  if(water_gl_common_token(id,fresh,held,moving,angle))gl.common[id/32]|=1u<<(id%32);
 }
}
static bool water_gl_direction(uint32_t mask,uint16_t angle) {
 /* The four reachable condition26 rows all select this source mask. */
 (void)angle;
 return mask==0x20000000 && gl.stick.magnitude>=50 && water_gl_angle_in(gl.direction_angle,0x2000,0x6000);
}
static void water_gl_command_angles(const WaterGlCommand *c) {
 gl.request_flags=c->flags;
 WaterGlRequestAngles out=water_gl_request_angles(c->flags,(c->condition&0x4000)!=0,
  gl.stick.magnitude,gl.stick.angle,gl.direction_projected,
  gl.camera_yaw,s.target_yaw,s.target_pitch);
 s.target_yaw=out.yaw;s.target_pitch=out.pitch;
}
static bool water_gl_commands_step(uint32_t tokens,bool moving,uint16_t angle,bool *taken) {
 *taken=false;float frame=f32(s.actor+0x500);
 uint32_t table=gl.table==0x102acae0?0x102aca00:gl.table;
 if(gl.command_table!=gl.table) {
  gl.command_table=gl.table;memset(gl.buffered,0,sizeof gl.buffered);
 }
 for(unsigned i=0;i<sizeof water_gl_commands/sizeof water_gl_commands[0];i++) {
  const WaterGlCommand *c=&water_gl_commands[i];
  if(c->table!=table || (c->hi>0 && frame>c->hi) || frame<c->lo-c->buffer)continue;
  unsigned condition=c->condition&0x3fff;bool match=false;
  if(condition==0)match=true;
  else if(condition==25 || condition==26 || condition==29) {
   match=c->token<32 && ((tokens|gl.previous_tokens)&(1u<<c->token));
   if(condition==29)match=match && moving;
   if(condition==26)match=match && water_gl_direction(c->direction,angle);
  } else if(condition==22 || condition==23)
   match=(water_gl_common_has(gl.common,c->token) || water_gl_common_has(gl.previous_common,c->token)) &&
    (condition!=23 || moving);
  else if(condition==9)match=gl.stick.magnitude>=25000;
  if(match)gl.buffered[i]=1;
  if(frame<c->lo)continue;
  match=match || (c->buffer>0 && gl.buffered[i]);
  if(!match)continue;
  if((c->condition&0x8000) && !water_gl_extra(c->extra)){gl.buffered[i]=0;continue;}
  unsigned group=c->group;
  /* Apply only after acceptance by a connected owner. Pending public
   * targets must not change a pose and then fall through to another row. */
  bool connected=(group==132 && c->request==4) ||
   (group==137 && c->request==246) || (group==139 && c->request==248) ||
   (group==0 && c->request==158) ||
   (group==6 && c->request==35) ||
   (group==4 && water_gl_recipe(c->request)) || (group==5 && (c->request==7 || c->request==15)) ||
   (group==1 && c->request==6) || (group==0 && (c->request==46 || c->request==83 ||
    c->request==23 || c->request==24 || (c->request>=100 && c->request<=101) ||
    (c->request>=140 && c->request<=142) || c->request==149));
  if(!connected)continue;
  /* JP289D8B8/r17 accepts an already-active movement owner without a
   * new request, angle write or animation restart. */
  if(group==1 && c->request==6 && gl.mode==GL_SWIM){*taken=true;return true;}
  if((group==137 && c->request==246) || (group==139 && c->request==248) ||
     (group==0 && c->request==158)) {
   if(!water_gl_public_request(c->request,taken))return false;
   if(*taken)return true;
   continue;
  }
  water_gl_command_angles(c);
  if(group==6 && c->request==35) {
   /* JP28AFD84 request35 ->28AC378(mode1). The shared water stun
    * owner already runs that recovery using native64:26 admission. */
   *taken=true;return water_weapon_request_stun();
  }
  if(group==132 && c->request==4){*taken=true;return water_gl_guard(false);}
  if(group==4 && water_gl_recipe(c->request)){*taken=true;return water_gl_request(c->request);}
  if(group==5 && c->request==7){*taken=true;return water_gl_guard(true);}
  if(group==5 && c->request==15){*taken=true;return water_gl_guard_swim();}
  if(group==1 && c->request==6){*taken=true;return water_gl_swim();}
  if(group==0 && (c->request==46 || c->request==83)) {
   *taken=true;return water_gl_request(c->request==46?46:1083);
  }
  if(group==0 && (c->request==23 || c->request==24 || (c->request>=100 && c->request<=101) ||
    (c->request>=140 && c->request<=142) || c->request==149)) {
   *taken=true;return water_gl_evade(c->request);
  }
 }
 return true;
}
static bool water_gl_tick(float tick) {
 if(!WATER_GS_ENABLED)return false;
 uint32_t a=s.actor,r=0;
 if(!water_gl_type(a)){if(water_gl_active())water_gl_cancel();return false;}
#ifndef MHGU_GUEST_NRO
 DWORD foreground=0;GetWindowThreadProcessId(GetForegroundWindow(),&foreground);
 if(foreground!=GetCurrentProcessId()){if(water_gl_active()){stop_water_velocity();return true;}return false;}
#endif
 water_gl_reaction_clock(tick);
 water_gl_fx_tick(tick);
 if(gl.swim_remaining>0)gl.swim_remaining-=tick*.5f;
 uint16_t fresh=u16(a+0x13f8),held=u16(a+0x13f4);
 if(!invoke(0x65f93c,0,0,0,0,&r)){water_set_fault(__FILE__,__LINE__);return true;}
 uint16_t shoulder=(uint16_t)r,source_fresh=water_attack_from_gu(fresh,shoulder),source_held=water_attack_from_gu(held,shoulder);
 bool input_restricted=f32(a+0x1464)>0 || u32(a+0x1470)!=0;
 water_gl_read_stick(input_restricted);
 water_gl_read_direction();
 bool moving=gl.stick.magnitude>=12000;
 uint16_t angle=gl.stick.angle,common_held=(held&~0x40u)|((held&shoulder)?0x40:0);
 /* JP5F8/5FC is a B-action gate, independent of native input admission.
  * Closing a menu must not freeze attacks, camera or the entity clock. */
 gl.b_tokens=water_gl_b_step(&gl.b_input,(fresh&0x80)!=0,(held&0x80)!=0,
  input_restricted,input_restricted?1:gl_boundary.menu.current,tick*.5f,gl.stick);
 water_gl_common_produce(fresh,common_held,moving,angle);
 uint8_t latch=water_attack_chord(&gl.chord,source_fresh,source_held,tick*.5f);
 if(latch&1)gl.common[0]|=(1u<<10)|(1u<<11);
 if((source_held&0x80) && (latch&9))gl.common[0]|=1u<<15;
 if((source_held&0x80) && (latch&8))gl.common[0]|=1u<<18;
 if(!water_gl_active()) {
  if(s.evading || s.native_item) {
   memcpy(gl.previous_common,gl.common,sizeof gl.common);return false;
  }
  if((int32_t)u32(a+0x2898)>=50) {
   if(!water_weapon_request_stun())water_set_fault(__FILE__,__LINE__);
   return true;
  }
  bool drawn=(u8(a+0x2749)&1)!=0;
  uint32_t common=gl.common[0]|gl.previous_common[0];
  bool attack_state=water_weapon_sheathed_attack_state();
  /* Rows9/10: common18+extra3 or common15+extra37 ->GL5:12. */
  bool draw_guard=!drawn && (common&(1u<<(attack_state?18:15)));
  if(!drawn && !draw_guard) {
   unsigned evade=water_gl_sheathed_evade(moving);
   if(evade) {
    if(!begin_water_evade_clip(evade==27?23:evade==23?3:4))water_set_fault(__FILE__,__LINE__);
    memcpy(gl.previous_common,gl.common,sizeof gl.common);
    if(s.evading)water_turn(0x71c,0x71c,tick);
    return true;
   }
   if(!(common&(1u<<10))){memcpy(gl.previous_common,gl.common,sizeof gl.common);return false;}
  }
  if(!release_running() || !water_gl_bind()){water_set_fault(__FILE__,__LINE__);return true;}
  s.clip=~0u;gl.drawn=drawn;gl.chord=(WaterAttackChord){0};water_gl_heat_begin();
  /* Source group5 requests6/12 orient to the stick even without4000. */
  if(draw_guard)water_weapon_draw_guard_target(gl.stick,gl.camera_yaw);
  /* Ordinary idle/stop selects0:2. Swim/sprint selects132:3 ->4:51. */
  bool ok=draw_guard?(water_gl_equipment(true) && water_gl_guard_variant(2)):
   drawn?water_gl_idle():attack_state?(water_gl_equipment(true) && water_gl_request(51)):
   water_gl_request(2);
  memcpy(gl.previous_common,gl.common,sizeof gl.common);
  if(!ok)water_set_fault(__FILE__,__LINE__);stop_water_velocity();return true;
 }
 water_gl_heat_begin();
 uint32_t tokens=water_gl_tokens(latch,source_held,angle,moving);
 float current=f32(a+0x500),previous=gl.previous;unsigned event_logical=gl.logical;
 bool done=complete(),ok=true,taken=false;
 if(gl.mode==GL_IDLE || gl.mode==GL_SWIM) {
  ok=water_gl_move(tick,current,false);
  bool swim_moving=gl.stick.magnitude>=25000;
  if(gl.mode==GL_SWIM && swim_moving)water_gl_swim_target();
  if(ok)ok=water_gl_commands_step(tokens,moving,angle,&taken);
  if(gl.public_active)return true;
  if(ok && !taken && gl.mode==GL_SWIM && !swim_moving && gl.swim_remaining<=0)
   ok=water_gl_idle_blend(10);
 } else {
  ok=water_gl_move(tick,current,false);
  if(ok && gl.table)ok=water_gl_commands_step(tokens,moving,angle,&taken);
  if(ok && !taken && gl.mode==GL_ACTION) {
   const WaterGlRecipe *recipe=water_gl_recipe(gl.request);
   water_gl_reaction_refresh(recipe);
   if(recipe->handler==0x2879018) {
    if(gl.phase==1 && current>=40 && !gl.prepare_fx_fired) {
     gl.prepare_fx_fired=true;water_gl_fx_emit(4,4,true);
    }
    if(gl.phase==1 && done){gl.phase=2;gl.elapsed=0;ok=water_gl_play(1167,0,0);}
    else if(gl.phase==2) {
     gl.elapsed+=tick*.5f;
     if(gl.elapsed>=50) {
      gl.phase=3;ok=water_gl_play(1157,0,0);
      water_gl_reaction_set(10);
      if(ok)ok=water_gl_overlay(true);
     } else ok=water_gl_aim(tokens,tick);
    }
    else if(gl.phase==3 && !gl.fired && previous<2 && current>=2){
     gl.fired=true;water_gl_fx_stop();ok=water_gl_shell(3);
    }
    else if(gl.phase==3 && done)ok=water_gl_idle_blend(6);
   } else if(recipe->handler==0x287a550) {
    gl.elapsed+=tick*.5f;
    if(gl.elapsed>=30){static const unsigned next[]={80,82,84,84};water_gl_reaction_set(30);water_gl_camera_emit(0);ok=water_gl_request(next[gl.variant]);}
    else if(previous<30 && current>=30 && !gl.prepare_fx_fired) {
     /* JP287A6D0 tests elapsed30 before its animation crossing30. The
      * start10 variant can reach this cue before the timed handoff. */
     gl.prepare_fx_fired=true;water_gl_fx_emit(7,0,true);
    }
   } else if(gl.phase==1 && done)ok=water_gl_segment(recipe,true);
   else if(gl.phase==2) {
    if(recipe->handler==0x2879dcc && !gl.reload_fx_fired && current>=(gl.logical==1153?38:34)) {
     gl.reload_fx_fired=true;water_gl_fx_emit(gl.logical==1153?9:8,0,false);
    }
    /* JP287863C/6DC: the second mode2 test is reached only after the
     * [0,44) advance. It selects the table during [44,60), then retains it. */
    if(recipe->handler==0x2878404 && current>=44 && current<60)gl.table=0x102ac6a0;
    if(recipe->handler==0x2878738) {
     /* JP22775B0 and GU53A0D8 both test the remaining channel0 blend.
      * Variant2 fires only once that blend has ended. */
     if(gl.variant==2 && !gl.fired) {
      if(f32(a+0x4f4)>0)water_gl_animation_hold(1);
      else {gl.fired=true;ok=water_gl_shell(0);}
     }
     if(gl.variant>=7 && gl.variant<=9) {
      if(current>=14)water_gl_animation_hold(2);
      if(!gl.rate_owned)ok=ok && water_gl_rate(1.25f);
     }
     if(gl.variant==10) {
      /* Source102A8DEC services at2/4/6, two/two/remainder shots. */
      static const float times[]={2,4,6};
      while(ok && gl.burst_index<3 && current>=times[gl.burst_index]) {
       unsigned count=gl.saved_ammo-gl.burst_fired;if(count>2)count=2;
       for(unsigned i=0;ok && i<count;i++){ok=water_gl_shell(2);gl.burst_fired++;}
       gl.burst_index++;
      }
      /* JP28755F4's water selectors19/21/20 and per-emitter scatter,
       * independently scheduled by presentation counts in102A8DEC. */
      static const float visual_times[]={2,6,8};
      while(gl.burst_fx_index<3 && current>=visual_times[gl.burst_fx_index]) {
       unsigned type=0,entry=read32(u32(a)+0x15c);
       if(!entry || !invoke(entry-MAIN,a,0x1b,0,0,&type)){ok=false;break;}
       unsigned count=gl.saved_ammo-gl.burst_fx_fired;if(count>2)count=2;
       for(unsigned i=0;ok && i<count;i++) {
        ok=water_gl_fx_burst(type,gl.saved_ammo,gl.burst_fx_fired);gl.burst_fx_fired++;
       }
       gl.burst_fx_index++;
      }
     }
    }
    if(ok && !done && recipe->handler==0x287a878)ok=water_gl_contact_feedback();
    if(ok && done) {
     if(recipe->handler==0x2878ec8)ok=water_gl_guard(true);
     else if(gl.request==76)ok=water_gl_guard_variant(3); /* source5:19 */
     else ok=water_gl_idle_blend(recipe->handler==0x2878294 || recipe->handler==0x2878738?6:4);
    }
   }
  } else if(ok && !taken && gl.mode==GL_GUARD_SWIM) {
   gl.guard_elapsed-=tick*.5f;
   if(moving) {
    water_gl_swim_target();
    if(!(source_held&0x80))ok=water_gl_guard(true);
   } else if(gl.guard_elapsed<=0)ok=water_gl_guard(true);
  } else if(ok && !taken && gl.mode==GL_DRAW && done)ok=water_gl_idle();
  else if(ok && !taken && gl.mode==GL_SHEATHE && done) {
   gl.mode=GL_OFF;gl.logical=0;gl.chord=(WaterAttackChord){0};
   s.clip=~0u;s.stop_delay=moving?20:0;ok=play(moving?9:0,4);
  } else if(ok && !taken && (gl.mode==GL_GUARD_START || gl.mode==GL_GUARD || gl.mode==GL_GUARD_END)) {
   gl.guard_elapsed+=tick*.5f;
   if(gl.mode==GL_GUARD_START && done)ok=water_gl_guard(true);
   else if(gl.mode==GL_GUARD && !(source_held&0x80) && gl.guard_elapsed>16) {
    gl.mode=GL_GUARD_END;gl.table=0;ok=water_gl_guard_clear() && water_gl_play(1056,2,0);
   } else if(gl.mode==GL_GUARD_END && done)ok=water_gl_idle();
  } else if(ok && !taken && gl.mode==GL_EVADE) {
   water_evade_window_tick(tick);
   if(done) {
    s.evade_timer_owned=false;
    if(gl.logical>=1071 && gl.logical<=1073) {
     gl.mode=GL_EVADE_RECOVERY;ok=water_gl_play(gl.logical-11,0,0);
    } else if(gl.request==23 || gl.request==24){gl.mode=GL_EVADE_RECOVERY;ok=water_gl_play(gl.request==23?1065:1067,8,0);}
    else ok=water_gl_idle();
   }
  } else if(ok && !taken && gl.mode==GL_EVADE_RECOVERY && done)ok=water_gl_idle();
 }
 /* A public reaction takes ownership before another water turn/integration.
  * The existing dispatcher will run its entry at the next eligible update. */
 if(ok && taken && u16(a+0x2506)==64 && !water_gl_active())return true;
 /* JP28A30EC/3274 dispatch and command selection precede331C turn.
  * Retain the outgoing clip's root delta for the host integration. */
 if(ok){
  if(water_gl_active())water_gl_late_weapon_event(event_logical,previous,current);
  if(water_gl_active())water_gl_turn(tick);
  else water_turn(0x444,0x16c,tick);
  ok=water_gl_integrate(tick);
 }
 gl.previous_tokens=tokens;memcpy(gl.previous_common,gl.common,sizeof gl.common);
 gl.cooldown_previous=f32(a+0x3328);
 if(!ok){water_gl_cancel();water_set_fault(__FILE__,__LINE__);event("water gunlance native operation failed");}
 return true;
}

static bool water_weapon_resume_drawn(void) {
 if(water_lbg_type(s.actor))return water_lbg_resume_drawn();
 if(water_hh_type(s.actor))return water_hh_bind() && water_hh_idle();
 if(water_bow_type(s.actor))return water_bow_resume_drawn();
 if(water_hm_type(s.actor))return water_hm_bind() && water_hm_idle();
 if(water_sa_type(s.actor))return water_sa_bind() && water_sa_idle();
 if(water_sns_type(s.actor))return water_sns_bind() && water_sns_idle();
 if(water_db_type(s.actor))return water_db_bind() && water_db_idle();
 if(water_lance_type(s.actor))return water_lance_bind() && water_lance_idle();
 if(water_ls_type(s.actor))return water_ls_bind() && water_ls_idle();
 if(water_gl_type(s.actor))return water_gl_bind() && water_gl_idle();
 uint32_t eq=read32(s.actor+0x13c4);
 return eq && (read32(eq+0x4d4)&255)==0 && water_gs_bind() && water_gs_idle();
}
