/* JP96 type3 water owner. Ordered choices come from the original tables. */
#include "water_lance_services.h"
#include "water_lance_rules.h"
static bool water_lance_reset_request(void) {
 water_lance_clear_contact();
 if(!water_lance_guard_clear())return false;
 lance.feedback_consumed=false;lance.command_table=0;
 memset(lance.buffered,0,sizeof lance.buffered);
 lance.swim_remaining=0;
 uint32_t r=0;return invoke(0x29b12c,s.actor,255,255,0,&r);
}
static void water_lance_cancel(void) {
 water_lance_fx_stop(s.actor);
 if(water_lance_active())lance.interrupts++;
 if(lance.mode==LANCE_EVADE || lance.mode==LANCE_EVADE_RECOVERY)water_evade_window_cancel();
 water_lance_clear_contact();
 if(!water_lance_guard_clear())s.fault=true;
 lance.mode=LANCE_OFF;lance.logical=0;lance.table=0;lance.public_active=false;
 lance.row_override=false;lance.native_guard_reaction=false;
 lance.chord=(WaterAttackChord){0};lance.previous_tokens=0;
 memset(lance.common,0,sizeof lance.common);memset(lance.previous_common,0,sizeof lance.previous_common);
 lance.b_input=(WaterGlBInput){0};lance.evade_count=0;lance.turn_lean=0;
 lance.drawn=(u8(s.actor+0x2749)&1)!=0;
}
static void water_lance_prewarm(void) {
 if(s.actor_valid && scratch && water_lance_type(s.actor)) {
  (void)water_lance_bind();(void)water_lance_geometry_bind();water_lance_audio_prewarm(s.actor);
 }
}
static bool water_lance_idle_blend(float blend) {
 if(!water_lance_reset_request())return false;
 lance.mode=LANCE_IDLE;lance.table=0x102b3b00;lance.returns++;
 lance.b_input.state=0;lance.evade_count=0;
 return water_lance_play(1050,blend,0);
}
static bool water_lance_idle(void){return water_lance_idle_blend(4);}
static bool water_lance_swim(void) {
 if(lance.mode==LANCE_IDLE && lance.logical==1053)return true;
 if(!water_lance_reset_request())return false;
 lance.mode=LANCE_IDLE;lance.table=0x102b3b00;lance.swim_remaining=20;
 return water_lance_play(1053,4,0);
}
static bool water_lance_guard_variant(unsigned variant) {
 if(!water_lance_reset_request())return false;
 uint32_t r=0;
 if(!invoke(0x283238,s.actor,0,0x10,0,&r))return false;
 lance.guard_owned=true;lance.guard_elapsed=0;
 lance.mode=variant==1?LANCE_GUARD:LANCE_GUARD_START;
 lance.table=variant==1?0x102b26c0:0x102b2640;
 return water_lance_play(variant==1?1055:variant==2?1070:1054,2,0);
}
static bool water_lance_guard(bool hold){return water_lance_guard_variant(hold?1:0);}
static bool water_lance_guard_swim(void) {
 if(!water_lance_reset_request())return false;
 uint32_t r=0;
 if(!invoke(0x283238,s.actor,0,0x10,0,&r))return false;
 lance.guard_owned=true;lance.mode=LANCE_GUARD_SWIM;lance.table=0x102b27e0;lance.guard_elapsed=10;
 return water_lance_play(1059,4,0);
}
static bool water_lance_request(unsigned request) {
 if(!water_lance_reset_request())return false;
 lance.request=request;lance.segment=lance.strike=0;lance.table=0;lance.starts++;
 lance.elapsed=0;lance.counter_released=false;lance.rush_contact_clock=13;lance.rush_fast=false;
 if(request==2 || request==1046 || request==1083) {
  bool draw=request==2;lance.mode=draw?LANCE_DRAW:LANCE_SHEATHE;
  return water_lance_equipment(draw) && water_lance_play(draw?1051:request==1046?1052:1057,4,0);
 }
 const WaterLanceRecipe *r=water_lance_recipe(request);
 if(!r)return false;
 if(request==51 && !water_lance_equipment(true))return false;
 lance.mode=LANCE_ACTION;
 if(request==49 || request==62) {
  uint32_t result=0;
  if(!invoke(0x283238,s.actor,0,0x10,0,&result))return false;
  lance.guard_owned=true;
  if(request==49) {
   uint32_t args[]={s.actor,1};float cost[]={-150};
   if(!call(MAIN+0x2a5ebc,args,2,cost,1,&result))return false;
  }
 }
 if(request==52 || request==53) {
  uint32_t result=0,args[]={s.actor,1};float cost[]={-4};
  if(!call(MAIN+0x2a5ebc,args,2,cost,1,&result))return false;
 }
 return water_lance_segment();
}
static bool water_lance_evade(unsigned request) {
 if(!water_lance_reset_request())return false;
 unsigned logical=0,variant=0,count=0;
 if(request>=140 && request<=148) {
  count=(request-140)/3;variant=(request-140)%3;variant=variant==2?8:variant;
  logical=variant==0?1061:variant==1?1060:1062;
 } else switch(request) {
  case 149:logical=1062;variant=8;break;
  case 23:logical=1064;break;case 24:logical=1066;break;
  case 100:logical=1068;variant=6;break;case 101:logical=1069;variant=7;break;
  default:return false;
 }
 lance.mode=LANCE_EVADE;lance.request=request;lance.evade_variant=variant;lance.evade_count=count;
 static const uint32_t tables[3][3]={{0x102b3180,0x102b32c0,0x102b3400},
  {0x102b2e80,0x102b2fc0,0x102b3100},{0x102b3500,0x102b3640,0x102b3780}};
 lance.table=request==23 || request==24?0:variant==6 || variant==7?0x102b3480:tables[variant==8?2:variant][count];
 lance.chord=(WaterAttackChord){0};
 if(request!=23 && request!=24){s.target_yaw=u16(s.actor+0xfec);s.target_pitch=(int16_t)s.pitch;}
 return water_lance_play(logical,request>=100 && request<=101?2:4,0) && water_evade_window_begin();
}
static bool water_lance_rush_feedback(bool *changed) {
 *changed=false;
 if(!lance.contact_owned || lance.feedback_consumed ||
    u16(s.actor+0x3054+lance.contact_slot*0xb8)!=lance.contact_serial)return true;
 unsigned grade=255;
 if(!water_lance_contact_grade(&grade))return false;
 if(grade==255)return true;
 lance.feedback_consumed=true;
 /* JP2884C40 tests bit2 on both contact records before Mind's Eye.
  * GU171464..478 sets the corresponding B5.bit2 from hitzone flag8. */
 for(unsigned i=0;i<2;i++)if(u8(s.actor+0x3020+i*0xb8+0xb5)&2) {
  *changed=true;return water_lance_request(58);
 }
 const unsigned skills[]={87,303,278,296};uint32_t result=0;
 for(unsigned i=0;i<sizeof skills/sizeof skills[0];i++) {
  if(!invoke(0x2864c4,s.actor,skills[i],0,0,&result))return false;
  if(result)return true;
 }
 uint32_t sharp=0,entry=read32(read32(s.actor)+0x1fc);
 if(!entry || !call(entry,&s.actor,1,NULL,0,&sharp))return false;
 if(sharp>=3)return true;
 *changed=true;
 if(sharp)return water_lance_request(sharp==1?59:57);
 /* JP6:8 is the already implemented common water reaction. GU64:2
  * maps to that source identity; source flag80 is water-only. No damage
  * admission or HP deduction is replayed for this self recoil. */
 water_lance_cancel();s.reaction_pending=true;stop_water_velocity();
 return invoke(0x2831e0,s.actor,64,2,0,&result);
}
static void water_lance_read_input(void) {
 bool restricted=f32(s.actor+0x1464)>0 || u32(s.actor+0x1470)!=0;
 lance.stick=restricted?(WaterGlStick){0}:water_weapon_raw_stick();
 WaterGlRequestAngles camera=water_weapon_camera_angles();
 lance.camera_yaw=camera.yaw;lance.camera_pitch=camera.pitch;
 lance.direction_projected=u32(s.actor+0x2540)==0;
 lance.direction_angle=water_gl_relative_angle(lance.stick.angle,lance.direction_projected,s.target_yaw,lance.camera_yaw);
}
static bool water_lance_common_has(unsigned id) {
 return id<96 && ((lance.common[id/32]|lance.previous_common[id/32])&(1u<<(id%32)))!=0;
}
static void water_lance_common_produce(uint16_t fresh,uint16_t held,unsigned latch) {
 memset(lance.common,0,sizeof lance.common);
 const unsigned ids[]={4,13,14,17,28,32,33,48,49,51,62,63,64,65,68,69,79,80};
 for(unsigned i=0;i<sizeof ids/sizeof ids[0];i++) {
  unsigned id=ids[i];bool match=false;
  switch(id) {
   case 4:case 51:match=(fresh&0x80)!=0;break;
   case 13:case 14:match=(fresh&0x10)!=0;break;
   case 17:case 28:match=(held&0x80)!=0;break;
   case 32:case 48:match=(lance.b_tokens&1)!=0;break;
   case 33:case 49:match=(lance.b_tokens&2)!=0;break;
   case 79:match=(lance.b_tokens&4)!=0;break;
   /* JP2869BA0..C0C emits both tokens for each type3/type9 sector. */
   case 62:case 68:match=(fresh&0x80) && lance.stick.magnitude>=50 && water_gl_angle_in(lance.direction_angle,0xdc72,0x238e);break;
   case 63:case 69:match=(fresh&0x80) && lance.stick.magnitude>=50 && water_gl_angle_in(lance.direction_angle,0x5c72,0xa38e);break;
   case 64:case 65:match=(fresh&0x80) && lance.stick.magnitude>=(lance.direction_projected?50:12000) &&
    water_gl_angle_in(lance.direction_angle,id==64?0x238e:0xa38e,id==64?0x5c72:0xdc72);break;
   case 80:match=(fresh&0x80) && lance.stick.magnitude>=50 && lance.stick.magnitude<20000 && lance.direction_angle>0xa38e && lance.direction_angle<0xdc72;break;
  }
  if(match)lance.common[id/32]|=1u<<(id%32);
 }
 if(latch&1)lance.common[0]|=(1u<<10)|(1u<<11);
 if((held&0x80) && (latch&9))lance.common[0]|=(1u<<15)|(1u<<16);
 if((held&0x80) && (latch&8))lance.common[0]|=(1u<<18)|(1u<<19);
}
static bool water_lance_extra(unsigned extra) {
 switch(extra) {
  case 0:case 75:return true; /* Source extra75 jumps directly to success. */
  case 1:return f32(s.actor+0x13e0)>=150;
  case 2:return lance.mode!=LANCE_GUARD_SWIM;
  case 18:return (int32_t)u32(s.actor+0x2898)>=50;
  case 22:return !water_ls_near_surface();
  case 23:return f32(s.actor+0x13e0)>=150 && !water_ls_near_surface();
  case 39:return (u8(s.actor+0x26d8)&1)!=0;
  case 46:
   if(u8(s.actor+0x1068)&0x20)return false;
   *(uint8_t*)(GB+s.actor+0x2548)=1;return u32(s.actor+0x2544)!=0;
  case 47: {
   uint32_t r=0,q=read32(MAIN+0x188ad90);
   return !(u32(s.actor+0x2770)&4) && q && invoke(0x3a5ed0,q,5,1,0,&r) && r;
  }
  case 0x401c:return lance.mode==LANCE_IDLE && lance.swim_remaining<=0;
  default:return false;
 }
}
static bool water_lance_commands_step(uint32_t tokens,bool *taken) {
 *taken=false;float frame=f32(s.actor+0x500);
 if(lance.command_table!=lance.table){lance.command_table=lance.table;memset(lance.buffered,0,sizeof lance.buffered);}
 for(unsigned i=0;i<sizeof water_lance_commands/sizeof water_lance_commands[0];i++) {
  const WaterLanceCommand *c=&water_lance_commands[i];
  if(c->table!=lance.table)continue;
  float extent=(water_lance_root(lance.clip).count+1)*.5f-1;
  float lo=c->lo<0?extent+c->lo:c->lo,hi=c->hi<0?extent+c->hi:c->hi;
  if(c->lo>=999 && !complete())continue;
  if(c->lo<999 && frame<lo-c->buffer)continue;
  /* JP289CC00: a zero upper bound is open-ended. The same rule is
   * retained by the GL/LS selectors; idle rows must work after frame0. */
  if(c->hi!=0 && c->hi<999 && frame>hi)continue;
  unsigned condition=c->condition&0x3fff;bool match=false;
  if(condition==0)match=true;
  else if(condition==25 || condition==29)match=c->token<32 && ((tokens|lance.previous_tokens)&(1u<<c->token)) && (condition!=29 || lance.stick.magnitude>=12000);
  else if(condition==22 || condition==23)match=water_lance_common_has(c->token) && (condition!=23 || lance.stick.magnitude>=12000);
  else if(condition==9)match=lance.stick.magnitude>=25000;
  if(match)lance.buffered[i]=1;
  if(c->lo<999 && frame<lo)continue;
  if(!(match || (c->buffer>0 && lance.buffered[i])))continue;
  if((c->condition&0x8000) && !water_lance_extra(c->extra)){lance.buffered[i]=0;continue;}
  if(c->group==137 || c->group==139 || (c->group==0 && c->request==158)) {
   if(!water_lance_public_request(c->request,taken))return false;
   if(*taken)return true;
   continue;
  }
  bool connected=c->group==132 || c->group==6 || c->group==1 || c->group==5 ||
   (c->group==4 && water_lance_recipe(c->request)) || (c->group==0 && (c->request==46 || c->request==83 || c->request==23 || c->request==24 || c->request==100 || c->request==101 || (c->request>=140 && c->request<=149)));
  if(!connected)continue;
  WaterGlRequestAngles out=water_gl_request_angles(c->flags,(c->condition&0x4000)!=0,lance.stick.magnitude,lance.stick.angle,
   lance.direction_projected,lance.camera_yaw,s.target_yaw,s.target_pitch);
  s.target_yaw=out.yaw;s.target_pitch=out.pitch;*taken=true;
  if(c->group==4)return water_lance_request(c->request);
  if(c->group==132)return water_lance_guard(false);
  if(c->group==5)return c->request==15?water_lance_guard_swim():water_lance_guard(true);
  if(c->group==1)return water_lance_swim();
  if(c->group==6)return water_weapon_request_stun();
  if(c->request==46 || c->request==83)return water_lance_request(1000+c->request);
  return water_lance_evade(c->request);
 }
 return true;
}
static bool water_lance_move(float tick,float current) {
 WaterLanceRoot root=water_lance_root(lance.clip);float before[3],after[3];
 if(!root.count || !isfinite(current))return false;
 water_lance_root_sample(root,lance.previous,before);water_lance_root_sample(root,current,after);
 for(unsigned i=0;i<3;i++) {
  lance.move_local[i]=after[i]-before[i];
  if(current<lance.previous)lance.move_local[i]+=root.xyz[root.count-1][i]-root.xyz[0][i];
 }
 if(lance.mode==LANCE_GUARD_IMPACT && lance.guard_slot!=3 && current<90) {
  float recoil=-10*sinf(current/104*PI*.5f);
  if(lance.guard_slot==4)recoil*=.75f;
  lance.move_local[2]+=recoil*tick*.5f;
 }
 if(lance.mode==LANCE_EVADE && lance.request==149 && current<28)lance.move_local[2]-=4*tick*.5f;
 lance.previous=current;return true;
}
static bool water_lance_tick(float tick) {
 uint32_t a=s.actor,r=0;
 if(!water_lance_type(a)){if(water_lance_active())water_lance_cancel();return false;}
#ifndef MHGU_GUEST_NRO
 DWORD foreground=0;GetWindowThreadProcessId(GetForegroundWindow(),&foreground);
 if(foreground!=GetCurrentProcessId()){if(water_lance_active()){stop_water_velocity();return true;}return false;}
#endif
 uint16_t fresh=u16(a+0x13f8),held=u16(a+0x13f4);
 if(!invoke(0x65f93c,0,0,0,0,&r)){s.fault=true;return true;}
 uint16_t sf=((water_attack_from_gu(fresh,(uint16_t)r))|((fresh&0x80)?0x40:0)),sh=water_attack_from_gu(held,(uint16_t)r);
 water_lance_read_input();bool moving=lance.stick.magnitude>=12000;
 bool restricted=f32(a+0x1464)>0 || u32(a+0x1470)!=0;
 lance.b_tokens=water_gl_b_step(&lance.b_input,(fresh&0x80)!=0,(held&0x80)!=0,restricted,restricted?1:0,tick*.5f,lance.stick);
 unsigned latch=water_attack_chord(&lance.chord,sf,sh,tick*.5f);
 uint32_t tokens=water_lance_tokens(latch,sf,sh,lance.stick.magnitude);
 if(u32(a+0x1414)&(1u<<8))tokens|=1u<<2;
 water_lance_common_produce(fresh,sh,latch);
 if(!water_lance_active()) {
  if(s.evading || s.native_item)return false;
  bool drawn=(u8(a+0x2749)&1)!=0,travelling=water_weapon_sheathed_attack_state();
  bool direct=!drawn && water_lance_common_has(travelling?18:15);
  if(!drawn && !direct && !water_lance_common_has(10)) {
   memcpy(lance.previous_common,lance.common,sizeof lance.common);lance.previous_tokens=tokens;return false;
  }
  if(!release_running() || !water_lance_bind()){s.fault=true;return true;}
  lance.drawn=drawn;s.clip=~0u;
  if(direct)water_weapon_draw_guard_target(lance.stick,lance.camera_yaw);
  bool ok=drawn?water_lance_idle():direct?(water_lance_equipment(true) && water_lance_guard_variant(2)):water_lance_request(travelling?51:2);
  if(ok && drawn){bool taken=false;ok=water_lance_commands_step(tokens,&taken);}
  lance.previous_tokens=tokens;memcpy(lance.previous_common,lance.common,sizeof lance.common);
  if(!ok)s.fault=true;
  stop_water_velocity();return true;
 }
 if(lance.swim_remaining>0)lance.swim_remaining-=tick*.5f;
 float current=f32(a+0x500),previous=lance.previous;bool done=complete(),taken=false;
 bool ok=water_lance_move(tick,current);
 if(lance.mode==LANCE_IDLE && lance.logical==1053 && lance.stick.magnitude>=25000) {
  WaterGlRequestAngles out=water_gl_camera_target(lance.camera_yaw,lance.camera_pitch,lance.stick.angle,false,s.target_pitch);
  s.target_yaw=out.yaw;s.target_pitch=out.pitch;
 }
 if(ok && lance.mode==LANCE_ACTION)ok=water_lance_strikes();
 if(ok && lance.table)ok=water_lance_commands_step(tokens,&taken);
 if(lance.public_active)return true;
 if(ok && !taken) {
  if(lance.mode==LANCE_IDLE) {
   if(lance.logical==1053 && !moving && lance.swim_remaining<=0)ok=water_lance_idle_blend(10);
  } else if(lance.mode==LANCE_ACTION) {
   const WaterLanceRecipe *recipe=water_lance_recipe(lance.request);
   lance.elapsed+=tick*.5f;
   if(lance.request==62) {
    if(tokens&(1u<<11))lance.counter_released=true;
    if(previous<40 && current>=40 && lance.counter_released)ok=water_lance_request(38);
    else if(current>=42 && lance.elapsed>=60)ok=water_lance_request(63);
   } else if(lance.request==52 || lance.request==53) {
    if(lance.logical==1151 && current>=50) {
     /* JP2885244: mode1 is the continuing >=50 test, not a crossing. */
     uint32_t args[]={a,1};float cost[]={-4};
     ok=call(MAIN+0x2a5ebc,args,2,cost,1,&r);
    }
    if(lance.logical==1152) {
     /* JP2885388:2866604(actor,1,-4), once per source update. */
     uint32_t args[]={a,1};float cost[]={-4};
     ok=call(MAIN+0x2a5ebc,args,2,cost,1,&r);
     bool feedback_changed=false;
     if(ok)ok=water_lance_rush_feedback(&feedback_changed);
     if(feedback_changed)goto lance_update_finished;
     s.target_yaw=water_lance_rush_yaw(s.target_yaw,lance.direction_angle,lance.stick.magnitude,tick);
     lance.rush_contact_clock-=f32(a+0x50c)*tick*.5f;
     if(ok && lance.rush_contact_clock<=0){lance.rush_contact_clock=13;ok=water_lance_submit(20,2);}
     if(ok && f32(a+0x13e0)<=0)ok=water_lance_request(54);
     else if(ok && done && !lance.rush_fast) {
      lance.rush_fast=true;uint32_t rate_args[]={a};float rate[]={1.2f};
      ok=call(MAIN+0x53a0f8,rate_args,1,rate,1,&r);
     }
     /* JP2885640: REC618 is a 32-sector scene-contact bitmap. GU2E8330
      * produces the same body-relative sectors at actor+2E80; sphere_hook
      * resets them per query. Weapon recoil and stamina stop take priority.
      * JP2884CC8 requests water 4:58/80, whose recovery returns to 4:54. */
     if(ok && lance.logical==1152 && (u32(a+0x2e80)&0xe0000007u))ok=water_lance_request(58);
    } else if(done){lance.segment++;ok=water_lance_segment();}
   } else if(done && lance.segment+1<recipe->count){lance.segment++;ok=water_lance_segment();}
   else if(done && lance.request==47 && !lance.overlay_owned) {
    /* JP28848B4: final secondary1055@128, followed by ten source
     * ticks measured from this handoff, not from the attack's entry. */
    ok=water_lance_guard_overlay();lance.elapsed=0;
    if(ok){ok=invoke(0x283238,a,0,0x10,0,&r);lance.guard_owned=ok;}
   }
   else if(done && lance.request==47 && lance.elapsed<=10){}
   else if(done)ok=recipe->return_group==4?water_lance_request(recipe->return_request):recipe->return_group==5?water_lance_guard(true):water_lance_idle_blend(4);
   if(ok && lance.mode==LANCE_ACTION && lance.request!=50 && lance.request!=52 && lance.request!=53 && lance.request!=62 && lance.request!=60 && lance.contact_owned && !lance.feedback_consumed) {
    unsigned grade=255;ok=water_lance_contact_grade(&grade);
    if(ok && grade<=5){lance.feedback_consumed=true;if(grade<=1 || grade==5)ok=water_lance_request(60);}
   }
  } else if(lance.mode==LANCE_DRAW) {
   /* JP28B38AC excludes source types1..3 from held-X draw followup. */
   if(done)ok=water_lance_idle();
  } else if(lance.mode==LANCE_SHEATHE && done) {
   water_lance_cancel();s.clip=~0u;s.stop_delay=moving?20:0;ok=play(moving?9:0,4);
  } else if(lance.mode==LANCE_GUARD_SWIM) {
   lance.guard_elapsed-=tick*.5f;
   if(moving) {
    WaterGlRequestAngles out=water_gl_camera_target(lance.camera_yaw,lance.camera_pitch,lance.stick.angle,false,s.target_pitch);
    s.target_yaw=out.yaw;s.target_pitch=out.pitch;
    if(!(sh&0x80))ok=water_lance_guard(true);
   } else if(lance.guard_elapsed<=0)ok=water_lance_guard(true);
  } else if(lance.mode==LANCE_GUARD_START || lance.mode==LANCE_GUARD || lance.mode==LANCE_GUARD_END) {
   lance.guard_elapsed+=tick*.5f;
   if(lance.mode==LANCE_GUARD_START && done) {
    /* JP28CC9E0..A2C advances the internal phase, preserving REC440.
     * A fresh guard request would reset the minimum raise-time clock. */
    lance.mode=LANCE_GUARD;lance.table=0x102b26c0;
    ok=water_lance_play(1055,2,0);
   }
   else if(lance.mode==LANCE_GUARD && !water_lance_common_has(17) && lance.guard_elapsed>16) {
    lance.mode=LANCE_GUARD_END;lance.table=0;ok=water_lance_guard_clear() && water_lance_play(1056,2,0);
   } else if(lance.mode==LANCE_GUARD_END && done)ok=water_lance_idle();
  } else if(lance.mode==LANCE_EVADE) {
   water_evade_window_tick(tick);
   if(done) {
    s.evade_timer_owned=false;
    if(lance.request==23 || lance.request==24){lance.mode=LANCE_EVADE_RECOVERY;ok=water_lance_play(lance.request==23?1065:1067,8,0);}
    else ok=water_lance_idle_blend(8);
   }
  } else if(lance.mode==LANCE_EVADE_RECOVERY && done)ok=water_lance_idle();
 }
lance_update_finished:
 if(ok && water_lance_active()){water_lance_turn(tick);ok=water_lance_integrate(tick);}
 lance.previous_tokens=tokens;memcpy(lance.previous_common,lance.common,sizeof lance.common);
 if(!ok){water_lance_cancel();s.fault=true;event("water lance native operation failed");}
 return true;
}
