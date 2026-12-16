/* JP96 w09 selector/group resources through GU's existing equipment proof.
 * Full burst overrides the ephemeral proof with source scatter at body root.
 * Surface bubbles, auxiliary controllers and audio are separate gaps. */
#include "water_gl_fx_rules.h"
enum { WATER_GL_FX_LIST=2 }; /* prepare_gl_effect_bank.py: lists [0,0,27]. */
static struct {
 uint32_t resource,held,posted;
 unsigned selector,posts,failures;
 unsigned pulse_selector;
 float pulse_age,pulse_base[3];
 bool borrowing,body_pose,joint_pose;
 WaterGlEmitter emitter;
} gl_fx;
static void water_gl_fx_rotation_hook(Cpu *c) {
 /*32AA44 keeps descriptor=unit50 in r5 and passes identity on stack to
  *9BD5A0. For private body-root burst selectors, supply the source local
  *rotation before9B5DF0 composes the native parent/local transform.
  *The retained anchorA0 is storage here; mode0..2 does not consume it as
  *Euler angles. No unit registry or per-frame orientation override. */
 uint32_t descriptor=c->r[5],unit=descriptor-0x50;
 if(c->r[14]==MAIN+0x32aadc && gl_fx.resource &&
    read32(unit+0x34)==gl_fx.resource && u32(unit+0x40)==WATER_GL_FX_LIST &&
    (u32(unit+0x44)==4 || u32(unit+0x44)==7 ||
     (u32(unit+0x44)>=19 && u32(unit+0x44)<=22))) {
  float degrees[3],q[4];
  for(unsigned k=0;k<3;k++)degrees[k]=f32(unit+0xa0+4*k);
  water_gl_fx_quaternion(degrees,q);
  memcpy((void*)(GB+descriptor+0x20),q,sizeof q);
  uint32_t sp=c->r[13],before=u32(sp);
  put32(sp,descriptor+0x20);original(c,MAIN+0x9bd5a0);put32(sp,before);return;
 }
 original(c,MAIN+0x9bd5a0);
}
static void water_gl_fx_pulse_update(void) {
 if(!gl_fx.held || !gl_fx.pulse_selector)return;
 float scale=water_gl_fx_pulse(gl_fx.pulse_selector,gl_fx.pulse_age);
 /*32AA44/32AC64 copy anchor scale only on particle initialization.
  *Keep the queued anchor AND its already-created native instance in sync;
  *329668 does not recopy this scale during active updates. Unit15C/158
  *own the instance pointer150 (EFL) or154 (other native effect type). */
 uint32_t instance=u32(gl_fx.held+0x15c)?
  read32(gl_fx.held+(u8(gl_fx.held+0x158)==0?0x150:0x154)):0;
 for(unsigned k=0;k<3;k++) {
  float value=gl_fx.pulse_base[k]*scale;
  putf(gl_fx.held+0xb0+4*k,value);
  if(instance)putf(instance+0x60+4*k,value);
 }
}
static void water_gl_fx_tick(float tick) {
 if(!gl_fx.held || !gl_fx.pulse_selector)return;
 gl_fx.pulse_age+=tick*.5f;water_gl_fx_pulse_update();
}
static bool water_gl_fx_apply_pose(uint32_t proof) {
 uint32_t parent=0,entry=read32(u32(s.actor)+0x130);
 if(!entry || !invoke(entry-MAIN,s.actor,0,0,0,&parent) || !parent)return false;
 /*40B10 wrapper embeds31BE70 anchor at+10: position20, vector30,
  * scale40, parentD0. Rotation degrees are retained for the scoped
  *9BD5A0 bridge; copying this vector alone does not orient particles. */
 /*31C3A8: bits0/1 copy position/vector; bit30 multiplies scale.
  * Bit2 is a joint ushort, not scale. Preserve the native parent flag. */
 put32(proof+0x14,u32(proof+0x14)|0x40000003);
 if(gl_fx.joint_pose) {
  put32(proof+0x14,u32(proof+0x14)|4);
  *(uint16_t*)(GB+proof+0x50)=8;
 }
 put32(proof+0xd0,parent);
 for(unsigned k=0;k<3;k++) {
  putf(proof+0x20+4*k,gl_fx.emitter.position[k]);
  putf(proof+0x30+4*k,gl_fx.emitter.rotation[k]);
  putf(proof+0x40+4*k,gl_fx.emitter.scale[k]);
 }
 return true;
}
static bool water_gl_fx_prepare_pose(uint32_t proof,unsigned selector) {
 /* JP28795B4/287A768 pass degrees(-8,33.5/33,0), unit base scale.
  *2372300 retains the hunter and logical joint8, not the equipment root.
  *Keep11B0C38's host-model local vector; replace its equipment parent. */
 uint32_t parent=0,entry=read32(u32(s.actor)+0x130);
 if(!entry || !invoke(entry-MAIN,s.actor,0,0,0,&parent) || !parent)return false;
 put32(proof+0xd0,parent);
 put32(proof+0x14,u32(proof+0x14)|0x40000006);
 *(uint16_t*)(GB+proof+0x50)=8;
 putf(proof+0x30,-8);putf(proof+0x34,selector==4?33.5f:33.f);putf(proof+0x38,0);
 for(unsigned k=0;k<3;k++)putf(proof+0x40+4*k,1);
 return true;
}
static bool water_gl_fx_ready(void) {
 if(gl_fx.resource)return (read32(gl_fx.resource+0x50)&0x51)==1;
 uint32_t manager=read32(MAIN+0x2126a64),load=manager?read32(read32(manager)+0x30):0;
 uint32_t args[]={manager,MAIN+0x1889fdc,scratch+560,2};
 return load && call(load,args,4,NULL,0,&gl_fx.resource) && gl_fx.resource &&
  (read32(gl_fx.resource+0x50)&0x51)==1;
}
static void water_gl_fx_release_hook(Cpu *c) {
 water_net_effect_released(c->r[0]);
 /* Native base cleanup runs before the unit can be freed or reused. */
 if(c->r[0]==gl_fx.held)gl_fx.held=0;
 original(c,MAIN+0x32a104);
}
static void water_gl_fx_stop(void) {
 uint32_t unit=gl_fx.held,r=0;
 if(unit)water_net_event(WATER_NET_GL_FX_STOP,0,0);
 gl_fx.held=0;
 gl_fx.pulse_selector=0;gl_fx.pulse_age=0;
 if(unit && !invoke(0x32a400,unit,1,0,0,&r))gl_fx.failures++;
}
/* The SDK owns 282624. Submit the private PEL on the same synchronous
 * actor frame, without changing the shell filter or installing a hook. */
