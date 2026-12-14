/* XR basic Cat7 handlers. Private source clips, source HTD/HTS and
 * accepted GU primary sequence own timing. A01..A15 are not replaced. */

typedef struct {uint8_t entry,group,param,air;uint16_t motion;} NefBasicEntry;
static const NefBasicEntry kBasicEntries[]={
 {0,16,0,0,NEF_BASIC_M55},{30,16,1,0,NEF_BASIC_M55},
 {1,17,0,0,NEF_BASIC_M56},{31,17,1,0,NEF_BASIC_M56},
 {2,18,0,0,NEF_BASIC_M46},{36,18,1,0,NEF_BASIC_M46},{51,18,0,0,NEF_BASIC_M46},
 {9,24,0,3,NEF_BASIC_M53},
 {10,25,0,3,NEF_BASIC_M49},{21,25,1,3,NEF_BASIC_M49},{22,25,2,3,NEF_BASIC_M49},
 {11,26,0,3,NEF_BASIC_M52},{35,26,1,3,NEF_BASIC_M52},
 {12,27,0,3,NEF_BASIC_M54},
 {13,28,0,3,NEF_BASIC_M57},{14,28,1,3,NEF_BASIC_M58},
 {15,29,0,1,NEF_BASIC_M49},{16,29,1,1,NEF_BASIC_M49},{17,29,2,1,NEF_BASIC_M49},
 {18,29,16,3,NEF_BASIC_M49},{19,29,17,3,NEF_BASIC_M49},{20,29,18,3,NEF_BASIC_M49},
 {23,29,19,3,NEF_BASIC_M49},{25,29,20,3,NEF_BASIC_M49}};
#define BASIC_SELECTIONS (2u*sizeof(kBasicEntries)/sizeof(kBasicEntries[0]))
static unsigned g_basic_selection;
/* XR1003587DC has one last-writer attraction slot, not summed forces.
 * 100356480 expires it after two global frames. */
static struct {uint32_t owner,channel;float p[3],speed,left;uint8_t area;} g_basic_pull;
static uint32_t basic_local_player(void) {
 uint32_t slot=read32(MAIN+0x1838d80u),manager=slot?read32(slot):0;
 /* NEF-P1 is the local single-player route; sPlayer::getPlayer(0). */
 return manager?read32(manager+28u):0;
}
static void basic_pull_tick(uint32_t actor,float dt) {
 if(!g_basic_pull.owner)return;
 if(g_basic_pull.owner!=actor||!is_active_nef_quest()||!move05_unit_live(actor)||
    read32(actor+0xb624u)!=g_basic_pull.channel)g_basic_pull.left=0;
 else g_basic_pull.left-=dt;
 if(g_basic_pull.left<=0)memset(&g_basic_pull,0,sizeof(g_basic_pull));
}
static void basic_player_pull(Cpu *c,uint32_t pl) {
 if(!is_active_nef_quest()||!g_basic_pull.owner||g_basic_pull.left<=0.f||
    pl!=basic_local_player()||!move05_unit_live(pl)||!move05_unit_live(g_basic_pull.owner)||
    read32(g_basic_pull.owner+0xb624u)!=g_basic_pull.channel||read8(pl+0x1054u)!=g_basic_pull.area)return;
 float dx=g_basic_pull.p[0]-readf32(pl+0x40u),dy=g_basic_pull.p[1]-readf32(pl+0x44u),dz=g_basic_pull.p[2]-readf32(pl+0x48u);
 /* 100358A04 uses strict THREE-dimensional admission; movement is horizontal. */
 if(dx*dx+dy*dy+dz*dz>=1800.f*1800.f)return;
 move05_player_shift(c,pl,dx,dz,g_basic_pull.speed*get_unit_dt(pl));
}
static bool basic_segment(Cpu *c,uint32_t owner,const float from[3],const float to[3],unsigned mode,float hit[3],unsigned *land){
 uint32_t got=read32(MAIN+0x1839320u),mgr=got?read32(got):0;
 GuestFn fn=lookup(MAIN+0x182f70u);if(!mgr||!fn)return false;
 Cpu saved=*c;uint32_t sp=(saved.r[13]-128u)&~15u;uint8_t old[128];memcpy(old,(void *)(GB+sp),128);memset((void *)(GB+sp),0,128);
 for(unsigned i=0;i<3;i++){writef32(sp+32+4*i,from[i]);writef32(sp+48+4*i,to[i]);}
 write32(sp,sp+64);write32(sp+8,sp+80);write32(sp+12,mode);write32(sp+16,0xffffu);write32(sp+20,0x400u);
 c->r[0]=mgr;c->r[1]=sp+32;c->r[2]=sp+48;c->r[3]=read8(owner+0x1054u);c->r[13]=sp;c->pc=MAIN+0x182f70u;
 bool outer=g_in_guest_call;g_in_guest_call=true;fn(c);g_in_guest_call=outer;
 bool ok=c->r[0]!=0;
 if(ok){
  for(unsigned i=0;i<3;i++)hit[i]=readf32(sp+64+4*i);
  /* GU 601815A4 splits the low attribute bits across three bytes. */
  if(land)*land=nef_surface_flags(sp+80u);
 }
 *c=saved;memcpy((void *)(GB+sp),old,128);return ok;
}
static uint32_t basic_post_world(Cpu *c,uint32_t actor,unsigned pid,const float pos[3],const float deg[3],const float scale[3]){
 uint32_t req=actor+0xb640u;
 init_world_effect_req(c,actor,req,pos[0],pos[1],pos[2]);
 write32(req+8u,3u); /* Native world beam request at 610B04E4. */
 /* Bit 1 selects the request angles. Only override the PEL scale when the
  * caller supplies one (the ordinary attraction field is authored at 1.2). */
 write32(req+0x14u,read32(req+0x14u)|2u|(scale?0x40000000u:0u));
 for(unsigned i=0;i<3;i++){
  writef32(req+0x30u+4*i,deg[i]);
  if(scale)writef32(req+0x40u+4*i,scale[i]);
 }
 return guest_call4(c,RVA_POST_PEL_EFFECT,actor,2,pid,req);
}
static void basic_update_world_effect(Cpu *c,uint32_t h,const float pos[3],const float deg[3]){
 /* Keep the delayed world request coherent before the first draw node exists.
  * The native setters update both active transform nodes. */
 Cpu saved=*c;
 uint32_t sp=(saved.r[13]-48u)&~15u;
 uint8_t old[48];memcpy(old,(void *)(GB+sp),sizeof(old));
 c->r[13]=sp;
 for(unsigned i=0;i<3;i++){
  writef32(h+0x70u+4*i,pos[i]);
  writef32(h+0x130u+4*i,pos[i]);
  writef32(h+0xa0u+4*i,deg[i]);
  writef32(sp+4*i,pos[i]);
  writef32(sp+16u+4*i,deg[i]);
 }
 write32(sp+12u,0);write32(sp+28u,0);
 guest_call4(c,0x32a4c4u,h,sp+16u,0,0);
 guest_call4(c,0x32a45cu,h,sp,0,0);
 *c=saved;memcpy((void *)(GB+sp),old,sizeof(old));
}
/* XR A57944..A57A68. GU103 is XR joint 3. The hit segment and the
 * sustained visual both use its world +Z, including the animated neck. */
