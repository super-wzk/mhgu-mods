//! CEnemy140 base callbacks. 0x81E05112 -> 0x81E0BEAE -> 0x81EC6FD4.
//! World services and release tracking reuse the SDK from the Fortress build.
use super::{port::*,particle::Effect,Anchor,Angle,MonsterContext};
use mhgu_sdk::{geometry::{Bearing,world_offset},monster::world::{WorldAttack,WorldShellAttack,WorldCapsuleSweep}};
use alloc::vec::Vec;
use mhfz_sdk::effects::ChildClock;
// 81F4B76E -> 81F4B6BA -> 81F482A4. Short definitions inherit the
// object (+272/+292); 81F4DD32 stops them when that owner is gone.
// Wide particles do not inherit translation on em140 (81F4F50E).
struct Follower { fx:Effect, offset:Pos, left:f32 }
struct Children {
    route:usize, clock:ChildClock, life:f32, age:f32, at:Pos, fresh:bool, followers:Vec<Follower>
}
impl Children {
    fn new(route:usize,at:Pos,life:f32)->Self{
        Self{route,clock:ChildClock::default(),life,age:0.,at,fresh:true,followers:Vec::new()}
    }
    fn step(&mut self,dt:f32,yaw:u16,at:Pos){
        self.step_oriented(dt,[0,yaw,0],at);
    }
    fn step_oriented(&mut self,dt:f32,angles:[u16;3],at:Pos){
        let yaw=angles[1];
        let previous=self.at;
        self.at=at;
        self.followers.retain_mut(|f|{
            f.left-=dt;
            if f.left<=0. || !f.fx.alive(){return false;}
            f.fx.move_to(core::array::from_fn(|i|at[i]+f.offset[i]),[0,yaw,0]);
            true
        });
        // All reachable controllers have one periodic track. The SDK
        // clocks consume local bank frames in twos, independent of animation.
        let tracks=child_tracks(self.route);
        let Some(t)=tracks.first() else{return;};
        let delay=t.delay as f32;
        let interval=t.interval as f32;
        let mut birth=if self.age<delay || self.fresh {delay} else {
            delay+(((self.age-delay)/interval) as u32+1) as f32*interval
        };
        self.fresh=false;
        self.age+=dt;
        let now=self.age;
        self.clock.advance(dt,tracks,self.life,|key|{
            let ago=(now-birth).max(0.);
            birth+=interval;
            let at_birth=if dt>0. {core::array::from_fn(|i|at[i]+(previous[i]-at[i])*ago/dt)}else{at};
            let point=key.world_position(at_birth);
            let anchor=Anchor::World(key.world_position(at),yaw);
            // delay + life maxima in 140m50 and the emitted EFL layers.
            // Detached wide particles use their sampled birth position.
            let (fx,left)=match key.route {
                FX_1171_8=>{
                    if ago<24. {unsafe{ORBIT_SPLIT.emit(1,Anchor::World(point,yaw));}}
                    if ago>=26. {return;}
                    (Effect::from_bank(&ORBIT_SPLIT,0,anchor),26.-ago)
                },
                FX_1171_22 if ago<28. =>(Effect::new(key.route,anchor),28.-ago),
                FX_1171_24 if ago<16. =>(Effect::new(key.route,anchor),16.-ago),
                FX_1170_36 if ago<22. =>(Effect::new(key.route,anchor),22.-ago),
                FX_1170_33=>{
                    // 81F482A4 samples the owner's +304 callback +8 (81E0651A)
                    // on emission. 81F4F50E then advances the wide particle independently.
                    if ago<12. {unsafe{EFFECTS.emit(key.route,Anchor::RotatedWorld(point,angles));}}
                    return;
                }
                FX_1170_7 | FX_1170_35=>{
                    if ago < (if key.route==FX_1170_7 {24.}else{30.}) {effect(key.route,point,yaw);}
                    return;
                }
                _=>return,
            };
            if let Some(fx)=fx {self.followers.push(Follower{fx,left,offset:key.offset});}
        });
    }
}
include!("points.rs");
type Hit=(u16,u32);
type Pos=[f32;3];
// 81E053B2: the fourth integer argument is a lifetime in Frontier ticks.
// The SDK's independent attached service re-expands all live bone shapes.
const BODY:&[(u16,u16,Hit)]=&[
 (134,330,ATTACK_R15_67),(155,2,ATTACK_R15_28),
 (135,116,ATTACK_R28_9),
 (136,90,ATTACK_R6_6),(136,90,ATTACK_R26_6),(136,90,ATTACK_R27_6),
 (157,34,ATTACK_R6_6),(157,34,ATTACK_R26_6),(157,34,ATTACK_R27_6),
 (158,72,ATTACK_R6_6),(158,72,ATTACK_R26_6),(158,72,ATTACK_R27_6),
 (138,144,ATTACK_R19_20),(138,144,ATTACK_R37_20),
 (138,212,ATTACK_R20_20),(138,212,ATTACK_R37_20),
 (21,0,ATTACK_R15_132),(153,110,ATTACK_R28_30),(153,190,ATTACK_R15_30),
 (140,156,ATTACK_R29_20),(140,258,ATTACK_R29_16),
 (139,156,ATTACK_R29_20),(139,258,ATTACK_R29_16),
 (141,174,ATTACK_R15_20),(149,36,ATTACK_R37_20),
 (150,140,ATTACK_R15_4),(156,108,ATTACK_R15_4),(156,252,ATTACK_R28_11),
 (151,162,ATTACK_R22_37),(151,162,ATTACK_R37_37),
];
fn joint(ctx:&MonsterContext<'_>,j:u16)->Option<Pos>{
 ctx.character().joint_transform(j).map(|m|[m[12],m[13],m[14]])
}
fn ground(ctx:&MonsterContext<'_>,mut p:Pos)->Pos{
 p[1]=ctx.character().floor_at(p).unwrap_or_else(||ctx.simulation_position()[1]);p
}
// 81E05DA6, 81E074A2, 81E0994E. Radius 1200, signed degrees per source step.
fn orbit(ctx:&MonsterContext<'_>,origin:Pos,yaw:u16,age:f32)->Pos{
 let delta=EMD[148].floats[0].to_radians()*(age*0.5);
 let mut p=world_offset(ctx.simulation_position(),Angle::from_radians(Angle::from_units(yaw).radians()+delta),[0.,0.,1200.]);
 p[1]=origin[1];p
}
fn forward(ctx:&MonsterContext<'_>,z:f32)->Pos{
 world_offset(ctx.simulation_position(),Angle::from_units(ctx.yaw()),[0.,0.,z])
}
fn effect(route:usize,p:Pos,yaw:u16) {unsafe{EFFECTS.emit(route,Anchor::World(p,yaw));}}
// 1170:1 and 1170:37 both render m0/m1. GU 32A45C only updates
// generator coordinates. Use the live actor root (-1), not a motion bone
// or a world emitter. GU 31D92C resolves this parent on each update.
// Preserve EFL-local mesh offsets; 81E06478 supplies only forward 200.
const ROLL_FORWARD:f32=200.;
fn roll_layer(ctx:&MonsterContext<'_>,route:usize)->Option<Effect>{
 let parent=ctx.character().particle_parent()?;
 Effect::new(route,Anchor::JointPose{parent,joint:-1,offset:Some([0.,0.,ROLL_FORWARD])})
}
// 82B1D69C clip table -> 81E05462. Source ticks (2 GU frames), not motion keys.
// (clip, key, route, joint, interval, emission window, joint-local offset).
const R1:&[(u16,u16,usize,i16,u16,u16,Pos)]=&[
 (134,330,FX_1171_10,49,10,25,[0.,0.,0.]), // 81B08C74
 (134,330,FX_1171_15,53,10,15,[0.,0.,0.]), // 81B08CA2
 (134,140,FX_1170_12,53,15,70,[0.,100.,100.]), // 81B08CE2
 (155,156,FX_1170_10,53,5,40,[0.,0.,0.]), // 81B08EDC
 (155,136,FX_1170_15,53,20,60,[0.,0.,0.]), // 81B08F1C
 (135,30,FX_1170_4,53,5,20,[0.,0.,0.]), // 81B08FB6
 (135,30,FX_1170_5,53,5,30,[0.,-50.,150.]), // 81B08FD2
 (158,126,FX_1170_15,53,20,100,[0.,0.,0.]), // 81B09464
 (158,166,FX_1170_10,53,5,50,[0.,0.,0.]), // 81B094A4
 (138,10,FX_1170_12,40,15,45,[130.,-30.,-100.]), // 81B0974E
 (138,10,FX_1170_12,45,15,45,[-130.,-30.,-100.]), // 81B09788
 (139,50,FX_1170_12,46,15,30,[0.,0.,0.]), // 81B09C52
 (139,410,FX_1170_10,46,5,20,[0.,0.,0.]), // 81B09C92
 (139,390,FX_1170_15,46,20,40,[0.,0.,0.]), // 81B09CD2
 (140,50,FX_1170_12,41,15,30,[0.,0.,0.]), // 81B09FE6
 (140,410,FX_1170_10,41,5,20,[0.,0.,0.]), // 81B0A026
 (140,390,FX_1170_15,41,20,40,[0.,0.,0.]), // 81B0A066
 (141,30,FX_1170_12,45,15,30,[-130.,-30.,-100.]), // 81B0A272
 (141,30,FX_1170_12,40,15,30,[130.,-30.,-100.]), // 81B0A2AC
 (141,390,FX_1170_10,46,5,40,[0.,0.,0.]), // 81B0A2EC
 (141,390,FX_1170_10,41,5,40,[0.,0.,0.]), // 81B0A32C
 (141,370,FX_1170_15,46,20,60,[0.,0.,0.]), // 81B0A36C
 (141,370,FX_1170_15,41,20,60,[0.,0.,0.]), // 81B0A3AC
 (142,10,FX_1170_12,40,15,40,[130.,-30.,-100.]), // 81B0A73C
 (142,10,FX_1170_12,45,15,40,[-130.,-30.,-100.]), // 81B0A776
 (142,290,FX_1170_10,41,5,30,[0.,0.,0.]), // 81B0A7B6
 (142,290,FX_1170_10,46,5,30,[0.,0.,0.]), // 81B0A7F6
 (142,270,FX_1170_15,41,20,50,[0.,0.,0.]), // 81B0A836
 (142,270,FX_1170_15,46,20,50,[0.,0.,0.]), // 81B0A876
 (144,60,FX_1170_11,2,10,110,[0.,0.,0.]), // 81B0AC7E
 (148,130,FX_1170_12,22,15,55,[0.,0.,0.]), // 81B0B120
 (150,40,FX_1170_12,20,15,75,[0.,0.,-100.]), // 81B0B358
 (150,40,FX_1170_12,21,15,75,[0.,0.,-100.]), // 81B0B396
 (150,40,FX_1170_12,22,15,75,[0.,0.,-50.]), // 81B0B3D4
 (150,40,FX_1170_12,22,15,75,[0.,0.,-250.]), // 81B0B412
 (156,320,FX_1170_10,22,5,80,[0.,0.,0.]), // 81B0B68C
 (156,320,FX_1170_15,22,20,80,[0.,0.,0.]), // 81B0B6CC
 (156,2,FX_1170_12,20,15,44,[0.,0.,-100.]), // 81B0B79E
 (156,2,FX_1170_12,21,15,44,[0.,0.,-100.]), // 81B0B7D6
 (156,2,FX_1170_12,22,15,44,[0.,0.,-50.]), // 81B0B80E
 (156,2,FX_1170_12,22,15,44,[0.,0.,-250.]), // 81B0B846
 (151,30,FX_1170_12,22,15,60,[0.,0.,0.]), // 81B0B976
 (151,30,FX_1170_12,20,15,60,[0.,0.,-100.]), // 81B0BC1C
 (151,30,FX_1170_12,21,15,60,[0.,0.,-100.]), // 81B0BC56
 (151,30,FX_1170_12,22,15,60,[0.,0.,-50.]), // 81B0BC90
 (151,30,FX_1170_12,22,15,60,[0.,0.,-250.]), // 81B0BCCA
 (153,280,FX_1170_15,22,15,40,[0.,0.,0.]), // 81B0BF80
 (153,300,FX_1170_10,22,5,20,[0.,0.,0.]), // 81B0BFC0
 (153,40,FX_1170_12,20,15,60,[0.,0.,-100.]), // 81B0C0E0
 (153,40,FX_1170_12,21,15,60,[0.,0.,-100.]), // 81B0C11E
 (153,40,FX_1170_12,22,15,60,[0.,0.,-50.]), // 81B0C15C
 (153,40,FX_1170_12,22,15,60,[0.,0.,-250.]), // 81B0C19A
];
struct Burst {
 route:usize,bone:i16,offset:Pos,period:f32,wait:f32,left:f32,sound_in:f32
}
impl Burst {
 fn step(&mut self,ctx:&MonsterContext<'_>,dt:f32,traces:&mut Vec<(Effect,f32)>,sounds:&mut Sounds)->bool{
  // 81E06A18 initial emission. 81E08B14 checks the repeat before expiry.
  // Never replay a whole backlog at today's pose after an animation blend.
  // 81E08B78: +40 % 30, not the mesh spawn period.
  if self.route==FX_1170_10 {
   self.sound_in-=dt;
   if self.sound_in<=0. && self.left>=dt+self.sound_in {
    sounds.put(33,ctx.simulation_position());
    self.sound_in=60.-((-self.sound_in)%60.);
   }
  }
  self.wait-=dt;
  self.left-=dt;
  if self.wait<=0. {
   if self.left>=0. {
    if matches!(self.route,FX_1170_11|FX_1170_15) {
     // Mode 0: 81E08BFC projects each new burst; the old one stays there.
     if let Some(p)=joint(ctx,self.bone as u16){effect(self.route,ground(ctx,p),0);}
    }else if let Some(parent)=ctx.character().particle_parent(){
     // 81E061F4 transforms the offset and samples the joint each update.
     let anchor=Anchor::JointPose{parent,joint:self.bone,offset:Some(self.offset)};
     if let Some(fx)=Effect::new(self.route,anchor){
      // +30 source ticks drain time. Finite native layers can release earlier.
      traces.push((fx,self.left+60.));
     }
    }
   }
   self.wait=self.period-((-self.wait)%self.period);
  }
  self.left>0.
 }
}
// 81B08A0E -> 81E05C54. The windup belongs to motion 133. Released
// R2s carry their own trajectory and no longer refer to the AI's target.
// 81E0BE6A -> 827231A0. Only rows 2,34,38 bind 81E05844.
// Independent from the rising R30. Its draw entry is 81EC8272 (bx lr).
struct Projection { fx:Effect, rolling:bool }
impl Projection {
 fn point(ctx:&MonsterContext<'_>,mut p:Pos,rolling:bool)->Pos {
  // 81EC6184 samples the owner's ground. Keep the projectile X/Z.
  p[1]=if rolling {20.} else {ground(ctx,ctx.simulation_position())[1]+20.};
  p
 }
 fn new(ctx:&MonsterContext<'_>,p:Pos,route:usize)->Option<Self>{
  let rolling=route==3;
  let at=Self::point(ctx,p,rolling);
  let fx=Effect::from_bank(&PROJECTION,route,Anchor::World(at,0))?;
  Some(Self{fx,rolling})
 }
 fn follow(&self,ctx:&MonsterContext<'_>,p:Pos){
  self.fx.move_to(Self::point(ctx,p,self.rolling),[0;3]);
 }
}