static void water_gl_fx_post(uint32_t proof,unsigned selector) {
 uint32_t manager=read32(MAIN+0x188a0d4),handle=0,unit=0,r=0;
 bool accepted=false;
 if(manager && read32(MAIN+0x2126f48) && gl_fx.resource &&
    invoke(0x3268d8,manager,gl_fx.resource,0,0,&handle) && handle) {
  uint32_t id=read32(handle+4);
  if(id!=UINT32_MAX && invoke(0x3288c4,416,16,0,0,&unit) && unit &&
     invoke(0x328900,unit,0,0,0,&r)) {
   /* virtual39C takes the effect request wrapper. Its embedded native
    * anchor begins at+16 (40B10 ->31BE70);3267D0 wants that anchor. */
   uint32_t args[]={manager,unit,id,WATER_GL_FX_LIST,selector,proof+16};
   accepted=call(MAIN+0x3267d0,args,6,NULL,0,&r) && r;
   if(!accepted) {
    uint32_t destroy=read32(read32(unit)+4),arg[]={unit};
    if(destroy)call(destroy,arg,1,NULL,0,&r);
   }
  }
  invoke(0x326c78,manager,handle,0,0,&r);
 }
 gl_fx.posted=accepted?unit:0;
 if(accepted)gl_fx.posts++;else gl_fx.failures++;
}
#ifdef MHGU_GUEST_NRO
static void water_gl_fx_submit(unsigned selector,unsigned kind) {
 /* GU 11B0C54..11B0CD4 resolves the local position for this equipment.
  * Its GOT entries point at the item manager and the 16-byte vector table.
  * GU 11B0CAC..D48 accepts kinds 0..4. The private PEL supplies its own selector. */
 if(kind>4)return;
 uint32_t gear=read32(s.actor+0x23a0),index=0,r=0;
 if(!gear || !scratch || !water_gl_scope(s.actor))return;
 uint32_t manager=read32(read32(MAIN+0x1838bcc));
 if(!manager || !invoke(0x13f614,manager,9,read32(gear+0x1380),2,&index))return;
 uint32_t offset=read32(MAIN+0x183d41c)+16*index;
 /* Same synchronous request slot as water_ls_fx and water_db_fx. */
 uint32_t proof=scratch+704;
 if(!invoke(0x40b10,proof,0,0,0,&r))return;
 put32(proof+0x14,u32(proof+0x14)|1);
 put32(proof+0x1c,u32(proof+0x1c)|2);
 memcpy((void*)(GB+proof+0x20),(const void*)(GB+offset),12);
 put32(proof+0x2c,0);
 bool ready;
 if(selector==4 || selector==7)ready=water_gl_fx_prepare_pose(proof,selector);
 else if(gl_fx.body_pose)ready=water_gl_fx_apply_pose(proof);
 else {
  /* GU 11B0C98..CB8 obtains the equipment parent for ordinary shots/reloads. */
  uint32_t entry=read32(read32(gear)+0x130),parent=0;
  ready=entry && invoke(entry-MAIN,gear,0,0,0,&parent) && parent;
  if(ready)put32(proof+0xd0,parent);
 }
 if(ready)water_gl_fx_post(proof,selector);
 else gl_fx.failures++;
 invoke(0x40b50,proof,0,0,0,&r);
}
#else
static void water_gl_fx_anchor_hook(Cpu *c) {
 if(!gl_fx.borrowing || c->r[0]!=s.actor || !water_gl_scope(s.actor)) {
  original(c,MAIN+0x282624);return;
 }
 /* 11B0C38 builds the native per-equipment proof, then calls virtual39C.
  * Borrow that proof synchronously; select our private PEL instead of GU's.
  * No shared PEL, equipment object or retained proof is overwritten. */
 /* This callback is reached inside our11B0C38 call. Its own guest frame
  * now owns the stack, so nested synchronous services can use that frame. */
 Cpu *before=active_cpu;bool outer_call=in_call;active_cpu=c;in_call=false;
 if(gl_fx.body_pose && !water_gl_fx_apply_pose(c->r[2])) {
  gl_fx.failures++;c->r[0]=0;active_cpu=before;in_call=outer_call;return;
 }
 if((gl_fx.selector==4 || gl_fx.selector==7) &&
    !water_gl_fx_prepare_pose(c->r[2],gl_fx.selector)) {
  gl_fx.failures++;c->r[0]=0;active_cpu=before;in_call=outer_call;return;
 }
 water_gl_fx_post(c->r[2],gl_fx.selector);
 c->r[0]=gl_fx.posted;active_cpu=before;in_call=outer_call;
}
#endif
static void water_gl_fx_emit(unsigned selector,unsigned anchor_kind,bool held) {
 /* PEL loading is prewarmed. A late optional effect never blocks attacks. */
 if(held ? !water_gl_fx_ready() :
    (!gl_fx.resource || (read32(gl_fx.resource+0x50)&0x51)!=1))return;
 if(held)water_gl_fx_stop();
 water_net_event(WATER_NET_GL_FX,(int)selector,anchor_kind|(held?8:0)|
  (gl_fx.body_pose?0x100:0)|(gl_fx.joint_pose?0x200:0));
 gl_fx.posted=0;
#ifdef MHGU_GUEST_NRO
 water_gl_fx_submit(selector,anchor_kind);
#else
 {
  gl_fx.selector=selector;gl_fx.borrowing=true;
  uint32_t r=0;
  if(!invoke(0x11b0c38,s.actor,anchor_kind,0,0,&r))gl_fx.failures++;
  gl_fx.borrowing=false;
 }
#endif
 if(held) {
  gl_fx.held=gl_fx.posted;
  if(gl_fx.held && (selector==4 || selector==7)) {
   gl_fx.pulse_selector=selector;gl_fx.pulse_age=0;
   for(unsigned k=0;k<3;k++)gl_fx.pulse_base[k]=f32(gl_fx.held+0xb0+4*k);
   water_gl_fx_pulse_update();
  }
 }
}
static bool water_gl_fx_burst(unsigned shell,unsigned ammo,unsigned index) {
 uint32_t random=0;
 /* Reuse the native presentation RNG endpoint, also used by the existing
  * source break controller. The first source emitter consumes no draw. */
 if(index && !invoke(0x496f0,0,0,0,0,&random))return false;
 gl_fx.emitter=water_gl_burst_emitter(shell,ammo,index,random);
 gl_fx.body_pose=true;water_gl_fx_emit(gl_fx.emitter.selector,2,false);gl_fx.body_pose=false;
 return true;
}
static void water_gl_fx_burst_entry(unsigned ammo) {
 /* JP2878910: emitted once on request entry, before either timed stream.
  * 2371C94 takes position/scale; its rotation remains constructor zero. */
 gl_fx.emitter=water_gl_burst_entry_emitter(ammo);
 gl_fx.body_pose=true;water_gl_fx_emit(22,2,false);gl_fx.body_pose=false;
}
static void water_gl_fx_late_weapon(void) {
 /* JP287C104..158:1177 crossing63, player library selector23, root255.
  * Reuse the actor-root proof used by the full-burst entry. */
 gl_fx.emitter=(WaterGlEmitter){.selector=23,.position={0,-120,200},.scale={1,1,1}};
 gl_fx.body_pose=true;water_gl_fx_emit(23,2,false);gl_fx.body_pose=false;
}
static void water_gl_fx_common(unsigned selector,float scale) {
 /* JP287B12C: library36, actor logical joint8. Borrow only the request
  * wrapper; replace the equipment parent with the actor's native ref. */
 gl_fx.emitter=(WaterGlEmitter){.selector=selector,.position={100,50,160},
  .scale={scale,scale,scale}};
 gl_fx.body_pose=gl_fx.joint_pose=true;
 water_gl_fx_emit(selector,2,false);
 gl_fx.body_pose=gl_fx.joint_pose=false;
}
