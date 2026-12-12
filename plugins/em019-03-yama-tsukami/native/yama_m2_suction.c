/* Fixed special diagnostic: existing source turn ->3/12->17/18->idle.
 * No natural selection claim. Kept in separate storage to retain all M1/M2
 * public layouts. New native hooks and assets must be enabled together.
 */
#define YAMA_SUCTION_EXTERNAL_CORE 1
#include "yama_fu_suction_player.c"
#define YAMA_CAPTURE_EXTERNAL_MATH 1
#include "yama_gu_suction_flight.c"
#include "yama_fu_suction_capture.c"
typedef struct {
 YamaSuctionPlayer player;
 uint32_t capture[0xaf0/4];
 uint32_t actor,generation,active,cycles,ticks,events,fault,visual_omissions,geometry_updates;
} M2Suction;
static M2Suction suctions[CAPACITY];
EXPORT const M2Suction*m2_suctions(void){return suctions;}
EXPORT unsigned m2_suction_size(void){return sizeof(M2Suction);}
static M2Suction*suction_for(Instance*i){return &suctions[i-runtime.instances];}
static void suction_created(Instance*i){
 M2Suction*c=suction_for(i);zero(c,sizeof(*c));c->actor=i->actor;c->generation=i->generation;
 /* A fresh quest generation must not inherit a previous hunter lease. */
 gu_suction_invalidate(&suction_live.admission,YGA_STALE);
 gu_suction_services_invalidate(&suction_live.services);
 suction_flight.active=0;
#ifdef YAMA_SUCTION_BLOW_PRESENT
 suction_blow.active=0;
 suction_blow_admission=(YamaGuBlowAdmission){0};
#endif
}
static void suction_cancel(Instance*i){
#ifdef M2_STORM
 storm_cancel(i);
#endif
 M2Suction*c=suction_for(i);suction_player_cancel(&c->player);c->active=0;
 ((uint8_t*)c->capture)[0x14]=0;
 gu_suction_live_revoke(i->actor,i->generation);
}
static int suction_request(Entry*s,uint8_t*f){
 if(f[0x298]!=2||f[0x280]!=2||s->minor!=0||!s->pending||f[0x4b8])return 0;
 /* The same accepted-major3 initializer as the ordinary player. Source6db
  * is an execution-context gate, not a GU actor field. Use the already
  * audited local accepted context1 for the subsequent arg4 transition. */
 f[0x6db]=1;f[0x2b8]|=1;f[0x7d8]=0;wf(f,0x4b0,1.f);
 *(uint16_t*)(f+0x322)=0x5321;f[0x769]=0;
 f[0x298]=3;f[0x299]=12;f[0x1d5]=f[0x1d6]=f[0x1d7]=0;
 for(unsigned k=0;k<4;k++){f[0x1a8+k]=0;*(uint16_t*)(f+0x1b0+2*k)=0;*(uint16_t*)(f+0x1b8+2*k)=0;}
 w32(f,0x3f4,suction_action_elapsed(s->starts[0],s->blends[0]));
 w32(f,0x288,fu32(f,0x288)&0x100100);w32(f,0x28c,0);f[0x4b7]=1;f[0x4b5]=0;
 s->pending=0;return 1;
}
static int suction_tick(Instance*i,M1Reaction*r,M2Combat*b,const float*h){
 M2Suction*c=suction_for(i);Entry*s=&i->entry;uint8_t*f=(uint8_t*)r->recovery.scratch;
 if(c->fault)return -1;
 if(!c->active){
  if(combat_selection(b->player.completed)!=12||b->player.stage!=2||!s->pending)return 0;
  if(!suction_request(s,f)||!suction_player_init(s,&c->player,f)){c->fault=1;return -1;}
  c->active=1;b->player.stage=4;
 }
 for(unsigned k=0;k<3;k++)wf(f,0x200+4*k,s->xyz[k]);w32(f,0x1f4,s->yaw);
 if(!yama_sweep_previous(f)){c->fault=2;return -1;}
 /* Alternate turn direction for coverage; this is an explicit diagnostic
  * target-yaw input, not a claim about the retail target-selection helper. */
 unsigned target=(s->yaw+((c->cycles&1)?0x8000u:0u))&65535;
#ifdef M2_NATURAL
 if(h){float dx=s->xyz[0]-h[0],dz=s->xyz[2]-h[2];target=(word(atanxy(-dz,dx))-16384)&65535;}
#endif
 if(!suction_player_tick(s,&c->player,target)){c->fault=3;return -1;}
 uint32_t previous[4];for(unsigned k=0;k<4;k++)previous[k]=fu32(f,0x210+4*k);
 for(unsigned k=0;k<512;k++)((uint32_t*)f)[k]=c->player.base.scratch[k];
 for(unsigned k=0;k<4;k++)w32(f,0x210+4*k,previous[k]);
 if(!battle_world(s,f,h?197:127)){c->fault=4;return -1;}
 for(unsigned k=0;k<512;k++)c->player.base.scratch[k]=((uint32_t*)f)[k];
 uint8_t*cap=(uint8_t*)c->capture;
 for(unsigned j=0;j<c->player.count;j++){
  YamaSuctionEvent*e=&c->player.events[j];
  if(e->kind==YAMA_SUCTION_OBJECT){
#ifdef M2_STORM
   storm_event(i);
#else
   c->visual_omissions++;
#endif
  }
  if(e->kind==YAMA_SUCTION_CAPTURE){
   zero(cap,sizeof(c->capture));cap[0xc]=0x21;cap[0x14]=1;
   *(uint16_t*)(cap+0xe0)=*(uint16_t*)(f+0x324);
   /* Original factory arguments pitch/yaw offset are both0. */
   b->pending[1]=100;b->age[1]=0;c->events++;
  }
  if(e->kind==YAMA_SUCTION_ATTACK){
   if(e->a!=16){c->fault=5;return -1;}
   b->pending[0]=16;b->age[0]=0;c->events++;
  }
 }
 if(cap[0x14]&&*(uint16_t*)(cap+0xe0)!=*(uint16_t*)(f+0x324)){
  cap[0x14]=0;b->pending[1]=0;gu_suction_live_revoke(i->actor,i->generation);
 }
 r->major=f[0x298];r->mode=f[0x280];r->recoil=f[0x7ce];r->variant=f[0x7d4];
 c->ticks++;b->ticks++;
 if(c->player.base.returned){
  c->cycles++;c->active=0;b->player.completed++;b->player.stage=0;
  s->pc=0x09d27648;s->level=0;s->root_index=1;s->return_pc=0;s->halt=1;f[0x6db]=0;
  combat_test_rest[i-runtime.instances]=M2_TEST_REST_TICKS;
 }
 return 1;
}
static int suction_geometry(Instance*i){
 M2Suction*c=suction_for(i);uint8_t*cap=(uint8_t*)c->capture;
 if(!c->active||!cap[0x14])return 1;
 uint32_t actor=i->actor;
 uint32_t matrix=((uint32_t(*)(uint32_t,unsigned))(MAIN+0x53aad8))(actor,pose_bone_ids[21]);
 uint32_t target=((uint32_t(*)(uint32_t,unsigned))(MAIN+0x53ab30))(actor,pose_bone_ids[36]);
 if(!matrix||!target)return 0;
 YamaCaptureGeometryInput input={0};
 for(unsigned k=0;k<16;k++)input.bone21[k]=ysf_read(matrix+4*k);
 input.bone21[12]+=10110.f;input.bone21[14]+=9809.f;
 uint8_t*f=(uint8_t*)c->player.base.scratch;
 if(!yama_capture_geometry_prefix(cap,f,&input)||!yama_capture_geometry_suffix(cap,f))return 0;
 float p[3];for(unsigned k=0;k<3;k++)p[k]=ysf_read(target+4*k)+ysf_shift(k);
 if(!gu_suction_flight_target(actor,i->generation,p))return 0;
 c->geometry_updates++;return 1;
}
/* A private capture record is transformed to its source world capsule here.
 * All other HTS records use the full original native16DDDC transformation. */
