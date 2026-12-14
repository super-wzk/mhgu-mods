/* JP96 type8 owner. Source requests and clocks; W6 native host services. */
#include "water_sa_rules.h"
#include "water_sa_services.h"
static bool water_sa_rate(float rate) {
 uint32_t r=0;return call(MAIN+0x53a0f8,&s.actor,1,&rate,1,&r);
}
static bool water_sa_reset_request(void) {
 water_sa_clear_contact();
 if(sa.rate_owned){sa.rate_owned=false;if(!water_sa_rate(1))return false;}
 sa.feedback_consumed=false;sa.command_table=0;sa.swim_remaining=0;
 memset(sa.buffered,0,sizeof sa.buffered);
 uint32_t r=0;return invoke(0x29b12c,s.actor,255,255,0,&r);
}
static void water_sa_cancel(void) {
 if(water_sa_active())sa.interrupts++;
 if(sa.mode==SA_EVADE || sa.mode==SA_EVADE_RECOVERY)water_evade_window_cancel();
 water_sa_clear_contact();
 if(sa.rate_owned){sa.rate_owned=false;if(!water_sa_rate(1))s.fault=true;}
 sa.mode=SA_OFF;sa.logical=0;sa.table=0;sa.public_active=false;sa.row_override=false;
 sa.chord=(WaterAttackChord){0};sa.previous_tokens=0;sa.b_input=(WaterGlBInput){0};
 memset(sa.common,0,sizeof sa.common);memset(sa.previous_common,0,sizeof sa.previous_common);
 sa.turn_lean=0;sa.drawn=(u8(s.actor+0x2749)&1)!=0;
}
static void water_sa_initialize(void) {
 if(sa.initialized)return;
 put32(s.actor+0x332c,50);putf(s.actor+0x3330,150);sa.initialized=true;
}
static void water_sa_prewarm(void) {
 if(s.actor_valid && scratch && water_sa_type(s.actor)) {
  water_sa_initialize();(void)water_sa_bind();(void)water_sa_geometry_bind();water_sa_audio_prewarm(s.actor);water_sa_fx_prewarm();water_sa_source_models_prewarm();(void)water_sa_shell_ready();
 }
}
static void water_sa_gauge_change(int amount) {
 bool fast=false,slow=false;uint32_t r=0;
 if(amount>0) {
  /* Same effective Focus identities as the accepted DB adapter and GU's
   * native11A7968. Source193 takes priority over194. */
  const unsigned skills[]={0x98,0x10a,0x11c,0x125};
  for(unsigned i=0;i<4;i++)if(invoke(0x2864c4,s.actor,skills[i],0,0,&r) && r){fast=true;break;}
  if(!fast)slow=invoke(0x2864c4,s.actor,0x99,0,0,&r) && r;
 }
 put32(s.actor+0x332c,water_sa_gauge_add((int)u32(s.actor+0x332c),amount,fast,slow));
}
static unsigned water_sa_class(void) {
 bool can=water_sa_restore_allowed(u16(s.actor+0x2506)==8?8:3,(int16_t)u16(s.actor+0x13d6),8,
  (u8(s.actor+0x2749)&1)!=0,water_sa_sword(s.actor));
 return water_sa_gauge_class((int)u32(s.actor+0x332c),can);
}
static void water_sa_clock_hook(Cpu *c) {
 uint32_t a=c->r[0];
 /* A public reaction temporarily releases swimming ownership. The source
  * timer remains the SA timer in that water lifecycle, including sheathed
  * public actions. Never update a remote hunter's gauge through sa. */
 bool water=a==s.actor && s.actor_valid && !s.fault && water_sa_type(a) &&
  u8(a+0x1054)==s.area && (s.swimming || s.reaction_pending || s.hurt_active || sa.public_active);
 if(!water){original(c,MAIN+0x11a75f8);return;}
 Cpu *old=active_cpu;bool nested=in_call;active_cpu=c;in_call=false;
 water_sa_initialize();
 if(water_sa_restore_allowed(u16(a+0x2506)==8?8:3,(int16_t)u16(a+0x13d6),8,
    (u8(a+0x2749)&1)!=0,water_sa_sword(a))) {
  float timer=f32(a+0x3330)-f32(a+0x1c)*.5f;
  if(timer<=0){timer=150;water_sa_gauge_change(5);}
  putf(a+0x3330,timer);
 }
 active_cpu=old;in_call=nested;c->r[0]=0;
}
static bool water_sa_idle_blend(float blend) {
 if(!water_sa_reset_request())return false;
 sa.mode=SA_IDLE;sa.table=water_sa_sword(s.actor)?0x102a4780:0x102a4540;sa.returns++;
 sa.b_input.state=0;return water_sa_play(1050,blend,0);
}
static bool water_sa_idle(void){return water_sa_idle_blend(4);}
static bool water_sa_swim(void) {
 if(sa.mode==SA_IDLE && sa.logical==1053)return true;
 if(!water_sa_reset_request())return false;
 sa.mode=SA_IDLE;sa.table=water_sa_sword(s.actor)?0x102a4780:0x102a4540;sa.swim_remaining=20;
 return water_sa_play(1053,4,0);
}
static bool water_sa_request(unsigned request) {
 unsigned prior_motion=sa.logical;float prior_frame=f32(s.actor+0x500);
 if(!water_sa_reset_request())return false;
 sa.request=request;sa.segment=sa.strike=0;sa.finish_shell_fired=false;sa.table=0;sa.starts++;
 if(request==2 || request==1046 || request==1083) {
  bool draw=request==2;sa.mode=draw?SA_DRAW:SA_SHEATHE;
  if(draw)put32(s.actor+0x3328,0);
  return water_sa_equipment(draw) && water_sa_play(draw?1051:request==1083?1057:1052,4,0);
 }
 const WaterSaRecipe *r=water_sa_recipe(request);if(!r)return false;
 sa.mode=SA_ACTION;
 if(!sa.drawn && !water_sa_equipment(true))return false;
 /* Each source handler commits mode before its first animation/attack. */
 put32(s.actor+0x3328,r->segment[0].sword);
 if(request==46)putf(s.actor+0x3330,0);
 if(request>=77 && request<=80)sa.repeat=0;
 if(request==61 || request==62){sa.count=sa.debounce=0;sa.pending_finisher=false;}
 if(r->cost)water_sa_gauge_change(r->cost);
 if(request==63) {
  sa.segment=prior_motion==1155 && prior_frame>=38 && prior_frame<74;
  return water_sa_play(sa.segment?1157:1156,8,0);
 }
 if(request==89) {
  sa.count=0;sa.input_clock=sa.input_previous=sa.contact_clock=0;sa.deadline=30;sa.repeat=(uint8_t)(sa.repeat+1);
  /* JP2864E50 plays the main channel only if its motion differs.
   * Repeated89 renews its source timers/contact without rewinding1173. */
  sa.table=0x102a2720;
  bool ok=prior_motion==1173 || water_sa_play(1173,6,0);
  return ok && water_sa_submit(27,0);
 }
 return water_sa_segment();
}
static bool water_sa_evade(unsigned request) {
 unsigned logical;
 switch(request) {
  case 23:case 81:logical=1064;break;case 24:case 82:logical=1066;break;
  case 25:logical=1061;break;case 26:logical=1060;break;case 27:logical=1062;break;
  case 100:logical=1068;break;case 101:logical=1069;break;default:return false;
 }
 bool same=sa.logical==logical;
 if(!water_sa_reset_request())return false;
 sa.mode=SA_EVADE;sa.request=request;sa.table=0;sa.chord=(WaterAttackChord){0};
 if(request==23 || request==81)sa.table=0x102b6364;
 else if(request==24 || request==82)sa.table=0x102b63a4;
 else if(request==27 && !water_sa_sword(s.actor))sa.table=0x102a2820;
 if(request!=27){s.target_yaw=u16(s.actor+0xfec);s.target_pitch=(int16_t)s.pitch;}
 /* 28B8248/8298 play-if-different; repeated81/82 renew the native
  * invulnerability window without rewinding the looping body or paying again. */
 return ((same && (request==81 || request==82)) || water_sa_play(logical,request>=100?2:4,0)) &&
  water_evade_window_begin_cost(request!=81 && request!=82);
}
static void water_sa_read_input(void) {
 bool restricted=f32(s.actor+0x1464)>0 || u32(s.actor+0x1470)!=0;
 sa.stick=restricted?(WaterGlStick){0}:water_weapon_raw_stick();
 WaterGlRequestAngles camera=water_weapon_camera_angles();
 sa.camera_yaw=camera.yaw;sa.camera_pitch=camera.pitch;
 sa.direction_projected=u32(s.actor+0x2540)==0;
 sa.direction_angle=water_gl_relative_angle(sa.stick.angle,sa.direction_projected,s.target_yaw,sa.camera_yaw);
}
static bool water_sa_common_has(unsigned id) {
 return id<96 && ((sa.common[id/32]|sa.previous_common[id/32])&(1u<<(id%32)))!=0;
}
static void water_sa_common_produce(uint16_t fresh,uint16_t source_held,unsigned latch,bool moving,uint16_t angle) {
    memset(sa.common,0,sizeof sa.common);
    if(source_held&4)sa.common[1]|=1u<<(38-32);
    if(source_held&16)sa.common[1]|=1u<<(39-32);
    /* JP286A2C8: B held beyond4 source ticks produces both repeat tokens,
     * regardless of the stick sector used for the initial evade. */
    if(!(fresh&0x80) && (source_held&0x40) && sa.b_input.duration>4)sa.common[1]|=(1u<<(38-32))|(1u<<(39-32));
    if(fresh&0x10)sa.common[0]|=(1u<<13)|(1u<<14);
    if(latch&1)sa.common[0]|=(1u<<10)|(1u<<11);
    if(source_held&0x80) {
        if(latch&8)sa.common[0]|=(1u<<18)|(1u<<19)|(1u<<15)|(1u<<16);
        else if(latch&1)sa.common[0]|=(1u<<15)|(1u<<16);
    }
    if(fresh&0x80) {
        sa.common[0]|=(1u<<4)|(1u<<25);
        if(moving || sa.stick.magnitude>=50) {
            /* JP28699D8 produces the vertical and lateral sectors separately.
             * Diagonal endpoints may carry both; the source table resolves
             * priority. Unprojected vertical sectors require12000, projected
             * ones use28698F0's50 gate, just like the lateral sectors. */
            if(u32(s.actor+0x2540)==0 || sa.stick.magnitude>=12000) {
                if(angle>=0xa38e && angle<=0xdc72)sa.common[2]|=1u<<1;
                else if(angle>=0x238e && angle<=0x5c72)sa.common[2]|=1u;
            }
            if(angle>=0xdc72 || angle<=0x238e)sa.common[2]|=1u<<4;
            else if(angle>=0x5c72 && angle<=0xa38e)sa.common[2]|=1u<<5;
        }
    }
    if(sa.b_tokens&1)sa.common[1]|=1u;
    if(sa.b_tokens&2)sa.common[1]|=2u;
    if(sa.b_tokens&4)sa.common[2]|=1u<<(79-64);
}
static bool water_sa_extra(unsigned extra) {
 switch(extra) {
  case 44:return u32(s.actor+0x332c)==0;
  case 45:case 76:return u32(s.actor+0x332c)>0;
  case 53:return water_sa_class()>1;
  case 0:case 75:return true; /* Source extra75 jumps directly to success. */
  case 1:return f32(s.actor+0x13e0)>=150;
  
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
  case 0x401c:return sa.mode==SA_IDLE && sa.swim_remaining<=0;
  default:return false;
 }
}
static const WaterSaCommand *water_sa_choose(uint64_t tokens) {
 float frame=f32(s.actor+0x500);
 if(sa.command_table!=sa.table){sa.command_table=sa.table;memset(sa.buffered,0,sizeof sa.buffered);}
 for(unsigned i=0;i<sizeof water_sa_commands/sizeof water_sa_commands[0];i++) {
  const WaterSaCommand *c=&water_sa_commands[i];if(c->table!=sa.table)continue;
  float extent=f32(s.actor+0x504);
  float lo=c->lo<0?extent+c->lo:c->lo,hi=c->hi<0?extent+c->hi:c->hi;
  if(c->lo>=999 && !complete())continue;
  if(c->lo<999 && frame<lo-c->buffer)continue;
  if(c->hi!=0 && c->hi<999 && frame>hi)continue;
  unsigned condition=c->condition&0x3fff;bool match=false;
  if(!condition)match=true;
  else if(condition==25 || condition==26 || condition==29) {
   match=c->token<64 && ((tokens|sa.previous_tokens)&(1ull<<c->token));
   if(condition==26)match=match && c->direction==0x20000000 && sa.stick.magnitude>=50 &&
    water_gl_angle_in(sa.direction_angle,0x2000,0x6000);
   if(condition==29)match=match && sa.stick.magnitude>=12000;
  } else if(condition==22 || condition==23)match=water_sa_common_has(c->token) && (condition!=23 || sa.stick.magnitude>=12000);
  else if(condition==9)match=sa.stick.magnitude>=25000;
  if(match)sa.buffered[i]=1;
  if(c->lo<999 && frame<lo)continue;
  if(!(match || (c->buffer>0 && sa.buffered[i])))continue;
  if((c->condition&0x8000) && !water_sa_extra(c->extra)){sa.buffered[i]=0;continue;}
  return c;
 }
 return NULL;
}
static bool water_sa_commands_step(uint64_t tokens,bool *taken) {
 *taken=false;const WaterSaCommand *c=water_sa_choose(tokens);if(!c)return true;
 unsigned request=c->request;
 if(c->group==137 || c->group==139 || (c->group==0 && request==158))return water_sa_public_request(request,taken);
 WaterGlRequestAngles out=water_gl_request_angles(c->flags,(c->condition&0x4000)!=0,sa.stick.magnitude,sa.stick.angle,
  sa.direction_projected,sa.camera_yaw,s.target_yaw,s.target_pitch);
 s.target_yaw=out.yaw;s.target_pitch=out.pitch;*taken=true;
 if(c->group==4) {
  /* JP289ED08 replaces insufficient-gauge water morph requests with reload. */
  if((request==67 || request==73) && water_sa_class()>=2)request=49;
  return water_sa_request(request);
 }
 if(c->group==1 && request==6)return water_sa_swim();
 if(c->group==6)return water_weapon_request_stun();
 if(c->group==0 && (request==46 || request==83))return water_sa_request(1000+request);
 if(c->group==0)return water_sa_evade(request);
 *taken=false;return true;
}
static bool water_sa_cross(float previous,float current,float at) {
 return previous<=current?previous<at && current>=at:
  (at>previous || (at>=(float)water_sa_loops[sa.clip] && current>=at));
}
static bool water_sa_feedback(void) {
 unsigned grade=255;if(!water_sa_contact_grade(&grade))return false;
 if(grade==255)return true;
 sa.feedback_consumed=true;
 unsigned action=water_sa_feedback_action(sa.request,water_sa_sword(s.actor),u32(s.actor+0x13f0),grade);
 if(action==1)return water_sa_request(water_sa_sword(s.actor)?83:64);
 if(action==2) {
  /* Source truncates current-10 before replay, preserving the original
   * row/serial and chooser state; this is not a new request or strike. */
  unsigned logical=sa.logical;
  float start=(float)(int)(f32(s.actor+0x500)-10);
  if(!water_sa_play(logical,10,start) || !water_sa_rate(.7f))return false;
  sa.rate_owned=true;
 }
 return true;
}
static bool water_sa_move(float current) {
 WaterSaRoot root=water_sa_root(sa.clip);float before[3],after[3],loop[3];
 if(!root.count || !isfinite(current))return false;
 water_sa_root_sample(root,sa.previous,before);water_sa_root_sample(root,current,after);
 water_sa_root_sample(root,(float)water_sa_loops[sa.clip],loop);
 for(unsigned i=0;i<3;i++) {
  sa.move_local[i]=after[i]-before[i];
  if(current<sa.previous)sa.move_local[i]+=root.xyz[root.count-1][i]-loop[i];
 }
 sa.previous=current;return true;
}
static bool water_sa_loop_step(uint64_t tokens,float previous,float current) {
 bool cross90=water_sa_cross(previous,current,90),cross88=water_sa_cross(previous,current,88);
 unsigned request=sa.request,next=0;uint32_t result=0;
 if(request==62 && (tokens&(1ull<<10)))sa.pending_finisher=true;
 if(request==62 && sa.pending_finisher && water_sa_cross(previous,current,36))next=54;
 if(cross88 || water_sa_cross(previous,current,54)) {
  uint32_t args[]={s.actor,1};float cost[]={-100};
  if(!call(MAIN+0x2a5ebc,args,2,cost,1,&result))return false;
 }
 if(cross90) {
  if(sa.count<5 || (request==61 && f32(s.actor+0x13e0)<=0))return water_sa_request(63);
  if(request==61)return water_sa_request(62);
  sa.count=sa.debounce=0;return !next || water_sa_request(next);
 }
 /* 2894FF4 schedules a successor. The outgoing source update still pays,
  * updates input history and submits its crossing contact before handoff. */
 if(request==62 && f32(s.actor+0x13e0)<=0)next=63;
 if(sa.debounce)sa.debounce--;
 if((tokens&(1ull<<12)) && !sa.debounce){sa.debounce=3;sa.count=(uint8_t)(sa.count+1);}
 bool ok=true;
 if(water_sa_cross(previous,current,34))ok=water_sa_submit(request==61?20:22,0);
 else if(water_sa_cross(previous,current,72))ok=water_sa_submit(request==61?21:23,0);
 return ok && (!next || water_sa_request(next));
}
static bool water_sa_discharge_step(uint64_t tokens,float dt) {
 if(sa.input_clock>0){sa.input_previous=sa.input_clock;sa.input_clock-=dt;}
 if((tokens&(1ull<<7)) && ((sa.input_previous>0 && sa.input_clock<=0) ||
    (sa.input_previous<0 && sa.input_clock>=0) || (sa.input_previous==0 && sa.input_clock==0))) {
  sa.input_clock=sa.input_previous=3;sa.count=(uint8_t)(sa.count+1);
 }
 sa.deadline-=dt;unsigned next=0;
 if((int)sa.deadline<=0)next=sa.count>=4 && water_sa_class()<=2?(sa.repeat>=2?81:89):90;
 sa.contact_clock+=dt;
 /* Source still updates the contact clock after scheduling81/90; repeating89
  * returns immediately. Submit the outgoing contact before installing next. */
 if(next==89)return water_sa_request(89);
 if(sa.contact_clock>=10){sa.contact_clock=0;if(!water_sa_submit(27,0))return false;}
 return !next || water_sa_request(next);
}
static bool water_sa_tick(float tick) {
 uint32_t a=s.actor,r=0;
 if(!water_sa_type(a)){if(water_sa_active())water_sa_cancel();return false;}
 /* Select the original equipment resource before this tick's animation,
  * attachment and contact consumers, including the first water request. */
 water_sa_source_models_tick(a);
#ifndef MHGU_GUEST_NRO
 DWORD foreground=0;GetWindowThreadProcessId(GetForegroundWindow(),&foreground);
 if(foreground!=GetCurrentProcessId()){if(water_sa_active()){stop_water_velocity();return true;}return false;}
#endif
 uint16_t fresh=u16(a+0x13f8),held=u16(a+0x13f4);
 if(!invoke(0x65f93c,0,0,0,0,&r)){s.fault=true;return true;}
 uint16_t sf=water_attack_from_gu(fresh,(uint16_t)r)|((fresh&0x80)?0x40:0),sh=water_attack_from_gu(held,(uint16_t)r)|((held&0x80)?0x40:0);
 water_sa_read_input();bool moving=sa.stick.magnitude>=12000;
 bool restricted=f32(a+0x1464)>0 || u32(a+0x1470)!=0;
 sa.b_tokens=water_gl_b_step(&sa.b_input,(fresh&0x80)!=0,(held&0x80)!=0,restricted,restricted?1:0,tick*.5f,sa.stick);
 unsigned latch=water_attack_chord(&sa.chord,sf,sh,tick*.5f);
 uint64_t tokens=water_sa_tokens(latch,sf,sa.stick.magnitude>=50 && water_gl_angle_in(sa.direction_angle,0xa000,0xe000),false);
 water_sa_common_produce(fresh,sh,latch,moving,sa.direction_angle);
 if(!water_sa_active()) {
  if(s.evading || s.native_item)return false;
  bool drawn=(u8(a+0x2749)&1)!=0,travelling=water_weapon_sheathed_attack_state();
  bool direct=!drawn && water_sa_common_has(travelling?18:15);
  if(!drawn && !direct && !water_sa_common_has(10)) {
   memcpy(sa.previous_common,sa.common,sizeof sa.common);sa.previous_tokens=tokens;return false;
  }
  if(!release_running() || !water_sa_bind()){s.fault=true;return true;}
  sa.drawn=drawn;s.clip=~0u;
  if(direct)water_weapon_draw_guard_target(sa.stick,sa.camera_yaw);
  bool ok=drawn?water_sa_idle():direct?water_sa_request(water_sa_class()>=2?49:73):water_sa_request(travelling?48:2);
  if(ok && drawn){bool taken=false;ok=water_sa_commands_step(tokens,&taken);}
  sa.previous_tokens=tokens;memcpy(sa.previous_common,sa.common,sizeof sa.common);
  if(!ok)s.fault=true;stop_water_velocity();return true;
 }
 if(sa.swim_remaining>0)sa.swim_remaining-=tick*.5f;
 float current=f32(a+0x500),previous=sa.previous;bool done=complete(),taken=false;
 bool ok=water_sa_move(current);
 if(sa.mode==SA_IDLE && sa.logical==1053 && sa.stick.magnitude>=25000) {
  WaterGlRequestAngles out=water_gl_camera_target(sa.camera_yaw,sa.camera_pitch,sa.stick.angle,false,s.target_pitch);
  s.target_yaw=out.yaw;s.target_pitch=out.pitch;
 }
 if(ok && sa.mode==SA_ACTION)ok=water_sa_strikes();
 if(ok && sa.table)ok=water_sa_commands_step(tokens,&taken);
 if(ok && !taken && sa.mode==SA_ACTION && (sa.request==81 || sa.request==82) &&
    !done && !sa.finish_shell_fired && water_sa_cross(previous,current,12)) {
  ok=water_sa_shell_fire(sa.request==81?3:5);sa.finish_shell_fired=ok;
 }
 if(sa.public_active)return true;
 if(ok && !taken) {
  if(sa.mode==SA_IDLE) {
   if(sa.logical==1053 && !moving && sa.swim_remaining<=0)ok=water_sa_idle_blend(10);
  } else if(sa.mode==SA_ACTION) {
   const WaterSaRecipe *recipe=water_sa_recipe(sa.request);
   if(sa.request==61 || sa.request==62)ok=water_sa_loop_step(tokens,previous,current);
   else if(sa.request==89)ok=water_sa_discharge_step(tokens,tick*.5f);
   else if(done && sa.segment+1<recipe->count){sa.segment++;ok=water_sa_segment();}
   else if(done)ok=recipe->return_group==4?water_sa_request(recipe->return_request):water_sa_idle();
   if(ok && sa.mode==SA_ACTION && sa.request!=64 && sa.request!=83 && sa.contact_owned && !sa.feedback_consumed) {
    ok=water_sa_feedback();
   }
  } else if(sa.mode==SA_DRAW && done)ok=water_sa_idle();
  else if(sa.mode==SA_SHEATHE && done) {
   water_sa_cancel();s.clip=~0u;s.stop_delay=moving?20:0;ok=play(moving?9:0,4);
  } else if(sa.mode==SA_EVADE) {
   water_evade_window_tick(tick);
   if(done) {
    s.evade_timer_owned=false;
    if(sa.request==23 || sa.request==24 || sa.request==81 || sa.request==82){sa.mode=SA_EVADE_RECOVERY;sa.table=0;ok=water_sa_play(sa.request==23 || sa.request==81?1065:1067,8,0);}
    else ok=water_sa_idle_blend(8);
   }
  } else if(sa.mode==SA_EVADE_RECOVERY && done)ok=water_sa_idle();
 }
 if(ok && water_sa_active()){water_sa_turn(tick);ok=water_sa_integrate(tick);}
 sa.previous_tokens=tokens;memcpy(sa.previous_common,sa.common,sizeof sa.common);
 if(!ok){water_sa_cancel();s.fault=true;event("water switchaxe native operation failed");}
 return true;
}
