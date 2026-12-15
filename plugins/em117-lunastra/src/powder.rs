//! Class 39 powder warning. Unit ownership follows em111-voljang/src/particle.rs.
use crate::port::{EFFECTS,POWDER_MIST,POWDER_SPARK,POWDER_SITE};
use alloc::{collections::BTreeMap, vec::Vec};
use core::sync::atomic::{AtomicU32, Ordering};
use mhgu_sdk::{
    scene::random_u32,
    particle::{self, Anchor},
    sync::Shared,
};

static LIVE: Shared<BTreeMap<u32, u32>> = Shared::new(BTreeMap::new());
static NEXT: AtomicU32 = AtomicU32::new(1);

extern "C" fn release(unit: u32) {
    LIVE.with(|live| live.remove(&unit));
}

/// Owned GU particle unit group guarded against slot reuse via `particle::observe_release`.
pub struct Effect {
    units: Vec<u32>,
    id: u32,
}

impl Effect {
    pub fn new(route: usize, anchor: Anchor) -> Option<Self> {
        Self::follow(route, anchor, u32::MAX)
    }

    pub fn follow(route: usize, anchor: Anchor, mask: u32) -> Option<Self> {
        if !particle::observe_release(release) {
            return None;
        }
        let id = NEXT.fetch_add(1, Ordering::Relaxed);
        let mut units = Vec::new();
        unsafe {
            EFFECTS.emit_layers(route, anchor, u32::MAX, |layer, unit| {
                if mask & (1 << layer) != 0 {
                    LIVE.with(|live| live.insert(unit, id));
                    units.push(unit);
                }
            });
        }
        (!units.is_empty()).then_some(Self { units, id })
    }

    pub fn move_to(&self, position: [f32; 3], angles: [u16; 3]) {
        for &unit in &self.units {
            if LIVE.with(|live| live.get(&unit).copied()) == Some(self.id) {
                unsafe { particle::pose_world_unit(unit, position, angles) };
            }
        }
    }
}

impl Drop for Effect {
    fn drop(&mut self) {
        for &unit in &self.units {
            let owned = LIVE.with(|live| {
                if live.get(&unit) != Some(&self.id) {
                    return false;
                }
                live.remove(&unit);
                true
            });
            if owned {
                unsafe { particle::stop_unit(unit) };
            }
        }
    }
}


fn palette(mode:u8)->usize{
 match mode{26=>1,27=>2,_=>0}
}

// 81E49A24 calls 81FD4DB0 only on the non-damaging wave. Its +150
// is a presentation offset, never part of the hit sphere's center.
pub fn site(mode:u8,mut pos:[f32;3])->[Option<Effect>;2]{
 pos[1]+=150.;
 POWDER_SITE[palette(mode)].map(|route|Effect::new(route,Anchor::World(pos,0)))
}

