/* Independent lifetime: a native damage-shell stop never cancels these nodes.
 * Source09A62868 updates existing effects before09A62874 updates projectiles.
 * Owner action scheduling below is explicitly a GU development cadence; full
 * engine phase equivalence and FU Hz have not been measured. Never tick on draw.
 */
#include "projectile_secondary_manager.h"
#include "fu_projectile_effect_plan.c"
#define SS_POOL 64u
static ShenSecondary ss_pool[SS_POOL];
static unsigned ss_serial,ss_owner,ss_seen;
unsigned shen_secondary_requests,shen_secondary_spawned,shen_secondary_overflow;
unsigned shen_secondary_camera_missing,shen_secondary_updates;
static float ss_angle(int value){
 volatile float a=(float)value;
 a=360.f*a;a=a/65536.f;a=a/360.f;a=0x1.921fb6p+2f*a;return a;
}
void shen_secondary_owner_stop(unsigned owner){
 for(unsigned i=0;i<SS_POOL;i++)if(ss_pool[i].owner==owner)shen_secondary_stop(&ss_pool[i]);
 if(ss_owner==owner){ss_owner=ss_seen=0;}
}
void shen_secondary_event(const ShenSecondaryEvent *e){
 if(!e||!e->owner||!(e->unit>0)||!ysr_finite(e->unit))return;
 ShenFuEffectInput in={.subtype=e->subtype,.event_stage=e->event_area,
  .view_stage=e->view_area,.mode=e->mode,.pitch=e->pitch,.yaw=e->yaw,
  .counter=e->counter,.lifetime=e->subtype==5?120:200};
 /* Both area operands are GU area IDs. Equality is preserved, FU stage12 is
  * not compared directly with GU area5. Coordinates already have map origin
  * removed; undo unit only, then render multiplies it exactly once. */
 for(unsigned j=0;j<3;j++)in.position[j]=e->position[j]/e->unit;
 ShenFuEffectPlan plan={0};
 if(e->phase==1)shen_fu_projectile_trail_plan(&plan,&in);
 else if(e->phase==3)shen_fu_projectile_contact_plan(&plan,&in);
 for(unsigned n=0;n<plan.count;n++){
  ShenFuEffectRequest*r=&plan.request[n];shen_secondary_requests++;
  unsigned i;for(i=0;i<SS_POOL;i++)if(!ss_pool[i].active)break;
  if(i==SS_POOL){shen_secondary_overflow++;shen_projectile_visual_errors++;continue;}
  ShenSecondarySeed seed={.kind=r->kind,.owner=e->owner,.scale=r->scale,.unit=e->unit};
  for(unsigned j=0;j<3;j++)seed.position[j]=r->position[j];
  /* Same explicit DEBUG seed as primary visual children. No FU/GU RNG parity
   * claim, and no unrelated engine RNG stream is consumed. */
  for(unsigned j=0;j<15;j++)seed.random[j]=0x1234;
  float p=ss_angle((int)(r->pitch&65535u)),y=ss_angle((short)r->yaw);
  seed.direction=(ShenTrail27Direction){
   ((PvTrig)(SHEN_GAME_BASE+0x13efde8))(p),((PvTrig)(SHEN_GAME_BASE+0x13efdf4))(p),
   ((PvTrig)(SHEN_GAME_BASE+0x13efde8))(y),((PvTrig)(SHEN_GAME_BASE+0x13efdf4))(y)};
  if(shen_secondary_begin(&ss_pool[i],&seed))shen_secondary_spawned++;
  else shen_projectile_visual_errors++;
 }
}
unsigned shen_secondary_manager_step(unsigned owner,unsigned serial,const float*camera){
 if(!owner||!camera)return 0;
 for(unsigned j=0;j<16;j++)if(!ysr_finite(camera[j]))return 0;
 if(ss_seen&&ss_owner==owner&&ss_serial==serial)return 0;
 ss_seen=1;ss_owner=owner;ss_serial=serial;
 for(unsigned i=0;i<SS_POOL;i++)if(ss_pool[i].active&&ss_pool[i].owner==owner)
  shen_secondary_step(&ss_pool[i],camera);
 shen_secondary_updates++;return 1;
}
/* uFestaCamera at *184D750 +54 is NOT the packed draw camera at +D7C.
 * Its native virtual+4C builds the current view (1C33C ->7C5E4C for this
 * camera). Transpose only the rotational3x3, matching885844's inverse-view
 * construction. All five source effects ignore inverse-view translation. */
unsigned shen_secondary_update_camera(float *out){
 unsigned manager=ysr_read(SHEN_GAME_BASE+0x184d750);
 unsigned camera=manager?ysr_read(manager+0x54):0;
 if(!camera)return 0;
 unsigned vt=ysr_read(camera),fn=vt?ysr_read(vt+0x4c):0;if(!fn)return 0;
 float view[16] __attribute__((aligned(16)))={0};
 ((void(*)(float*,unsigned))fn)(view,camera);
 for(unsigned j=0;j<16;j++)if(!ysr_finite(view[j]))return 0;
 for(unsigned j=0;j<16;j++)out[j]=0.f;
 for(unsigned row=0;row<3;row++)for(unsigned col=0;col<3;col++)out[4*row+col]=view[4*col+row];
 out[15]=1.f;return 1;
}
void shen_secondary_owner_step(unsigned owner,unsigned serial){
 if(!owner)return;
 unsigned status=ysr_read(owner+12)&7,rec=ysr_read(owner+0x1428);
 if((status!=1&&status!=2)||!rec||*(int*)(rec+0x370)<=0){shen_secondary_owner_stop(owner);return;}
 if(!(*(float*)(owner+0x1c)>0))return;
 unsigned live=0;
 for(unsigned i=0;i<SS_POOL;i++)if(ss_pool[i].active&&ss_pool[i].owner==owner){live=1;break;}
 if(!live)return;
 float camera[16] __attribute__((aligned(16)));
 if(!shen_secondary_update_camera(camera)){shen_secondary_camera_missing++;return;}
 shen_secondary_manager_step(owner,serial,camera);
}