static bool basic_beam_ray(uint32_t actor,float from[3],float to[3]){
 uint32_t bmap=read32(actor+0x498),bbuf=read32(actor+0x494);unsigned bone=read8(bmap+103u);
 if(bone>=read32(actor+0x490))return false;
 uint32_t m=bbuf+0x10+0xa0*bone;
 float norm=0;for(unsigned i=0;i<4;i++){float v=readf32(m+32+4*i);norm+=v*v;}norm=sqrtf(norm);
 for(unsigned i=0;i<3;i++){from[i]=readf32(m+48+4*i);to[i]=from[i]+(norm>0?readf32(m+32+4*i)/norm*1500.f:0);}
 return true;
}
static bool basic_stream_pose(const float from[3],const float to[3],float pos[3],float deg[3]){
 float dx=to[0]-from[0],dy=to[1]-from[1],dz=to[2]-from[2];
 float horizontal=sqrtf(dx*dx+dz*dz);
 if(horizontal==0.f && dy==0.f)return false;
 /* World PEL2503: apply the XR +220 only here. GU 608A7DC4 order 4
  * gives +Z=(sin(yaw)cos(pitch),-sin(pitch),cos(yaw)cos(pitch)). */
 for(unsigned i=0;i<3;i++)pos[i]=from[i]+(to[i]-from[i])*(220.f/1500.f);
 deg[0]=atan2f(-dy,horizontal)*57.29577951308232f;
 deg[1]=atan2f(dx,dz)*57.29577951308232f;
 deg[2]=0.f;
 return true;
}
static struct {uint16_t yaw;uint32_t sweep_rotation[3];unsigned loops1,loops2;float distance,speed,sound,sweep_frame,sweep_ticks;} g_basic;
static const NefBasicEntry *basic_entry(void){
 return &kBasicEntries[g_basic_selection/2u];
}

