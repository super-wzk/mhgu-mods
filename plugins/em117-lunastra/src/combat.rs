use alloc::vec::Vec;
use super::{AttackChannel,Angle,Bearing,Ctx,Request,with_state,port::*,data};
use mhgu_sdk::{monster::world::{WorldAttack,WorldShellAttack,WorldCapsuleSweep},particle::{self,Anchor}};


pub fn clear(ctx:&mut Ctx){
 let (hits,beam,powder)=with_state(ctx,|s|{
  s.waves.clear();s.spin_fx=None;
  (core::mem::take(&mut s.hits),s.breath.take(),core::mem::take(&mut s.powder))
 });
 drop(powder);
 for id in hits{ctx.cancel_world_attack(id);}
 if let Some(b)=beam{ctx.cancel_world_attack(b.id);}
 ctx.close_attacks();
}
fn fx(ctx:&Ctx,route:usize,p:[f32;3]){
 if ctx.in_active_area(){unsafe{EFFECTS.emit(route,Anchor::World(p,ctx.yaw()))};}
}
// 81C35EC2 at sample 36. Both visual objects are independent of the damage wave.
fn ignition(ctx:&Ctx){
 let Some(m)=ctx.character().joint_transform(JOINT_39 as u16) else{return};
 let p=particle::transform_offset(&m,[0.,-25.,60.]);
 for route in IGNITION{fx(ctx,route,p);}
 let i=unsafe{particle::random_u32()} as usize%3;
 fx(ctx,DETONATE[i],p);
 fx(ctx,DETONATE[3],p);
}
fn ground_dust(ctx:&Ctx,joint:u16,index:usize){
 let Some(mut p)=ctx.character().joint_position(joint) else{return};
 p[1]=ctx.character().floor_at([p[0],p[1]+500.,p[2]]).unwrap_or_else(||ctx.ground_height());
 for &route in &GROUND[index]{
  unsafe{EFFECTS.emit(route,Anchor::ScaledWorld{position:p,angles:[0,ctx.yaw(),0],scale:ctx.character().scale()[0]});}
 }
}
fn world(ctx:&mut Ctx,row:u16,position:[f32;3],delay:f32,elapsed:f32){
 if let Some(id)=ctx.spawn_world_attack(&WorldAttack{row,position,yaw:ctx.yaw(),scale:1.,delay,elapsed,damage_flags:0}){
  with_state(ctx,|s|s.hits.push(id));
 }
}
// Class 39. +148 starts at -7 on the first object, 0 on each child.
// A child is created on the first count >3. Only the second wave has HDE.
pub struct Wave{base:[f32;3],yaw:Angle,seed:u16,mode:u8,damage:bool,next:u16,age:f32,bursts:Vec<super::powder::Burst>}
impl Wave{
 fn point(&self)->[f32;3]{
  let (r,k,order)=match self.mode{
   5=>(800.,400.,false),7=>(800.,300.,true),26=>(1800.,200.,true),_=>(400.,200.,false)
  };
  let i=self.next;
  let step=if order{[0,4,1,5,7,3,6,2][i as usize]}else{i as i32};
  let (sin,cos)=self.yaw.offset(step*8192).sin_cos();
  let u=self.seed.wrapping_mul(i);
  let f=f32::from_bits(0x3783126f)*k;
  [self.base[0]+r*sin-f32::from((u&255)<<8)*f,self.base[1],self.base[2]+r*cos-f32::from((u&0x3fff)<<2)*f]
 }
 fn tick(&mut self,ctx:&mut Ctx)->bool{
  while self.next<8 {
   let birth=if self.next==0{0.}else{14.+8.*self.next as f32};
   if self.age<birth{break}
   let p=self.point();
   if self.damage{
    let delay=if self.next==0{14.}else{0.};
    world(ctx,ATTACK_DUST.0,p,delay,self.age-birth);
    self.bursts.push(super::powder::Burst::new(p,birth+delay));
   }else{
    let layers=super::powder::site(self.mode,p);
    with_state(ctx,|s|s.powder.sites.extend(layers.into_iter().flatten()));
   }
   self.next+=1;
  }
  self.bursts.retain_mut(|b|b.advance(ctx,self.age));
  self.next<8 || !self.bursts.is_empty()
 }
}
// Shen Test-008 MWS1: one retained GU contact. The two endpoints are
// simultaneous FZ joint-space +68 and history node 7, never a swept center.
pub struct Breath{id:u32,spin:bool,pitch:u16,n:u16,clock:f32,nodes:[[f32;3];8],dir:[f32;3],
 jet:[Option<super::powder::Effect>;8],roll:[u16;8]}