#[derive(Default)]
pub struct Warning{
 cloud:Option<Cloud>,
 pub sites:Vec<Effect>,
}
struct Cloud{
 base:[f32;3], mode:u8, age:f32,
 layers:[Option<Puff>;10],
}
struct Puff{
 unit:Effect, origin:[f32;3], start:f32, angles:[u16;3], spin:i32, ascent:f32,
}
fn random()->f32{(unsafe{random_u32()}&1023) as f32*f32::from_bits(0x3a83126f)}
fn units(deg:f32)->u16{(deg*(65536./360.)+0.5) as i32 as u16}
impl Puff{
 fn create(i:usize,cloud:&Cloud,start:f32)->Option<Self>{
  let spark=i>=6;
  let angle=units(360.*random());
  let angles=if spark{[0,0,angle]}else{[units(70.+50.*random()),angle,0]};
  let spin=units((2.*random()-1.)*if spark{1.}else{10./30.}) as i16 as i32;
  let ascent=(200.+100.*random())/30.;
  let route=if spark{POWDER_SPARK}else{POWDER_MIST[palette(cloud.mode)]};
  let unit=Effect::new(route,Anchor::RotatedWorld(cloud.base,angles))?;
  Some(Self{unit,origin:cloud.base,start,angles,spin,ascent})
 }
 fn pose(&self,i:usize,age:f32){
  let mut p=self.origin;
  let mut a=self.angles;
  let step=(age*self.spin as f32) as i32 as u16;
  if i<6{
   p[1]+=age*self.ascent;
   a[1]=a[1].wrapping_add(step);
  }else{
   // 827BFB40: four cardinal offsets. Sum 45, 43.5, ... in source ticks.
   let radius=age*(45.-0.75*(age-1.));
   let axis=if i<8{2}else{0};
   p[axis]+=if i%2==0{radius}else{-radius};
   p[1]+=7.5*(age-9.).max(0.);
   a[2]=a[2].wrapping_add(step);
  }
  self.unit.move_to(p,a);
 }
}
impl Warning{
 pub fn live(&self)->bool{self.cloud.is_some() || !self.sites.is_empty()}
 pub fn begin(&mut self,mode:u8,base:[f32;3],late:f32){
  self.cloud=Some(Cloud{base,mode,age:0.,layers:Default::default()});
  self.advance(late,true,None);
 }
 // 81FC6CFA/81FC6984. Always advance in 30 Hz object time, even if
 // the active motion wraps from 150 to 60 or enrage speeds up the pose.
 pub fn advance(&mut self,dt:f32,renew:bool,owner:Option<&crate::Ctx>){
  let Some(cloud)=self.cloud.as_mut() else{return};
  let prev=cloud.age;
  cloud.age+=dt*0.5;
  let mut origin=None;
  for i in 0..10{
   let wait=if i<6{5.*i as f32}else{0.};
   // 81FC6C96 overwrites the repeat delay with -5 after resampling
   // joint 1. Only the first emission is staggered by 5 * index.
   let cycle=if i<6{((cloud.age-wait)/35.) as u32}else{0};
   let start=wait+35.*cycle as f32;
   if let Some(puff)=&cloud.layers[i] && cloud.age-puff.start>=30.{
    cloud.layers[i]=None;
   }
   if renew && (prev<start || (start==0. && prev==0.)) && cloud.age>=start && cloud.age-start<30.{
    if cycle>0 && let Some(ctx)=owner{
     let anchor=*origin.get_or_insert_with(||ctx.character().joint_position(crate::port::JOINT_1 as u16));
     if let Some(p)=anchor{cloud.base=p;}
    }
    cloud.layers[i]=Puff::create(i,cloud,start);
   }
   if let Some(puff)=&cloud.layers[i]{puff.pose(i,cloud.age-puff.start);}
  }
  if !renew && cloud.layers.iter().all(Option::is_none){self.cloud=None;}
 }
}

// After contact closes, the old eight head positions fade independently.
// +18 begins at -index-1, +800 terminates at 38 source updates.
pub struct Residue{
 pub nodes:[[f32;3];8], age:f32, layers:[Option<Puff>;8],
}
impl Residue{
 pub fn new(nodes:[[f32;3];8])->Self{
  Self{nodes,age:0.,layers:Default::default()}
 }
 pub fn advance(&mut self,dt:f32)->bool{
  let prev=self.age;
  self.age+=dt*0.5;
  for i in 0..8{
   let start=i as f32;
   if self.age>=start+30.{self.layers[i]=None;continue}
   if self.age>=start && (prev<start || prev==0.){
    let angles=[0,0,units(random()*360.)];
    let origin=self.nodes[i];
    let route=crate::port::BREATH_FADE[i];
    self.layers[i]=Effect::new(route,Anchor::RotatedWorld(origin,angles))
     .map(|unit|Puff{unit,origin,start,angles,spin:0,ascent:2.});
   }
   if let Some(p)=&self.layers[i]{
    let mut pos=p.origin;pos[1]+=2.*(self.age-start);
    p.unit.move_to(pos,p.angles);
   }
  }
  self.age<38.
 }
}

// 81E49748 increments the initial delay before drawing phase 0. Later
// phases use one-based ages and the original 3/15/30-tick model tracks.
pub struct Burst{
 origin:[f32;3], birth:f32, phase:usize, roll:u16, speed:f32, spin:i32, layer:Option<Effect>
}
impl Burst{
 pub fn new(origin:[f32;3],birth:f32)->Self{
  Self{origin,birth,phase:3,roll:units(360.*random()),speed:0.,spin:0,layer:None}
 }
 pub fn advance(&mut self,ctx:&crate::Ctx,time:f32)->bool{
  let age=(time-self.birth)*0.5;
  if age<0.{return true}
  if age>=48.{return false}
  let phase=if age<3.{0}else if age<18.{1}else{2};
  if phase>=1 && matches!(self.phase,0|3){crate::sound::explosion(ctx,self.origin);}
  if self.phase!=phase{
   self.phase=phase;
   if phase==2{
    self.roll=units(360.*random());
    self.speed=(100.+100.*random())/30.;
    self.spin=i32::from(units(10.*random()/30.));
   }
   self.layer=Effect::new(crate::port::POWDER_BURST[phase],Anchor::RotatedWorld(self.origin,[0,0,self.roll]));
  }
  if phase==2 && let Some(fx)=&self.layer {
   let mut pos=self.origin;pos[1]+=(age-18.)*self.speed;
   fx.move_to(pos,[0,0,self.roll.wrapping_add(((age-18.)*self.spin as f32)as u16)]);
  }
  true
 }
}