static void basic_arm(Cpu *c,uint32_t actor,unsigned a,unsigned b){
 unsigned x=0,y=0;
 for(unsigned i=0;i<sizeof(kBasicBody)/sizeof(kBasicBody[0]);i++){
  if(kBasicBody[i][0]==a)x=kBasicBody[i][1];if(b && kBasicBody[i][0]==b)y=kBasicBody[i][1];
 }
 arm_nef_hitbox(c,actor,x,y,0,true);
}
static void basic_yaw(uint32_t actor,uint16_t yaw){
 write32(actor+0xfecu,yaw);uint32_t rec=read32(actor+0x1428u);write32(rec+0x54u,yaw);
}
/* XR 1007F0B64 delegates directly to the primary sequence end predicate.
 * In particular source80 is twelve frames long. */
static bool basic_end(Cpu *c,uint32_t actor){return guest_call4(c,RVA_IS_MOTION_END,actor,0,0,0)==1u;}
static bool basic_to(Cpu *c,uint32_t actor,uint16_t mot,float blend,float start,unsigned stage){
 if(!a15_motion(c,actor,mot,blend,start))return false;
 /* The private LMT carries the XR zero loop point. GU's first-evaluation
  * producer 952C7C owns initialization; a post-setMotion field write would
  * be overwritten before the first loop. */
 g_act.stage=(uint8_t)stage;g_act.flags=0;return true;
}
/* XR EB390/F1838 use rec+1f0 and the positive rec+1f4 multiplier.
 * GU's equivalent size fields are rec+1ac/+1b0, not actor+13a8. */