EXPORT int m2_suction_shape(uint32_t unused,uint32_t actor,uint32_t record,uint32_t output){
 (void)unused;Instance*i=find(actor);if(!i||i->status!=HANDOFF||i->reason||!output)return 0;

 M2Combat*b=combat_for(i);M2Suction*c=suction_for(i);YamaGuBodyAttack*slot=&b->slots[1];
 if(!c->active||c->fault||!slot->owned||b->pending[1]!=100||!b->age[1]||!((uint8_t*)c->capture)[0x14]||
    !gba_owner(slot,actor,i->generation)||!owner_ok(&i->binding,actor,i->generation))return 0;
 int profile=combat_profile(100);if(profile<0)return 0;
 unsigned shape=m2_hde_records[profile][0x19];uint32_t group=read32(read32(slot->hts+0x68)+4*shape);
 if(!group||read32(group+4)!=1||read32(read32(group+8))!=record)return 0;
 float*out=(float*)(uintptr_t)output;uint8_t*cap=(uint8_t*)c->capture;
 for(unsigned k=0;k<3;k++){out[k]=ap_float(cap,0x40+4*k)-ysf_shift(k);out[4+k]=ap_float(cap,0x50+4*k)-ysf_shift(k);}
 out[3]=out[7]=0.f;out[8]=1000.f;return 2;
}