// 818DDD36 -> 818DC95A. All these requests have delay zero. Coalesce
// each simultaneous cue for this owner and prefer the nearest source.
#[derive(Default)]
struct Sounds(Vec<(u8,Pos)>);
impl Sounds {
 fn put(&mut self,cue:u8,point:Pos){
  if let Some((_,old))=self.0.iter_mut().find(|v|v.0==cue) {
   if let Some(h)=unsafe{mhgu_sdk::hunter::Hunter::local()} {
    let [x,y,z]=h.character().position();
    let d=|[a,b,c]:Pos|(a-x)*(a-x)+(b-y)*(b-y)+(c-z)*(c-z);
    if d(point)<d(*old){*old=point;}
   }
  }else{self.0.push((cue,point));}
 }
 fn pair(&mut self,odd:u8,even:u8,point:Pos){
  self.put(if unsafe{super::random_u32()}&1!=0 {odd}else{even},point);
 }
 fn flush(&mut self,ctx:&MonsterContext<'_>){
  for (cue,p) in self.0.drain(..){super::BASE.play_monster_at(ctx,cue,p);}
 }
}
struct Rising { at:Pos, yaw:u16, fx:Effect }
struct SilverShot {
 shadow:Option<Projection>, h:u32, fx:Effect, children:Children, start:Pos, control:Pos, end:Pos,
 at:Pos, age:f32, ticks:u16,
}
#[derive(Default)]
struct Volley {
 ticks:u16, target:Option<Pos>, rising:Vec<Rising>, flying:Vec<SilverShot>,
}
impl Volley {
 fn reset_windup(&mut self) {
  self.rising.clear();
  self.ticks=0;
  self.target=None;
 }
 fn release(&mut self,ctx:&mut MonsterContext<'_>,traces:&mut Vec<(Effect,f32)>,ago:f32){
  let Some(target)=self.target else {self.rising.clear();return;};
  let yaw=ctx.yaw();
  let base=ctx.simulation_position();
  let end=world_offset(target,Angle::from_units(yaw),[0.,-100.,100.]);
  for ball in self.rising.drain(..) {
   let start=ball.at;
   // 81E0B722: the old shell has two ticks left at the release point.
   if ago<4. {traces.push((ball.fx,4.-ago));}
   let control=core::array::from_fn(|i|base[i]+2.*(start[i]-base[i]));
   let Some(fx)=Effect::new(FX_1170_31,Anchor::World(start,yaw)) else {continue};
   let Some(h)=ctx.spawn_world_attack(&WorldAttack{row:ATTACK_R2_150.0,position:start,
     scale:1.,yaw,delay:0.,elapsed:ago,damage_flags:0}) else {continue};
   let mut children=Children::new(FX_1170_31,start,300.);
   children.step(0.,yaw,start);
   let shadow=Projection::new(ctx,start,0);
   self.flying.push(SilverShot{shadow,h,fx,children,start,control,end,at:start,age:ago,ticks:0});
  }
 }
 fn windup(&mut self,ctx:&mut MonsterContext<'_>,phase:f32,from:f32,to:f32,rate:f32,traces:&mut Vec<(Effect,f32)>){
  use super::{Target,Targeting,random_u32};
  if from>=342. || to<=from {return;}
  if let Some(p)=Target::position(ctx) {self.target=Some(p);}
  let base=ctx.simulation_position();
  let yaw=ctx.yaw();
  // Sample the same wrapping scene clock as the other shells. Walk only
  // the source ticks crossed, oldest first. Rage changes the motion clock.
  let span=(to-from.max(0.))/rate;
  let tail=phase%2.;
  let mut n=((span-tail)/2.).max(0.) as u32;
  loop {
   let ago=tail+2.*n as f32;
   let f=to-ago*rate;
   if f>from && f>=130. {
    if f>=342. {
     self.release(ctx,traces,ago);
     return;
    }
    if f<260. {
     if (phase as u32/2+10-n%10)%10==0 {effect(FX_1170_11,base,0);}
     let k=self.ticks;
     self.ticks+=1;
     if k<64 && k%8==0 {
      let angle=Angle::from_units(((unsafe{random_u32()}%360)*65536/360) as u16);
      let mut p=world_offset(base,angle,[0.,0.,750.]);
      p[1]=ground(ctx,base)[1];
      if let Some(y)=ctx.character().floor_at(p)
         && ((y-p[1]) as i32).abs()<=200
         && let Some(fx)=Effect::new(FX_1170_14,Anchor::World(p,yaw)) {
       effect(FX_1170_32,[p[0],y,p[2]],0);
       self.rising.push(Rising{at:p,yaw,fx});
      }
     }
    }
    // 81E06076 consumes the movement bit once, velocity (0,20,0).
    for b in &mut self.rising {
     b.at[1]+=20.;
     // 81E05112 copies +164 to +48 at birth. 81E0B67C never
     // rewrites it while the owner steers. R2 gets its own pose.
     b.fx.move_to(b.at,[0,b.yaw,0]);
    }
   }
   if n==0 {break;}
   n-=1;
  }
  // A GU sample may cross the release key between two source ticks.
  if to>=342. {self.release(ctx,traces,(to-342.)/rate);}
 }
 fn advance(&mut self,ctx:&mut MonsterContext<'_>,dt:f32,fixed:&mut Vec<(u32,f32)>,sounds:&mut Sounds){
  if self.flying.is_empty(){return;}
  let floor=ground(ctx,ctx.simulation_position())[1];
  self.flying.retain_mut(|s|{
   s.age+=dt;
   // 81E08C78 and 81EACD14. Advance the parameter after sampling t=0.
   while (s.ticks+1) as f32*2.<=s.age {
    s.ticks+=1;
    if s.ticks>=ATTACK_R2_150.1 as u16 {
     ctx.cancel_world_attack(s.h);
     return false;
    }
    let t=s.ticks as f32*f32::from_bits(0x3d199999);
    let u=1.-t;
    let mut p:Pos=core::array::from_fn(|i|u*u*s.start[i]+2.*u*t*s.control[i]+t*t*s.end[i]);
    let [x,y,z]=core::array::from_fn(|i|s.at[i]-p[i]);
    let pitch=Bearing::between_xz((0.,0.),(y,z)).yaw.units();
    let yaw=Bearing::between_xz((0.,0.),(x,z)).yaw.units();
    if p[1]<=floor {
     p[1]=floor;
     // 81E08F3E: end the flight before opening the 4-tick R24 contact.
     ctx.cancel_world_attack(s.h);
     let elapsed=s.age-2.*s.ticks as f32;
     if elapsed<60. {effect(FX_1170_13,p,0);sounds.pair(28,30,p);} // 81E08FC6
     if elapsed<8. && let Some(h)=ctx.spawn_world_attack(&WorldAttack{
      row:ATTACK_R24_4.0,position:p,scale:3.75,yaw:ctx.yaw(),delay:0.,elapsed,damage_flags:0}){
      fixed.push((h,8.-elapsed));
     }
     return false;
    }
    s.children.step_oriented(2.,[pitch,yaw,0],p);
    s.fx.move_to(p,[pitch,yaw,0]);
    s.at=p;
   }
   if let Some(shadow)=&s.shadow {shadow.follow(ctx,s.at);}
   if !ctx.sustain_world_attack_swept(s.h,s.at){ctx.sustain_world_attack(s.h,s.at);}
   true
  });
 }
}
struct Pulse {
 shadow:Option<Projection>, h:Option<u32>, fx:Option<Effect>, left:f32, air:bool, at:Pos
}
struct Swing { h:u32, bone:u16, age:f32, initial:u16, delta:i32, key:f32 }
struct Moving {
 r7_sound:bool,shadow:Option<Projection>, children:Option<Children>,handle:u32,row:u16,trail:Option<Effect>,fx:Option<Effect>,origin:Pos,age:f32,left:f32,yaw:u16,velocity:f32,bone:Option<u16>
}
const RADIAL_RADIUS:f32=1000.0;
const R5_HDS:[u8;56]=[0, 0, 8, 0, 150, 0, 2, 0, 16, 0, 0, 30, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 8, 0, 0, 0, 15, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 6, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
const R24_HDS:[u8;56]=[0, 0, 20, 0, 120, 0, 2, 0, 16, 0, 0, 30, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 8, 0, 0, 0, 15, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 6, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
// 81B09548 -> 81E053B2 (R5); 81B0A704 -> 81E0524E (R24).
// Both copy the owner's world position at creation, independent of later poses.
// One SDK shell / one GU hit serial for all scans of a single detonation.
struct Radial {
    id:u32, at:Pos, clip:u16, power:u16, radius:f32,
    wait:f32, remaining:f32,
    report:bool, sent:u16, scans:u16, result:u8,
    nearest2:f32, dy:i32, vulnerable:u16, hp:Option<i16>,
}
impl Radial {
    fn begin(ctx:&MonsterContext<'_>,hit:Hit,at:Pos,delay:f32,elapsed:f32,report:bool)->Option<Self> {
        let (clip,row)=if hit==ATTACK_R5_4 {(137,R5_HDS)}else{(142,R24_HDS)};
        let hts=unsafe {
            let get:unsafe extern "C" fn(u32,u32)->u32=core::mem::transmute((forge_sys::mem::forge_mem_getMainTextAddr()+0x7105c) as usize);
            get(ctx.actor_address(),u32::from(hit.0))
        };
        if hts==0 {return None;}
        let id=unsafe {ctx.spawn_world_shell_attack(&WorldShellAttack{
            row,hts,group:row[25],targets:23,monster_reaction:255
        })}?;
        let mut s=Self{id,clip,at,power:u16::from_le_bytes([row[4],row[5]]),radius:RADIAL_RADIUS,
            wait:delay-elapsed,remaining:delay+2.*hit.1 as f32-elapsed,
            report,sent:0,scans:0,result:255,nearest2:f32::MAX,dy:0,vulnerable:0,hp:None};
        if s.wait<=0. && !s.submit(ctx) {
            ctx.cancel_world_attack(id);
            return None;
        }
        Some(s)
    }
    fn submit(&mut self,ctx:&MonsterContext<'_>)->bool {
        // GU 167288 treats a first segment with length² <= .001 as
        // two points. Straddle the center by 1/32 each way so GU tests
        // the whole hunter capsule, even with a stationary blast.
        let [x,y,z]=self.at;
        let ok=ctx.sweep_world_attack(self.id,&WorldCapsuleSweep{
            previous:[x,y-0.03125,z],current:[x,y+0.03125,z],
            radius:self.radius,duration:self.remaining,power:self.power,amount:0,status_flags:0
        });
        if ok && self.report {
            self.sent+=1;
            if let Some(h)=unsafe{mhgu_sdk::hunter::Hunter::local()}
                && h.is_quest() && h.area()==ctx.character().area() {
                let p=h.character().position();
                let dx=p[0]-x;let dz=p[2]-z;
                let d2=dx*dx+dz*dz;
                if d2<self.nearest2 {self.nearest2=d2;self.dy=(p[1]-y) as i32;}
                if unsafe{h.evade_invulnerability_remaining()<=0.} {self.vulnerable+=1;}
                self.hp.get_or_insert(unsafe{*((h.actor_address()+5078) as *const i16)});
            }
        }
        ok
    }
    fn step(&mut self,ctx:&MonsterContext<'_>,dt:f32)->bool {
        if self.report && self.sent>0 && let Some(byte)=ctx.world_attack_contact(self.id) {
            self.scans+=1;
            if byte!=255 {self.result=byte;}
        }
        self.remaining-=dt;
        self.wait-=dt;
        if self.remaining>0. && (self.wait>0. || self.submit(ctx)) {return true;}
        ctx.cancel_world_attack(self.id);
        if self.report {
            let hp=unsafe{mhgu_sdk::hunter::Hunter::local()}.filter(|h|h.is_quest() && h.area()==ctx.character().area())
                .map(|h|unsafe{*((h.actor_address()+5078) as *const i16)});
            forge::log::prelude::info!("em242 radial clip={} sent={} scans={} contact={} minXZ2={} dy={} noEvade={} localHP={:?}->{:?}",
                self.clip,self.sent,self.scans,self.result,self.nearest2 as i32,self.dy,self.vulnerable,self.hp,hp);
        }
        false
    }
}

#[derive(Default)]
pub struct Combat {
 radial:Vec<Radial>, radial_reports:[u8;2],
 volley:Volley, sounds:Sounds,
 bursts:Vec<Burst>, clip_fx:Vec<(Effect,f32)>, pool_marks:Vec<(Effect,f32)>,
 roll:Option<Effect>, halo:Option<Effect>, halo_child:Option<Children>, pulses:Vec<Pulse>,
 swing:Option<Swing>, swing_yaw:Option<u16>,
 sound_tick:u16, sound_tail:f32,
 phase:f32, spray:Option<(Pos,u16)>, charge:Option<f32>,
 children:Vec<Children>,fixed:Vec<(u32,f32)>,traces:Vec<(Effect,f32)>,pools:Vec<(Pos,f32)>,live:Vec<Moving>, attached:Vec<(u32,f32)>
}
impl Combat {
 pub fn voice(&mut self,cue:u8,p:Pos){self.sounds.put(cue,p);}
 pub fn finish_sounds(&mut self,ctx:&MonsterContext<'_>){self.sounds.flush(ctx);}
 pub fn interrupt(&mut self,ctx:&MonsterContext<'_>){
  self.land();
  for p in self.pulses.drain(..){if let Some(h)=p.h {ctx.cancel_world_attack(h);}}
  self.charge=None; self.spray=None;
  self.bursts.clear();self.traces.clear();self.children.clear();
  self.clip_end(ctx);
 }
 // Vita 81EC71DA: flag 4 expires on a change of motion, even within group 3.
 pub fn clip_end(&mut self,ctx:&MonsterContext<'_>){
  if let Some(s)=self.swing.take(){ctx.cancel_world_attack(s.h);}
  self.volley.reset_windup();
  self.swing_yaw=None;
  self.clip_fx.clear();
  for (h,_) in self.attached.drain(..){ctx.cancel_world_attack(h);}
  self.live.retain(|m|if m.bone.is_some(){ctx.cancel_world_attack(m.handle);false}else{true});
 }
 pub fn clear(&mut self,ctx:&MonsterContext<'_>){
  for s in self.radial.drain(..){ctx.cancel_world_attack(s.id);}
  self.interrupt(ctx);
  self.sounds.0.clear();self.pool_marks.clear();self.pools.clear();
  for s in self.volley.flying.drain(..){ctx.cancel_world_attack(s.h);}
  for (h,_) in self.fixed.drain(..){ctx.cancel_world_attack(h);}
  for m in self.live.drain(..){ctx.cancel_world_attack(m.handle);}

 }
 // 81B03D12 selects a single recovery cue, a pair for the forelimbs.
 pub fn recover(&mut self,ctx:&MonsterContext<'_>,clip:u16){
  let yaw=ctx.yaw();
  let cue=|bone,x,y,z|{
   if let Some(p)=joint(ctx,bone){
    effect(FX_1172_7,world_offset(p,Angle::from_units(yaw),[x,y,z]),0);
   }
  };
  match clip {
    155|158=>cue(53,0.,0.,0.),
    141|142=>{cue(45,-130.,-30.,-100.);cue(40,130.,-30.,-100.);}
    153|156=>cue(19,0.,0.,0.),
    137=>cue(3,0.,100.,0.),
    _=>return
  }
  self.voice(59,ctx.simulation_position()); // 81B03D12, once per recovery
 }
 // 81E0932C, phase 2. R33 has zero power, its child uses the same moving parent.
 pub fn roll_start(&mut self,ctx:&mut MonsterContext<'_>){
  self.charge=None;self.traces.clear();
  self.children.retain(|s|s.route!=FX_1170_0);
  let at=forward(ctx,ROLL_FORWARD);
  self.halo=roll_layer(ctx,FX_1170_34);
  let mut child=Children::new(FX_1170_34,at,f32::MAX);
  child.step(0.,ctx.yaw(),at);self.halo_child=Some(child);
 }
 pub fn land(&mut self){
  self.roll=None;self.halo=None;self.halo_child=None;
  for p in &mut self.pulses {p.fx=None;}
 }
 pub fn finish_roll(&mut self,ctx:&mut MonsterContext<'_>){
  self.pulses.retain(|p|{
   if p.air {if let Some(h)=p.h {ctx.cancel_world_attack(h);}}
   !p.air
  });
 }
 // silver_follow.py sets GU movement flag 8 on the particle itself.
 // 81E06478: both scene pose and contact sample actor + rotated (0,0,200).
 // SDK move_world preserves earlier substeps as SweepSegments in a long frame.
 pub fn follow(&mut self,ctx:&mut MonsterContext<'_>,dt:f32){
  let at=forward(ctx,ROLL_FORWARD);
  let yaw=ctx.yaw();
  if let Some(c)=&mut self.halo_child {c.step(dt,yaw,at);}
  for p in &mut self.pulses {
   p.at=at;
   if let Some(shadow)=&p.shadow {shadow.follow(ctx,at);}
   if let Some(h)=p.h {
    if !ctx.sustain_world_attack_swept(h,at){ctx.sustain_world_attack(h,at);}
   }
  }
 }
 pub fn silver(&mut self,ctx:&mut MonsterContext<'_>,elapsed:f32,air:bool){
  let left=2.*ATTACK_R38_14.1 as f32-elapsed;
  if left<=0. {return;}
  let yaw=ctx.yaw();
  let at=forward(ctx,ROLL_FORWARD);
  let h=ctx.spawn_world_attack(&WorldAttack{row:ATTACK_R38_14.0,position:at,scale:10.,yaw,elapsed,delay:0.,damage_flags:0});
  let fx=roll_layer(ctx,FX_1170_37);
  self.pulses.push(Pulse{shadow:Projection::new(ctx,at,3),h,fx,left,air,at});
 }
 // GU 7105c is the SDK's row -> loaded HTS resolver, not a raw file pointer.
 fn sweep_start(&mut self,ctx:&mut MonsterContext<'_>,clip:u16,bone:u16,row:Hit,key:f32,age:f32){
  if age>=2.*row.1 as f32{return;}
  let initial=self.swing_yaw.unwrap_or(ctx.yaw());
  let delta=(if key==146. {0x1555}else{-0x2000})*(if clip==139 {1}else{-1});
  let h=unsafe{
   let get:unsafe extern "C" fn(u32,u32)->u32=core::mem::transmute((forge_sys::mem::forge_mem_getMainTextAddr()+0x7105c) as usize);
   let hts=get(ctx.actor_address(),row.0.into());
   if hts==0 {None}else{
    ctx.spawn_world_shell_attack(&WorldShellAttack{row:SWING_HDS,hts,group:SWING_HDS[25],targets:23,monster_reaction:255})
   }
  };
  if let Some(h)=h {self.swing=Some(Swing{h,bone,age,initial,delta,key});}
  else if let Some(p)=joint(ctx,bone){self.world(ctx,row,p,1.,initial,0.,age,0.,Some(bone),None);}
 }
 fn sweep_pose(&mut self,ctx:&mut MonsterContext<'_>,rate:f32){
  let Some(s)=&self.swing else{return;};
  // 81E0B0AC/81E0B26E: rotate on source updates inside the 8-frame window,
  // then hold the last direction until the 8-tick hit expires.
  let mut n=1;
  while 2.*(n as f32)<=s.age && 2.*(n as f32)*rate<8. {n+=1;}
  let a=Angle::from_units(s.initial).offset(s.delta*n);
  if s.key==146. {self.swing_yaw=Some(a.units());}
  if let Some(current)=joint(ctx,s.bone){
   let previous=world_offset(current,a,[0.,0.,300.]);
   ctx.sweep_world_attack(s.h,&WorldCapsuleSweep{previous,current,radius:200.,duration:16.-s.age,
    power:u16::from_le_bytes([SWING_HDS[4],SWING_HDS[5]]),amount:0,status_flags:0});
  }
 }
 fn trace(&mut self,route:usize,anchor:Anchor,time:f32) {
  if time>0. && let Some(fx)=Effect::new(route,anchor) {self.traces.push((fx,time));}
 }
 pub fn set_phase(&mut self,tick:u16,remainder:f32){
  self.sound_tick=tick;self.sound_tail=remainder;
  self.phase=(tick%10) as f32*2.+remainder;
 }
 pub fn advance(&mut self,ctx:&mut MonsterContext<'_>,dt:f32){
  let phase=self.phase;
  if let Some(left)=self.charge.as_mut() {
    *left-=dt;
    if *left<=0. {

      self.charge=None;
      self.roll=roll_layer(ctx,FX_1170_1);
    }
  }
  if let Some(s)=&mut self.swing {
   s.age+=dt;
   if s.age>=16. {ctx.cancel_world_attack(s.h);self.swing=None;}
  }
  self.pulses.retain_mut(|p|{
   p.left-=dt;
   if p.left<=0. {
    if let Some(h)=p.h {ctx.cancel_world_attack(h);}
    if ctx.character().floor_at(p.at).is_some_and(|y|p.at[1]<=y){effect(FX_1170_3,p.at,ctx.yaw());}
    return false;
   }
   true
  });
  self.children.retain_mut(|s|{
   if s.age+dt>=s.life {return false;}
   s.step(dt,ctx.yaw(),s.at);true
  });
  self.radial.retain_mut(|s|s.step(ctx,dt));
  self.fixed.retain_mut(|(_,left)|{*left-=dt;*left>0.});
  self.attached.retain_mut(|(_,left)|{*left-=dt;*left>0.});
  self.clip_fx.retain_mut(|(_,left)|{*left-=dt;*left>0.});
  self.pool_marks.retain_mut(|(_,left)|{*left-=dt;*left>0.});
  self.traces.retain_mut(|(_,left)|{*left-=dt;*left>0.});
  self.volley.advance(ctx,dt,&mut self.fixed,&mut self.sounds);
  self.bursts.retain_mut(|b|b.step(ctx,dt,&mut self.traces,&mut self.sounds));
  // 81E09652 -> R25. 81E0B540/642 deals one point on even source ticks, independent of the R9 visual.
  if !self.pools.is_empty(){
    let ago=phase%10.;
    let sound_ago=(self.sound_tick%26) as f32*2.+self.sound_tail;
    let hurt_ago=(self.sound_tick%2) as f32*2.+self.sound_tail;
    if (ago<dt || sound_ago<dt || hurt_ago<dt) && let Some(h)=unsafe{mhgu_sdk::hunter::Hunter::local()}
       && h.is_quest() && h.area()==ctx.character().area() && h.in_displayed_area()
       && unsafe{h.is_alive() && h.evade_invulnerability_remaining()<=0.} {
     let [x,y,z]=h.character().position();
     for &(p,left) in &self.pools {
      if (y-p[1]).abs()<=200. && (x-p[0])*(x-p[0])+(z-p[2])*(z-p[2])<=1200.*1200. {
         let mut since=hurt_ago;
         while since<dt && left>dt-since {
            unsafe{h.deal_environment_damage(1);}
            if unsafe{!h.is_alive()}{break;}
            since+=4.;
         }
         if unsafe{!h.is_alive()}{break;}
         if sound_ago<dt && left>dt-sound_ago {self.sounds.put(61,ctx.simulation_position());}
         if ago<dt && left>dt-ago && let Some(fx)=super::hunter_mark(&h){self.pool_marks.push((fx,20.-ago));}
      }
     }
    }
    self.pools.retain_mut(|(_,left)|{*left-=dt;*left>0.});
  }
  // 81B0377C: both R14 shells of 153 must still exist. One request on the pair.
  let tail_ago=(self.sound_tick%30) as f32*2.+self.sound_tail;
  if tail_ago<dt {
   let mut pair=self.live.iter().filter(|m|m.row==ATTACK_R14_150.0 && m.left>dt-tail_ago);
   if let Some(first)=pair.next() && pair.next().is_some() {
    let at=world_offset(first.origin,Angle::from_units(first.yaw),[0.,0.,(first.age+dt-tail_ago)*0.5*first.velocity]);
    self.sounds.put(68,at);
   }
  }
  self.live.retain_mut(|m|{
   m.left-=dt;
   if m.left<=0. {ctx.cancel_world_attack(m.handle);return false;}
   m.age+=dt;
   let mut p=match m.bone {
    Some(j)=>match joint(ctx,j){Some(p)=>p,None=>{ctx.cancel_world_attack(m.handle);return false;}},
    None if m.row==ATTACK_R12_50.0 => orbit(ctx,m.origin,m.yaw,m.age),
    None=>world_offset(m.origin,Angle::from_units(m.yaw),[0.,0.,m.age*0.5*m.velocity]),
   };
   if m.row==ATTACK_R4_150.0 && m.velocity!=0. {
    let a=ctx.simulation_position();
    let radius=EMD[135].shorts[1] as f32;
    if (a[0]-p[0])*(a[0]-p[0])+(a[2]-p[2])*(a[2]-p[2])>=radius*radius {
      let mut hit=ground(ctx,p);
      let owner_floor=ground(ctx,a)[1];
      if hit[1]>owner_floor+200. {hit[1]=owner_floor;}
      effect(FX_1170_8,hit,m.yaw);
      self.sounds.put(22,hit); // 81E095CC
      self.pools.push((hit,240.));
      ctx.cancel_world_attack(m.handle);
      // 81E095CC: stop R4, scale=12, contact=4 and visual ttl=10.
      // Only the visual and pool use the floor position. Keep the shell at p.
      if let Some(h)=ctx.spawn_world_attack(&WorldAttack{row:m.row,position:p,scale:12.,yaw:m.yaw,
        delay:0.,elapsed:2.*(ATTACK_R4_150.1-4) as f32,damage_flags:0}){self.fixed.push((h,8.));}
      return false;
    }
   }
   // 81E0970C moves R7 on the floor and pulses 1171:11 every fifth tick.
   // 81E09BE4 keeps R14 at its launch height. 81E09CEE moves R35 at floor level.
   if m.row==ATTACK_R7_150.0 || m.row==ATTACK_R14_150.0 || m.row==ATTACK_R12_50.0 {
     let mut floor=p;
     let floor_y=ctx.character().floor_at(floor);
     if m.row==ATTACK_R7_150.0 {
       let Some(y)=floor_y else {ctx.cancel_world_attack(m.handle);return false;};
       let base=ctx.simulation_position();
       p[1]=if let Some(h)=ctx.character().floor_at(base){if y>=h+200.{h}else{y}}else{y};
     }
     if m.row==ATTACK_R14_150.0 {
       // 81E09CEE only replaces Y when the floor qualifies. X/Z keep moving.
       if let Some(y)=floor_y && y<=100. {floor[1]=y;}
       if let Some(f)=&m.trail {f.move_to(floor,[0,m.yaw,0]);}
     }
     let mut ago=phase%10.;
     while ago<dt && ago<=m.age {
       let mut at=if m.row==ATTACK_R12_50.0 {orbit(ctx,m.origin,m.yaw,m.age-ago)}
         else {world_offset(m.origin,Angle::from_units(m.yaw),[0.,0.,(m.age-ago)*0.5*m.velocity])};
       if let Some(y)=ctx.character().floor_at(at){
        if m.row==ATTACK_R7_150.0 {
         at[1]=y;effect(FX_1171_11,at,m.yaw);

        }
        else if m.row==ATTACK_R12_50.0 {effect(FX_1171_9,at,m.yaw);}
        else if y<=100. {at[1]=y;effect(FX_1171_13,at,m.yaw);}
       }
       ago+=10.;
     }
   }
   // 81E09792 and 81E0994E run independently of the 5-tick trail.
   if m.r7_sound {
    let ago=(self.sound_tick%6) as f32*2.+self.sound_tail;
    if ago<dt && ago<=m.age {
     let at=world_offset(m.origin,Angle::from_units(m.yaw),[0.,0.,(m.age-ago)*0.5*m.velocity]);
     self.sounds.pair(24,25,ground(ctx,at));
    }
   }else if m.row==ATTACK_R12_50.0 {
    let ago=(self.sound_tick%8) as f32*2.+self.sound_tail;
    if ago<dt && ago<=m.age {self.sounds.put(69,orbit(ctx,m.origin,m.yaw,m.age-ago));}
   }
   if m.row==ATTACK_R34_150.0 {
    p[1]-=3.*m.age*0.5;
    if let Some(y)=ctx.character().floor_at(p) && y<=100. && p[1]>=-100. && p[1]<=y {
      p[1]=y;
      ctx.cancel_world_attack(m.handle);
      effect(FX_1171_14,p,m.yaw);
      self.sounds.pair(66,67,p); // 81E0BB7E
      if let Some(shadow)=Projection::new(ctx,p,2){self.traces.push((shadow.fx,8.));}
      if let Some(h)=ctx.spawn_world_attack(&WorldAttack{row:ATTACK_R34_4.0,position:p,scale:1.2*2.4,yaw:m.yaw,delay:0.,elapsed:0.,damage_flags:0}){self.fixed.push((h,8.));}
      return false;
    }
   }
   if let Some(shadow)=&m.shadow {shadow.follow(ctx,p);}
   if !ctx.sustain_world_attack_swept(m.handle,p){ctx.sustain_world_attack(m.handle,p);}
   if let Some(s)=&mut m.children {s.step(dt,m.yaw,p);}
   if let Some(f)=&m.fx {f.move_to(p,[0,m.yaw,0]);}
   true
  });
 }
 fn world(&mut self,ctx:&mut MonsterContext<'_>,hit:Hit,origin:Pos,scale:f32,yaw:u16,delay:f32,elapsed:f32,velocity:f32,bone:Option<u16>,route:Option<usize>){
  let left=2.*hit.1 as f32+delay-elapsed;
  if left<=0. {return;}
  let moving=velocity!=0.||bone.is_some()||hit==ATTACK_R12_50;
  let mut position=if hit==ATTACK_R12_50 {orbit(ctx,origin,yaw,elapsed)} else {world_offset(origin,Angle::from_units(yaw),[0.,0.,velocity*0.5*elapsed])};
  if hit==ATTACK_R34_150 {position[1]-=3.*elapsed*0.5;}
  if hit==ATTACK_R7_150 {position=ground(ctx,position);}
  let mut radial=false;
  if hit==ATTACK_R5_4 || hit==ATTACK_R24_10 {
    let idx=usize::from(hit==ATTACK_R24_10);
    let report=self.radial_reports[idx]<4;
    if report {self.radial_reports[idx]+=1;}
    if let Some(s)=Radial::begin(ctx,hit,position,delay,elapsed,report) {
      self.radial.push(s);radial=true;
    } else if report {
      forge::log::prelude::info!("em242 radial HDE fallback row={}",hit.0);
    }
  }
  // Preserve R5 visuals on the original clock. Never stack HDE and HDS.
  let handle=if radial {None}else{ctx.spawn_world_attack(&WorldAttack{row:hit.0,position,scale,yaw,delay,elapsed,damage_flags:0})};
  if moving {
   if let Some(handle)=handle {
    let fx=route.and_then(|r|Effect::new(r,Anchor::World(position,yaw)));
    let trail=if hit==ATTACK_R14_150{
     let mut at=position;
     if let Some(y)=ctx.character().floor_at(at) && y<=100. {at[1]=y;}
     Effect::new(FX_1171_25,Anchor::World(at,yaw))
    }else{None};
    let mut children=route.filter(|r|!child_tracks(*r).is_empty()).map(|r|Children::new(r,origin,left+elapsed));
    if let Some(s)=&mut children{s.step(elapsed,yaw,position);}
    let shadow=if hit==ATTACK_R34_150 {
     self.sounds.put(65,origin); // 81E08828
     Projection::new(ctx,position,1)
    }else{None};
    self.live.push(Moving{r7_sound:false,shadow,children,handle,row:hit.0,trail,fx,origin,age:elapsed,left,yaw,velocity,bone});
   }
  } else {
    if let Some(h)=handle {self.fixed.push((h,left));}
    if let Some(r)=route {
      if child_tracks(r).is_empty(){effect(r,origin,yaw);}
      else {
        self.trace(r,Anchor::World(origin,yaw),left);
        let mut child=Children::new(r,origin,left+elapsed);
        child.step(elapsed,yaw,origin);self.children.push(child);
      }
    }
  }
 }
 pub fn events(&mut self,ctx:&mut MonsterContext<'_>,c:u16,from:f32,to:f32,rate:f32){
  if c==133 {
   let before=self.volley.flying.len();
   self.volley.windup(ctx,self.phase,from,to,rate,&mut self.traces);
   for shot in &self.volley.flying[before..]{self.sounds.put(27,shot.start);} // 81E08DF6
  }
  let crossed=|f:f32|from<f && f<=to;
  let elapsed=|f:f32|(to-f)/rate;
  let yaw=ctx.yaw();
  let base=ctx.simulation_position();
  for &(clip,key,row) in BODY {
   let f=key as f32;
   if clip==c && crossed(f) {
    let dt=elapsed(f);
    if let Some(h)=ctx.spawn_attached_attack_with_handle(row.0,dt){self.attached.push((h,2.*row.1 as f32-dt));}
   }
  }
  for &(clip,key,route,bone,step,ticks,offset) in R1 {
    if c==clip && crossed(key as f32){
     let mut b=Burst{route,bone,offset,period:step as f32*2.,wait:0.,sound_in:0.,left:ticks as f32*2.};
     if b.step(ctx,elapsed(key as f32),&mut self.traces,&mut self.sounds){self.bursts.push(b);}
    }
  }
  // 81E059BE / 81E055FC: flag 12 also stops at the motion handoff.
  for (clip,key,route,joint,ticks,flags) in [
    (138,80.,FX_1172_3,40,185.,8),(138,80.,FX_1172_3,45,185.,8),
    (141,80.,FX_1172_3,40,85.,8),(141,80.,FX_1172_3,45,85.,8),
    (142,50.,FX_1172_3,40,85.,12),(142,50.,FX_1172_3,45,85.,12),
    (151,90.,FX_1172_2,22,80.,12),(148,160.,FX_1172_4,22,40.,12),
    (139,100.,FX_1172_5,46,95.,8),(140,100.,FX_1172_5,41,95.,8),
    (134,200.,FX_1172_1,53,124.,12)] {
    if c==clip && crossed(key) {
     let left=ticks*2.-elapsed(key);
     if left>0. && let Some(parent)=ctx.character().particle_parent()
       && let Some(fx)=Effect::new(route,Anchor::JointPose{parent,joint,offset:None}){
       if flags&4!=0 {self.clip_fx.push((fx,left));}else{self.traces.push((fx,left));}
     }
    }
  }
  if c==131 {
    if crossed(20.) {
      let life=154.-elapsed(20.);
      self.voice(62,base); // R31 81E084F2; R30 does not own this sound
      self.trace(FX_1170_0,Anchor::World(base,yaw),life);
      let mut child=Children::new(FX_1170_0,base,154.);
      child.step(elapsed(20.),yaw,base);self.children.push(child);
      // 81E0B7A4: remaining <=2 on the 77-tick parent, independent of playback speed.
      self.charge=Some(150.-elapsed(20.));
    }

  }
  // Direct 81F497FC/81F499A0 snapshots are separate from R1 and PAC.
  if c==135 && crossed(200.) {
    effect(FX_1170_9,world_offset(base,Angle::from_units(yaw),[0.,250.,900.]),0);
  }
  if c==138 {
    for (bone,keys) in [(41,&[152.,156.,160.,170.][..]),(46,&[228.,232.,236.,246.,256.][..])]{
      if keys.iter().any(|&key|crossed(key)) && let Some(mut p)=joint(ctx,bone) {
        p[1]=ground(ctx,base)[1];effect(FX_1171_21,p,yaw);
      }
    }
  }
  // One source call per scheduled tick. Rebase constant offsets on the current pose.
  if let Some((start,end,period))=match c {
   134=>Some((330.,390.,4.)),137=>Some((250.,410.,20.)),
   141=>Some((170.,220.,2.)),151=>Some((150.,206.,2.)),_=>None
  } {
    let mut ago=self.phase%period;
    while to>from && to-ago*rate>from {
      let f=to-ago*rate;
      if f>=start && f<end {
       match c {
        134=>{
          let mut p=forward(ctx,500.);p[1]=ground(ctx,base)[1];effect(FX_1171_13,p,0);
        }
        137=>if let Some(mut p)=joint(ctx,37){p[1]=ground(ctx,base)[1];effect(FX_1170_11,p,0);},
        141 if f<200.=>for (bone,route) in [(46,FX_1170_26),(41,FX_1170_25)] {
          if let Some(p)=joint(ctx,bone){effect(route,p,yaw);}
        },
        151=>if let Some(tip)=joint(ctx,22){
          // 81B0B99C..BAFA: rotate the -800 offset by actor yaw. Only the
          // texture orientation is random. The R34 launch point is separate.
          let mut p=world_offset(tip,Angle::from_units(yaw),[0.,0.,-800.]);
          let steps=((ago-self.sound_tail)*0.5+0.5) as u16;
          if self.sound_tick.wrapping_sub(steps)%6==0 {self.sounds.pair(24,25,p);} // 81B0BAB0
          if let Some(y)=ctx.character().floor_at(p) && y<=ground(ctx,base)[1]+200.{
            p[1]=y;effect(FX_1171_11,p,(unsafe{super::random_u32()}%65535) as u16);
          }
        },
        _=>{}
       }
       if c==141 && f>=190. && (self.phase-ago)%10.==0. {
         for x in [-300.,300.] {effect(FX_1171_21,world_offset(base,Angle::from_units(yaw),[x,0.,500.]),yaw);}
       }
      }
      ago+=period;
    }
  }
  if c==153 && let Some(t)=joint(ctx,22) {
    let mut p=t;p[1]=ground(ctx,base)[1]+100.;
    for f in [182.,186.] {
      if crossed(f){self.world(ctx,ATTACK_R14_150,p,5.,yaw.wrapping_add(0x8000),0.,elapsed(f),100.,None,Some(FX_1171_12));}
    }
  }
  if matches!(c,139|140) && crossed(158.) && let Some(m)=ctx.character().joint_transform(if c==139 {46}else{41}) {
    let p=ground(ctx,mhgu_sdk::particle::transform_offset(&m,[0.,-600.,0.]));
    // 81B09ED0 emits 1170:13. R24 (81E0524E) has no PEL in 82C78834.
    // Never leave its unrelated 34464-frame 1170:14 at the contact.
    effect(FX_1170_13,p,yaw);
    self.world(ctx,ATTACK_R24_4,p,3.,yaw,0.,elapsed(158.),0.,None,None);
  }
  // 81B0BAFE: one per source update inside the motion window. Reconstruct
  // samples crossing a long GU frame along J22, not along the playhead.
  if c==151 && let Some(mut p)=joint(ctx,22) {
    p[1]+=100.;
    let (old,prior)=self.spray.replace((p,yaw)).unwrap_or((p,yaw));
    if to>from && to>=156. && from<206. {
      let span=(to-from.max(0.))/rate;
      let mut ago=self.phase%2.;
      while ago<span {
        let f=to-ago*rate;
        if (156.0..206.0).contains(&f){
          let q=core::array::from_fn(|i|p[i]+(old[i]-p[i])*(ago/span));
          let dir=yaw.wrapping_add_signed((yaw.wrapping_sub(prior) as i16 as f32*(-ago/span)) as i16);
          self.world(ctx,ATTACK_R34_150,q,1.2,dir.wrapping_add(0x8000),0.,ago,100.,None,Some(FX_1171_23));
        }
        ago+=2.;
      }
    }
  }else{self.spray=None;}
  if matches!(c,144|145) {
    let (lo,hi)=if c==144{(60.,280.)}else{(120.,380.)};
    let mut ago=self.phase;
    while to-ago*rate>from && to>from {
      let f=to-ago*rate;
      if (lo..hi).contains(&f) {
        effect(FX_1171_2,base,yaw);
        if c==145 {effect(FX_1170_11,ground(ctx,base),yaw);}
      }
      ago+=20.;
    }
  }
  match c {
   135 if crossed(200.)=>if let Some(p)=joint(ctx,53){
    self.world(ctx,ATTACK_R4_150,p,1.,yaw,0.,elapsed(200.),150.,None,Some(FX_1170_6));
   },
   136|157|158=>{
    let key=match c {136=>90.,157=>34.,_=>72.};
    if crossed(key) && let Some(p)=joint(ctx,53) {
     if c!=158 {effect(FX_1171_14,p,yaw);}
     let offsets:&[i16]=match c{136=>&[0x1555],157=>&[-0x1555],_=>&[0,0x1555,-0x1555]};
     for &angle in offsets {
      let ix=self.live.len();
      self.world(ctx,ATTACK_R7_150,p,3.,yaw.wrapping_add_signed(angle),0.,elapsed(key),50.,None,None);
      // 81B0919C/92B2 pass 1. All three calls in 158 pass 0, including the angled shots.
      if let Some(m)=self.live.get_mut(ix){m.r7_sound=c!=158;}
     }
    }
   }
   137 if crossed(172.)=>self.world(ctx,ATTACK_R5_4,base,10.,yaw,20.,elapsed(172.),0.,None,Some(FX_1171_3)),
   139|140=>{
    // 81B09BC0 / 81B09F54 use STRD. 16 was a stale stack argument from row 29.
    let (bone,row,route)=if c==139 {(46,ATTACK_R21_8,FX_1171_19)}else{(41,ATTACK_R36_8,FX_1171_20)};
    if crossed(150.) {self.trace(route,Anchor::World(base,yaw),600.-elapsed(150.));}
    for key in [146.,250.] {
      if crossed(key) {self.sweep_start(ctx,c,bone,row,key,elapsed(key));}
    }
    self.sweep_pose(ctx,rate);
   }
   141 if crossed(174.)=>for j in [40,45] {
    if let Some(p)=joint(ctx,j){self.world(ctx,ATTACK_R10_20,p,3.,yaw,0.,elapsed(174.),0.,Some(j),None);}
   },
   142 if crossed(150.)=>self.world(ctx,ATTACK_R24_10,base,10.,yaw,0.,elapsed(150.),0.,None,None),
   144|145=>for &(clip,key,x,z) in POINTS {
    // 81B0AB42 / 81B0AD08 guard the scans. EMD[166..168] are not hits.
    if c==clip && crossed(key) && key>=if c==144{234.}else{264.} {
     let mut p=world_offset(base,Angle::from_units(yaw),[x,0.,z]);
     let Some(y)=ctx.character().floor_at(p) else {continue;};
     p[1]=y;
     if elapsed(key)<48. {self.sounds.pair(18,19,p);} // 81E07384
     self.world(ctx,ATTACK_R8_4,p,3.,yaw,40.,elapsed(key),0.,None,Some(FX_1171_1));
    }
   },
   148 if crossed(226.)=>if let Some(p)=joint(ctx,22){
    let heading=Bearing::between_xz((base[0],base[2]),(p[0],p[2])).yaw;
    let at=[p[0],ground(ctx,base)[1]+200.,p[2]];
    self.world(ctx,ATTACK_R12_50,at,3.,heading.units(),0.,elapsed(226.),0.,None,Some(FX_1171_7));
   },
   150|156=>{
    let (f,z)=if c==150{(140.,1000.)}else{(108.,600.)};
    if crossed(f) && let Some(t)=joint(ctx,22){
     let p=world_offset(ground(ctx,t),Angle::from_units(yaw),[0.,0.,z]);
     self.voice(23,p); // 81E0814A
     self.world(ctx,ATTACK_R23_4,p,1.,yaw,0.,elapsed(f),0.,None,Some(FX_1171_16));
    }
   },
   _=>{}
  }
 }
}

static ORBIT_SPLIT:mhgu_sdk::particle::Bank=mhgu_sdk::particle::Bank::new(c"effect\\frontier_em242_00\\particles",&[127, 8, 66, 0, 193, 8, 1, 0]);

static PROJECTION:mhgu_sdk::particle::Bank=mhgu_sdk::particle::Bank::new(c"effect\\frontier_em242_00\\particles",&[83, 16, 1, 0, 84, 16, 1, 0, 85, 16, 1, 0, 86, 16, 1, 0]);

const SWING_HDS:[u8;56]=[0, 0, 16, 0, 200, 0, 18, 0, 16, 0, 0, 30, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 10, 0, 0, 0, 15, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 6, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