static float basic_float_height(uint32_t rec){
 float scale=readf32(rec+0x1acu),mult=readf32(rec+0x1b0u);
 return NEF_AERIAL_FLOAT_OFFSET*scale*(mult>0.f?mult:1.f);
}
static void basic_air(Cpu *c,uint32_t actor,unsigned mode){
 uint32_t rec=read32(actor+0x1428u);unsigned before=read8(rec+0x1bau);
 /* Source EB390 converts a ground-relative mode0/3 root to absolute air
  * height exactly once. Mode1 entry from the isolated selector needs this
  * same precondition; switching the mode byte alone leaves it underground. */
 if(mode==1u){
  if(before==0u||before==3u)writef32(rec+0x44u,readf32(rec+0x44u)+basic_float_height(rec));
  guest_call_motion(c,RVA_SET_EXTRA_Y,actor,0,0.f,0.f);
 }
 guest_call4(c,RVA_SET_TARGET_MODE,actor,mode,0,0);
 if(mode==3u)writef32(rec+460u,NEF_AERIAL_FLOAT_OFFSET);
 g_act.aerial_mode=mode==1u||mode==3u;
}
static void basic_height_floor(uint32_t actor){
 /* Source F1838: valid floor plus scaled580 only in absolute mode1/2.
  * Ground-relative mode3 still uses GU BF828/A8138's display offset. */
 uint32_t rec=read32(actor+0x1428u);unsigned mode=read8(rec+0x1bau);
 float floor=readf32(rec+0x5b4u);
 if(read32(rec+0x5b0u)==1u && (mode==1u||mode==2u))floor+=basic_float_height(rec);
 if(readf32(rec+0x44u)<=floor)writef32(rec+0x44u,floor);
}
static float basic_burst_ground(uint32_t actor){
 /* XR DEC58 -> 3F5DAC -> 78AD34(flag1) replaces root Y with
  * 7F1B50 BEFORE adding the forward offset. NEF-P1's ordinary-ground
  * family uses the native floor plus the authored 4cm surface clearance.
  * GU BF340 consumes this same live floor; displayed air Y is unrelated. */
 return readf32(read32(actor+0x1428u)+0x5b4u)+4.f;
}
static void start_basic(Cpu *,uint32_t,uint32_t,uint16_t,uint8_t,uint8_t);
static void basic_idle(Cpu *c,uint32_t actor,bool absolute_height){
 if(g_nef.ctrl_mode==NEF_CTRL_NORMAL_AI){
  uint32_t rec=read32(actor+0x1428u);
  if(g_act.hunt_macro==17 && basic_entry()->entry==15){
   g_a15_selection=g_nef.move05_raised?1:0;
   start_a15(c,actor,rec,g_act.serial,g_act.cat,g_act.act);
   if(!g_act.source_a15)end_nef_custom_action(c,actor);
  }else if(g_act.hunt_macro==33 && basic_entry()->entry==11){
   nef_hunt_recover(c,actor);
  }else nef_hunt_air_continue(c,actor);
  return;
 }
 /* XR 1007EB45C -> Cat0:6; 1007EB328 ->Cat0:3. In the isolated
  * showcase, hand off to the actual source idle sequence and retain its
  * aerial mode until the next explicit action, instead of ground-endAction. */
 /* Actual Cat0:3/6 handlers1002DAA24/1002DAAC4 request source11,
  * not source1 or6. Source12 is the alternate Cat0:3 posture. */
 /* XR DAA5C and DAAF8 settle height mode before the idle pose is sampled. */
 basic_air(c,actor,absolute_height?1u:3u);
 if(!basic_to(c,actor,NEF_BASIC_M11,absolute_height?2.f:0.f,0.f,250u))return;
 disarm_nef_hitboxes(c,actor);
}
static uint32_t basic_post(Cpu *c,uint32_t actor,unsigned pid){
 uint32_t req=actor+0xb640u;guest_call4(c,RVA_CEFFECTREQ_INIT,req,0,0,0);
 write8(req+12u,read8(actor+0x1054u));return guest_call4(c,RVA_POST_PEL_EFFECT,actor,2,pid,req);
}
static uint32_t basic_mouth_fx(uint32_t h){
 if(h<0x10000u || read32(h)!=MAIN+0x1731578u)return 0;
 /* XR attr7 ends with the sequence, not GU 6032969C owner notices. */
 write32(h+404u,0u);
 g_diag.pel_post_cnt++;
 return h;
}
static void basic_stop_beam(Cpu *c,uint32_t channel){
 if(channel==g_basic_beam.channel){
  a05_stop(c,&g_basic_beam.handle,2483u,channel);
  a05_stop(c,&g_basic_beam.stream,2503u,channel);
 }
 memset(&g_basic_beam,0,sizeof(g_basic_beam));
}
static void basic_launch(Cpu *c,uint32_t actor,unsigned sub,bool loop){
 float x,y,z;uint8_t joint=3u; /* XR request joint4 -> GU3. */
 if(sub==30u)joint=103u; /* XR joint3 -> anatomical GU103, generated map. */
 if(!get_nef_joint_world_pos(actor,joint,&x,&y,&z))return;
 uint16_t yaw=read16(actor+0xfecu),pitch=loop?0x2000u:basic_entry()->entry==51u?0x889u:0x200u;
 float ay=yaw*(6.2831853071795864769f/65536.f),ap=pitch*(6.2831853071795864769f/65536.f);
 float speed=sub==30u||sub==31u?0.f:60.f;
 spawn_nef_shell00_ex(c,actor,sub,x,y,z,sinf(ay)*cosf(ap)*speed,-sinf(ap)*speed,cosf(ay)*cosf(ap)*speed,pitch,yaw,1.f,0.f);
}
static void start_basic(Cpu *c,uint32_t actor,uint32_t rec,uint16_t serial,uint8_t cat,uint8_t act){
 const NefBasicEntry *e=basic_entry();uint32_t epoch=g_nef.motion_epoch;
 guest_call_motion(c,RVA_SET_MOTION,actor,e->motion,4.f,0.f);
 if(epoch==g_nef.motion_epoch || read16(actor+0x4b4u)!=e->motion)return;
 bool raised=g_basic_selection&1u;move05_release(c,actor);
 if(!raised || g_move05.owner!=actor)move05_forget(c);
 g_move05.owner=actor;g_move05.channel=read32(actor+0xb624u);
 g_nef.move05_raised=raised;g_nef.move05_raise_step=0;
 g_nef.phase=raised?NEF_PHASE_AWAKENED:NEF_PHASE_NORMAL;
 g_nef.tail_crystal_attached=raised;g_nef.pending_phase2_trans=false;sync_nef_vis_mask(actor);
 memset(&g_act,0,sizeof(g_act));g_act.active=true;g_act.source_basic=true;g_act.kind=NEF_CUST_SOURCE_BASIC;
 g_act.actor=actor;g_act.serial=serial;g_act.cat=cat;g_act.act=act;g_act.owned_motion=e->motion;
 g_act.source_arc_channel=read32(actor+0xb624u);write8(rec+0x1a1u,1);
 basic_air(c,actor,e->air);disarm_nef_hitboxes(c,actor);set_nef_motion_speed(c,actor,1.f);
 memset(&g_basic,0,sizeof(g_basic));g_basic.yaw=read16(actor+0xfecu);g_basic.sound=1.f;
 if(e->group==16)basic_arm(c,actor,e->param?11:1,e->param?23:19);
 if(e->group==17)basic_arm(c,actor,e->param?12:2,e->param?24:20);
 if(e->group==18)basic_arm(c,actor,e->param?26:25,0);
 if(e->group==24)basic_arm(c,actor,6,0);
 if(e->group==26){
  basic_arm(c,actor,7,0);float dx=readf32(rec+0x1d0u)-readf32(rec+0x40u),dz=readf32(rec+0x1d8u)-readf32(rec+0x48u);
  g_basic.distance=fminf(1000.f,fmaxf(300.f,sqrtf(dx*dx+dz*dz)-520.f));g_basic.speed=g_basic.distance/20.f;
 }
 if(e->group==27)basic_arm(c,actor,8,0);
 if(e->group==28)basic_arm(c,actor,e->param?10:9,e->param?22:21);
 if(e->group==29){static const uint8_t counts[][2]={{1,1},{1,3},{1,1},{3,3},{1,1}};g_basic.loops1=counts[e->param&15][0];g_basic.loops2=counts[e->param&15][1];}
 if(host_log)host_log("[Nef][basic] accepted A%u Cat7:%u raised=%u motion=%04x\n",e->group,e->entry,raised,e->motion);
}
/* XR1007F12D8(mode4,out): retain the true wrapped step and the
 * blend gate. 1007F5DD0 uses unit dt; 1007F5CC8 additionally uses
 * motion speed. Ordinary overlap alone loses the final blend update. */