impl Breath{
 fn open(ctx:&Ctx,c:u16,elapsed:f32)->Option<Self>{
  let spin=c==91;
  // Same HTS getter as spawn_contact. Use the single class 33 group generated for this profile.
  let getter:unsafe extern "C" fn(u32,u32)->u32=unsafe{core::mem::transmute(forge::mem::text_addr()+0x7105c)};
  let hts=unsafe{getter(ctx.actor_address(),u32::from(ATTACK_BREATH.0))};
  let mut row=[0;56];
  row[..32].copy_from_slice(&BREATH_HDE);
  row[11]=if spin{50}else{30};
  row[25]=0;
  let attack=WorldShellAttack{row,hts,group:BREATH_HDE[25],targets:31,monster_reaction:255};
  let id=unsafe{ctx.spawn_world_shell_attack(&attack)}?;
  Some(Self{id,spin,pitch:match c{91=>5643,50=>8192,_=>0},n:0,clock:elapsed,nodes:[[0.;3];8],dir:[0.;3],
   jet:Default::default(),roll:core::array::from_fn(|_|unsafe{particle::random_u32() as u16})})
 }
 fn update(&mut self,ctx:&Ctx)->bool{
  let Some(m)=ctx.character().joint_transform(JOINT_37 as u16) else{return true};
  let mouth=[m[12],m[13],m[14]];
  let (sin,cos)=Bearing::between_xz((0.,0.),(m[8],m[10])).yaw.sin_cos();
  let mult=if self.spin{2.}else{1.};
  while self.n==0 || self.clock>=2.{
   if self.n!=0{self.clock-=2.;}
   if self.n>=300{return false}
   if self.spin && self.n>0{self.pitch=(self.pitch+182).min(12743);}
   let (down,h)=Angle::from_units(self.pitch).sin_cos();
   let d=[h*sin,-down,h*cos];
   let t=self.n.min(15) as f32/15.;
   for j in (2..8).rev(){
    self.nodes[j]=core::array::from_fn(|k|self.nodes[j-1][k]+self.dir[k]*100.*t*mult);
   }
   self.nodes[0]=mouth;
   self.nodes[1]=core::array::from_fn(|k|mouth[k]+d[k]*300.*(0.2+0.8*t)*mult);
   if self.n==0{let p=self.nodes[1];self.nodes[2..].fill(p);}
   self.dir=d;
   if self.n!=0{self.roll[0]=self.roll[0].wrapping_add(182);}
   self.n+=1;
  }
  // 81E4468C: aim the nozzle along the jet, billboard the seven flame
  // bodies. Move retained units once per GU update, even on a long frame.
  if ctx.in_active_area(){
   let yaw=Bearing::between_xz((0.,0.),(self.dir[0],self.dir[2])).yaw.units();
   for (i,unit) in self.jet.iter_mut().enumerate(){
    let angles=if i==0{[self.pitch,yaw.wrapping_add(0x4000),self.roll[i]]}else{[0,0,self.roll[i]]};
    let pos=self.nodes[i];
    if let Some(fx)=unit{fx.move_to(pos,angles);}
    else{*unit=super::powder::Effect::new(BREATH_JET[self.spin as usize][i],Anchor::RotatedWorld(pos,angles));}
   }
  }else{self.jet=Default::default();}

  let z=if self.spin{550.}else{150.};
  let end=core::array::from_fn(|k|mouth[k]+m[8+k]*z);
  ctx.sweep_world_attack(self.id,&WorldCapsuleSweep{
   previous:self.nodes[7],current:end,radius:if self.spin{250.}else{100.},
   duration:2.,power:u16::from_le_bytes([BREATH_HDE[4],BREATH_HDE[5]]),amount:0,status_flags:0
  })
 }
}
pub fn advance_residue(ctx:&mut Ctx,dt:f32){
 let active=ctx.in_active_area();
 with_state(ctx,|s|s.residue.retain_mut(|p|active && p.advance(dt)));
}
fn fade(ctx:&mut Ctx,b:Breath){
 ctx.cancel_world_attack(b.id);
 if ctx.in_active_area(){
  with_state(ctx,|s|s.residue.push(super::powder::Residue::new(b.nodes)));
 }
}
pub fn end_breath(ctx:&mut Ctx){
 if let Some(b)=with_state(ctx,|s|s.breath.take()){fade(ctx,b);}
}
fn spin(ctx:&mut Ctx,prev:f32,t:f32,dt:f32,speed:f32){
 // 81E9C16C follows joint 37, advancing +152 by two on each source tick.
 let crossed=|stamp:f32|prev<=stamp && stamp<t;
 if t>30. && prev<108.{
  let pulse=with_state(ctx,|s|{
   let start=crossed(30.);
   if start{s.turn=0.;}
   let samples=(t.min(108.)-prev.max(30.)).max(0.);
   s.turn+=if t>prev{samples/speed}else{dt};
   let emit=s.turn>=4.;s.turn%=4.;start||emit
  });
  if pulse && let Some(m)=ctx.character().joint_transform(JOINT_37 as u16){
   let yaw=Bearing::between_xz((0.,0.),(m[8],m[10])).yaw;
   unsafe{EFFECTS.emit(FX_310_0,Anchor::RotatedWorld([m[12],m[13],m[14]],[0x27d2,yaw.units(),0]));}
  }
 }
 if crossed(46.) && t<120.{
  let mut p=ctx.simulation_position();
  p[1]=ctx.character().floor_at([p[0],p[1]+500.,p[2]]).unwrap_or_else(||ctx.ground_height());
  let fx=super::powder::Effect::new(FX_310_2,Anchor::World(p,ctx.yaw()));
  with_state(ctx,|s|s.spin_fx=fx);
 }
 if crossed(120.){with_state(ctx,|s|s.spin_fx=None);}
}
pub fn tick(ctx:&mut Ctx,req:Request,c:u16,prev:f32,t:f32,dt:f32,speed:f32){
 let cross=|x:f32|prev<=x && t>x;
 let late=|x:f32|(t-x)/speed;
 let glow=with_state(ctx,|s|{
  s.glow+=dt;
  let emit=s.glow>=16.;s.glow%=16.;emit&&s.active
 });
 if !ctx.in_active_area(){return}
 // 81C410A4 -> class 91:152 -> 81EA330E selects 310:7.
 // 81E9CA84 / 81E9D582 refreshes joint 1 throughout the effect.
 if glow && !matches!(c,32|46|47|50|65|68|69|90|91)
     && let Some(parent)=ctx.character().particle_parent(){
  unsafe{EFFECTS.emit(FX_310_7,Anchor::Joint{parent,joint:JOINT_1,offset:None});}
 }
 // PAC type 2, flags 0x21. Use the same oriented world anchor as em110.
 for row in motion_effects(c){
  if !cross(f32::from(row.frame)){continue}
  let Some(m)=ctx.character().joint_transform(row.joint) else{continue};
  let pos=particle::transform_offset(&m,row.offset);
  let dir=Bearing::between_xz((0.,0.),(m[8],m[10]));
  let pitch=Bearing::between_xz((0.,0.),(-m[9],dir.distance)).yaw;
  unsafe{EFFECTS.emit(row.route,Anchor::RotatedWorld(pos,[pitch.units(),dir.yaw.units(),0]));}
 }
 if matches!(c,59|60){
  let mut warning=with_state(ctx,|s|core::mem::take(&mut s.powder));
  if c==59 && cross(56.) {
   if let Some(p)=ctx.character().joint_position(JOINT_1 as u16){
    warning.begin(req.1,p,late(56.));
   }
  }else{warning.advance(dt,c==59 || t<40.,Some(ctx));}
  with_state(ctx,|s|s.powder=warning);
 }
 for &(stamp,row) in data::hits(c){
  if !cross(stamp as f32){continue}
  let elapsed=late(stamp as f32);
  if c==21||c==41{
   ctx.open_attack_channel_scene_clock(AttackChannel::Primary,row,0,elapsed);
  }else if let Some(id)=ctx.spawn_attached_attack_with_handle(row,elapsed){with_state(ctx,|s|s.hits.push(id));}
 }
 if c==91{spin(ctx,prev,t,dt,speed);}
 if c==32 && cross(186.) && with_state(ctx,|s|s.active){
  // 81C46DBC -> type 7 row 4. HDE holds the original 16/10 durations.
  world(ctx,ATTACK_ARMOR.0,ctx.simulation_position(),0.,late(186.)+2.);
 }
 match c{
  21..=23=>ctx.extend_attack_channel(AttackChannel::Primary,98.),
  41=>ctx.extend_attack_channel(AttackChannel::Primary,198.),
  33 if with_state(ctx,|s|s.time>=64.)=>ctx.close_attack_channel(AttackChannel::Primary),
  43=>{
   if cross(124.){ground_dust(ctx,JOINT_18 as u16,0);}
   if cross(162.){ground_dust(ctx,JOINT_18 as u16,1);}
  }
  26 if cross(30.)=>ground_dust(ctx,JOINT_1 as u16,2),
  60=>{
   if cross(36.){ignition(ctx);}
   let mut waves=with_state(ctx,|s|core::mem::take(&mut s.waves));
   for wave in &mut waves{wave.age+=dt;}
   // One request seed for both waves. Resample only the authored joint and yaw.
   for stamp in [2.,36.]{
    if cross(stamp) && let Some(base)=ctx.character().joint_position(JOINT_1 as u16){
     waves.push(Wave{base,yaw:Angle::from_units(ctx.yaw()),seed:with_state(ctx,|s|s.seed),mode:req.1,damage:stamp==36.,next:0,age:late(stamp),bursts:Vec::new()});
    }
   }
   waves.retain_mut(|w|w.tick(ctx));with_state(ctx,|s|s.waves=waves);
  }
  91 if cross(120.)=>{
   let mut p=ctx.simulation_position();p[1]=ctx.character().floor_at([p[0],p[1]+500.,p[2]]).unwrap_or_else(||ctx.ground_height());
   fx(ctx,FX_310_3,p);
   // HDE has the raw 6-tick delay. Zero blend at 91 takes off one source tick.
   world(ctx,ATTACK_LAND.0,p,0.,late(120.)+2.);
  }
  _=>()
 }
 if matches!(c,47|50|91){
  let stamp=if c==47{104.}else{24.};
  let mut beam=with_state(ctx,|s|s.breath.take());
  if let Some(b)=beam.as_mut(){b.clock+=dt;}
  else if cross(stamp){beam=Breath::open(ctx,c,late(stamp));}
  if let Some(mut b)=beam{
   if (c==91&&t>=108.)||!b.update(ctx){fade(ctx,b);}
   else{with_state(ctx,|s|s.breath=Some(b));}
  }
 }
}