static float basic_turn_fraction(uint32_t actor,float lo,float hi){
 float cur=readf32(actor+0x500u),next=readf32(actor+0x4fcu);
 float length=readf32(actor+0x504u),loop=readf32(actor+0x508u);
 float dt=get_unit_dt(actor),speed=readf32(actor+0x50cu),blend=readf32(actor+0x4f4u);
 unsigned flags=read32(actor+0x13c0u);
 float step=next>=cur?next-cur:length-cur+next-loop;
 if(blend>0.f && blend-dt*speed>0.f && !(flags&1u))return 0.f;
 float end=next<length?next:(loop>0.f?loop+next-length:length);
 if(end<lo||end>hi+step)return 0.f;
 if(blend>0.f && !(flags&1u) && blend-dt<0.f)
  return dt!=0.f?(cur-(blend-dt)*speed)/dt:0.f;
 if(step==0.f)return 0.f;
 float ratio=cur<lo?1.f+(cur-lo)/step:1.f-fmaxf(0.f,cur+step-hi)/step;
 return fminf(1.f,fmaxf(0.f,ratio));
}
static void tick_basic_impl(Cpu *c,uint32_t actor){
 const NefBasicEntry *e=basic_entry();unsigned group=e->group,param=e->param;uint32_t rec=read32(actor+0x1428u);
 float dt=get_unit_dt(actor),f=readf32(actor+0x500u);
 if(g_act.stage==250u){
  if(g_nef.ctrl_mode==NEF_CTRL_NORMAL_AI)nef_hunt_air_continue(c,actor);
  return;
 }
 if(group==16||group==17||group==28){
  float lo=group==28?50.f:40.f,hi=group==28?80.f:60.f;
  float fraction=basic_turn_fraction(actor,lo,hi);
  int angle=group==28?(param?-0x4000:0x4000):group==16?0x2aaa:-0x2aaa;
  if(fraction>0.f)basic_yaw(actor,(uint16_t)(read16(actor+0xfecu)+(int32_t)((float)angle/(hi-lo)*dt*fraction)));
 }
 if(group==18){
  if(move05_cross(c,actor,75.f))basic_post(c,actor,param?2482u:2480u+g_nef.move05_raised);
  if(move05_cross(c,actor,78.f))basic_launch(c,actor,param?23u:26u+g_nef.move05_raised,false);
 }
 if(group==25){
  if(g_act.stage==0u){
   if(move05_cross(c,actor,44.f))g_act.flags|=1;
   if((g_act.flags&1) && basic_to(c,actor,NEF_BASIC_M50,0.f,0.f,1u)){
    for(unsigned i=0;i<3;i++)g_basic.sweep_rotation[i]=read32(rec+0x50u+4*i);
    g_basic.yaw=(uint16_t)g_basic.sweep_rotation[1];
   }
   return;
  }
  if(g_act.stage==1u){
   if(param<2u){
    if(param==1u){
     /* XR 1002DE82C..874 adds 5 degrees per update, independent of the
      * 1.1/1.2 motion rate. Gate on a fresh pose, integrate GU unit time. */
     if(f>g_basic.sweep_frame){
      g_basic.sweep_frame=f;
      g_basic.sweep_ticks+=dt;
     }
     float phase=g_basic.sweep_ticks*(5.f*6.2831854820251465f/360.f);
     float yaw=(float)g_basic.yaw+sinf(phase)*8192.f;
     /* XR FCVTZU truncates the absolute angle, saturating below zero.
      * GU AE1EC -> C27CC publishes the same record to the actor pose. */
     write32(rec+0x54u,(uint32_t)fmaxf(0.f,yaw));
    }
    float a=g_basic.yaw*(6.2831853071795864769f/65536.f);
    writef32(rec+0x40u,readf32(rec+0x40u)+sinf(a)*15.f*dt);writef32(rec+0x48u,readf32(rec+0x48u)+cosf(a)*15.f*dt);
   }else {
    /* XR1007F5CC8 rotates through one full revolution over motion50's
     * actual length. It never turns toward the hunter. */
    float hi=readf32(actor+0x504u);
    float fraction=basic_turn_fraction(actor,0.f,hi);
    if(hi>0.f&&fraction>0.f)basic_yaw(actor,(uint16_t)(read16(actor+0xfecu)+(int32_t)(65536.f/hi*dt*readf32(actor+0x50cu)*fraction)));
   }
   if(move05_cross(c,actor,28.f)){
    uint32_t channel=read32(actor+0xb624u);
    if(g_basic_beam.actor==actor)basic_stop_beam(c,channel);
    g_basic_beam.actor=actor;g_basic_beam.channel=channel;
    g_basic_beam.epoch=g_nef.motion_epoch;
    /* All three XR A25 entries post the same em120 burst. Add the
     * sustained em106_907 layer on that ray, never on the recovery pose. */
    g_basic_beam.handle=basic_mouth_fx(basic_post(c,actor,2483u));
    float from[3],to[3],pos[3],deg[3];
    if(basic_beam_ray(actor,from,to) && basic_stream_pose(from,to,pos,deg))
     g_basic_beam.stream=basic_mouth_fx(basic_post_world(c,actor,2503u,pos,deg,NULL));
    if(host_log)host_log("[Nef][A25] Cat7:%u raised=%u breath PEL2483 handle=%08x PEL2503 stream=%08x\n",
       e->entry,g_nef.move05_raised,g_basic_beam.handle,g_basic_beam.stream);
    basic_launch(c,actor,30u,false);
   }
   if(move05_frame_test(c,actor,28.f,0x0b0a48u)){
    if(g_basic.sound>0.f)g_basic.sound=fmaxf(0.f,g_basic.sound-dt);
    else {move07_play_root_se(c,actor,61u);g_basic.sound=10.f;}
   }
   if(basic_end(c,actor)){
    /* XR DEBF4..DEC34 restores the whole action rotation before motion 40. */
    for(unsigned i=0;i<3;i++)write32(rec+0x50u+4*i,g_basic.sweep_rotation[i]);
    basic_to(c,actor,NEF_BASIC_M40,4.f,0.f,2u);
   }
   return;
  }
  if(basic_end(c,actor))basic_idle(c,actor,false);return;
 }
 if(group==26){
  if(g_act.stage==0u){
   float a=g_basic.yaw*(6.2831853071795864769f/65536.f);
   writef32(rec+0x40u,readf32(rec+0x40u)+sinf(a)*g_basic.speed*dt*.5f);
   writef32(rec+0x48u,readf32(rec+0x48u)+cosf(a)*g_basic.speed*dt*.5f);g_basic.distance-=g_basic.speed;
   if(move05_cross(c,actor,40.f))g_act.stage=1u;
  }else if(g_act.stage==1u){
   if(move05_cross(c,actor,54.f)){
    float a=read16(actor+0xfecu)*(6.2831853071795864769f/65536.f);
    spawn_nef_shell00(c,actor,31u,readf32(actor+0x40u)+sinf(a)*450.f,basic_burst_ground(actor),readf32(actor+0x48u)+cosf(a)*450.f,0,0,0,1.f,0);
   }
   if(param){
    if(move05_cross(c,actor,90.f))g_act.flags|=1u;
    if((g_act.flags&1u) && basic_to(c,actor,NEF_BASIC_M80,0.f,0.f,2u))writef32(rec+460u,0.f);
   }
   else if(basic_end(c,actor))basic_idle(c,actor,false);
  }else if(g_act.stage==2u){
   if(basic_end(c,actor) && basic_to(c,actor,NEF_BASIC_M17,0.f,40.f,3u)){
    basic_air(c,actor,0u);guest_call4(c,RVA_CAM_SHAKE_JOINT,actor,15u,7u,0u);
   }
  }else {
   if(move05_cross(c,actor,146.f))g_act.flags|=1u;
   if(g_act.flags&1u)end_nef_custom_action(c,actor);
  }
  return;
 }
 if(group==29){
  if(g_act.stage==0u){
   if(!(g_act.flags&1u) && move05_cross(c,actor,40.f)){if(g_basic.loops1)g_basic.loops1--;if(!g_basic.loops1)g_act.flags|=1u;}
   if(g_act.flags&1u)basic_to(c,actor,NEF_BASIC_M51,4.f,0.f,1u);
  }else if(g_act.stage==1u){
   if(move05_cross(c,actor,20.f)){
    unsigned idx=param&15u;basic_post(c,actor,idx==2u?2492u:2490u+g_nef.move05_raised);
    /* Original byte jump table 101142512: 38 48 00 48 38. */
    basic_launch(c,actor,idx==2u?25u:idx==1u||idx==3u?24u:28u+g_nef.move05_raised,true);
   }
   if(!(g_act.flags&1u) && move05_cross(c,actor,46.f)){if(g_basic.loops2)g_basic.loops2--;if(!g_basic.loops2)g_act.flags|=1u;}
   if(g_act.flags&1u)basic_to(c,actor,NEF_BASIC_M45,4.f,0.f,2u);
  }else if(basic_end(c,actor))basic_idle(c,actor,(param&16u)!=0);
  return;
 }
 if(basic_end(c,actor)){
  if(g_nef.ctrl_mode==NEF_CTRL_NORMAL_AI && g_act.hunt_macro==57 && e->entry==51){
   g_a14_raised_selection=g_nef.move05_raised;
   start_a14(c,actor,rec,g_act.serial,g_act.cat,g_act.act);
   if(g_act.source_a14)return;
  }
  /* Macro 58 samples direction again after Cat7:51. An interruption
   * never enters this completion path. Fall through on native refusal. */
  if(g_nef.ctrl_mode==NEF_CTRL_NORMAL_AI && g_act.hunt_macro==58 && e->entry==51){
   g_a03_selection=(nef_hunt_yaw(rec)<=0x8000u?0u:2u)+(g_nef.phase==NEF_PHASE_AWAKENED);
   start_a03(c,actor,rec,g_act.serial,g_act.cat,g_act.act);
   if(g_act.source_a03){g_act.hunt_macro=58;return;}
  }
  if(group==24||group==27||group==28)basic_idle(c,actor,false);else nef_hunt_recover(c,actor);
 }
}
static void tick_basic(Cpu *c,uint32_t actor){
 unsigned group=basic_entry()->group;
 tick_basic_impl(c,actor);
 /* XR DF3E8..DF3F4 applies the height floor AFTER the handler, including
  * the frame which hands mode3 back to absolute mode1 idle. */
 if(g_act.active && (group==29u||g_act.stage==250u))basic_height_floor(actor);
}

/* A separate event stream avoids the previous 64-bit capacity limit. */
static struct {uint32_t actor,channel,epoch;uint16_t motion,serial;float frame;
 bool consumed[NEF_BASIC_FX_COUNT];
 struct {uint32_t h;float ttl;uint16_t mot;} timed[NEF_BASIC_FX_COUNT];} g_basic_fx;
static void basic_fx_life(Cpu *c,uint32_t actor,float dt){
 if(g_basic_beam.actor==actor){
  uint32_t channel=read32(actor+0xb624u);
  if(channel!=g_basic_beam.channel || read16(actor+0x4b4u)!=NEF_BASIC_M50 ||
     g_nef.motion_epoch!=g_basic_beam.epoch || !g_act.active || !g_act.source_basic)
   basic_stop_beam(c,channel);
  else if(dt>0.f && host_log && g_basic_beam.born!=0x3fu && a05_live(g_basic_beam.handle,2483u,channel)){
   uint32_t draw=read32(g_basic_beam.handle+0x150u);
   if(draw && read32(draw)==MAIN+0x17317dcu && read32(draw+0x1f0u)){
    /* 609BDC68 links the selected generators. 60A94C10 walks real
     * particles at generator+176. Record only first births per source unit. */
    uint32_t born=g_basic_beam.born;
    uint32_t gen=read32(draw+0x1f0u);
    for(unsigned i=0;gen && i<14u;i++,gen=read32(gen+12u)){
     unsigned unit=read16(gen+30u);
     if(unit<6 && read32(gen+176u))born|=1u<<unit;
    }
    if(born!=g_basic_beam.born){
     host_log("[Nef][A25] 907 live particles units=%02x at motion frame %.1f\n",born,readf32(actor+0x500u));
     g_basic_beam.born=born;
    }
    if(!g_basic_beam.logged_draw){
     g_basic_beam.logged_draw=true;
     host_log("[Nef][A25] 907 generators created select=%08x surface=%08x pos=(%.1f,%.1f,%.1f)\n",
         read32(draw+0x1c8u),read32(draw+0x1ccu),
         readf32(draw+0x40u),readf32(draw+0x44u),readf32(draw+0x48u));
    }
   }
  }
 }
 if(g_basic_fx.actor!=actor)return;
 uint32_t channel=read32(actor+0xb624u);
 if(channel!=g_basic_fx.channel){memset(&g_basic_fx,0,sizeof(g_basic_fx));return;}
 for(unsigned i=0;i<NEF_BASIC_FX_COUNT;i++){
  uint32_t h=g_basic_fx.timed[i].h;if(!h)continue;
  if(!a05_live(h,kBasicFx[i].pel,channel)){g_basic_fx.timed[i].h=0;continue;}
  bool stop=(kBasicFx[i].attr&2u) && read16(actor+0x4b4u)!=g_basic_fx.timed[i].mot;
  if(g_basic_fx.timed[i].ttl>0.f){g_basic_fx.timed[i].ttl-=dt;if(g_basic_fx.timed[i].ttl<=0.f)stop=true;}
  if(stop)a05_stop(c,&g_basic_fx.timed[i].h,kBasicFx[i].pel,channel);
 }
}
static uint32_t basic_post_motion_fx(Cpu *c,uint32_t actor,const NefBasicFx *e){
 if(!(e->attr&0x10u))return basic_post(c,actor,e->pel);
 uint32_t rec=read32(actor+0x1428u);
 float pos[3]={readf32(actor+0x40u),readf32(rec+0x5b4u),readf32(actor+0x48u)};
 float unused_y;
 if(e->joint>=0 && !get_nef_joint_world_pos(actor,(uint8_t)e->joint,&pos[0],&unused_y,&pos[2]))return 0;
 const float yaw=read16(actor+0xfecu)*(6.2831853071795864769f/65536.f);
 const float sin_yaw=sinf(yaw),cos_yaw=cosf(yaw);
 pos[0]+=cos_yaw*e->x+sin_yaw*e->z;
 pos[2]+=cos_yaw*e->z-sin_yaw*e->x;
 uint32_t req=actor+0xb640u;
 init_world_effect_req(c,actor,req,pos[0],pos[1],pos[2]);
 write32(req+8u,3u);
 write32(req+0x14u,read32(req+0x14u)|2u);
 writef32(req+0x34u,yaw*57.29577951308232f+e->yaw);
 return guest_call4(c,RVA_POST_PEL_EFFECT,actor,2,e->pel,req);
}
static void basic_motion_fx(Cpu *c,uint32_t actor){
 if(g_in_guest_call)return;
 basic_fx_life(c,actor,0.f);
 uint16_t mot=read16(actor+0x4b4u);float f=readf32(actor+0x500u);
 if(g_act.active){
  if((!g_act.source_basic && g_act.kind!=NEF_CUST_ROUTE && g_act.kind!=NEF_CUST_CRYSTAL_LOSS)||g_act.actor!=actor||
     g_act.serial!=read16(actor+0x73e8u))return;
 }else if((mot>>8)==2u || actor!=g_nef.actor)return;
 uint16_t serial=read16(actor+0x73e8u);
 bool changed=g_basic_fx.actor!=actor||g_basic_fx.serial!=serial||g_basic_fx.epoch!=g_nef.motion_epoch||g_basic_fx.motion!=mot;
 bool loop=!changed && f<g_basic_fx.frame;
 if(changed||loop){
  memset(g_basic_fx.consumed,0,sizeof(g_basic_fx.consumed));
  float start=loop?f:(g_act.active?g_nef.motion_start:0.f);
  for(unsigned i=0;i<NEF_BASIC_FX_COUNT;i++)if(kBasicFx[i].motion==mot && kBasicFx[i].frame<start)g_basic_fx.consumed[i]=true;
  g_basic_fx.actor=actor;g_basic_fx.serial=serial;g_basic_fx.epoch=g_nef.motion_epoch;g_basic_fx.motion=mot;
 }
 g_basic_fx.frame=f;
 uint32_t channel=read32(actor+0xb624u);if(channel<0x10000u)return;g_basic_fx.channel=channel;
 /* Sample only when a terrain-dependent event is actually due, once for
  * all simultaneous alternatives. Use the same families as the live beam. */
 unsigned land=0;
 for(unsigned i=0;i<NEF_BASIC_FX_COUNT;i++){
  const NefBasicFx *e=&kBasicFx[i];if(e->motion!=mot||e->frame>f||g_basic_fx.consumed[i])continue;
  g_basic_fx.consumed[i]=true;
  if(e->land!=0xffffu){
   if(!land){
    uint32_t rec=read32(actor+0x1428u);unsigned surface=0;
    nef_floor_contact(c,actor,readf32(rec+0x40u),readf32(rec+0x44u),readf32(rec+0x48u),NULL,&surface);
    land=(surface&0x406u)?0x406u:(surface&0x2080u)?0x2080u:0x1220u;
   }
   if(!(e->land&land))continue;
  }
  a05_stop(c,&g_basic_fx.timed[i].h,e->pel,channel);
  uint32_t h=basic_post_motion_fx(c,actor,e);
  if(h<0x10000u)continue;
  if(read32(h)==MAIN+0x1731578u)write32(h+404u,0);
  for(unsigned k=0;k<NEF_BASIC_FX_COUNT;k++)if(g_basic_fx.timed[k].h==h)g_basic_fx.timed[k].h=0;
  if(e->life>0.f||(e->attr&2u)){g_basic_fx.timed[i].h=h;g_basic_fx.timed[i].ttl=e->life;g_basic_fx.timed[i].mot=mot;}
 }
}
