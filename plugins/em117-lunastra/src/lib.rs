#![no_std]
extern crate alloc;
use alloc::{collections::BTreeMap,vec::Vec};
use mhfz_sdk::monster as frontier;
use mhgu_sdk::monster;
use core::sync::atomic::{AtomicBool,Ordering};
static REGISTERED:AtomicBool=AtomicBool::new(false);
use mhgu_sdk::{
 combat::collision::{hurt::MonsterSpawn,scene_frames},geometry::{Angle,Bearing},scene::random_u32,sync::Shared,
 monster::{ActionId,BehaviorEvent,MonsterSelector,TransitionMode,behavior::BehaviorHooks,
 context::{MonsterContext as Ctx,MotionSegment,AttackChannel},species::{SpeciesDefinition,SpeciesIcon,SpeciesName}}};
mod data;
mod combat;
mod powder;
mod sound;
mod bgm;
mod tail;
mod target;
#[allow(dead_code)]
#[path="generated/bindings.rs"] mod port;
type Request=(u8,u8);
const IDLE:ActionId=ActionId::new(3,128);
const ACT:ActionId=ActionId::new(3,129);
const DASH_BRANCH:Request=(255,2);
const RETARGET:Request=(255,0x13);
const NEXT_SEED:Request=(255,0x84);
static SPECIES:SpeciesDefinition=SpeciesDefinition{
 alerts_hunters:Some(true),on_create:Some(created),
 ..SpeciesDefinition::custom(port::SPECIES,port::RESOURCES,SpeciesName::Localized([
 Some(c"ナナ・テスカトリ"),Some(c"Lunastra"),Some(c"Lunastra"),Some(c"Lunastra"),Some(c"Lunastra"),Some(c"Lunastra"),None,Some(c"炎妃龍"),Some(c"炎妃龙")]),
 SpeciesIcon::Texture{code:10064,path:c"GUI\\frontier\\species\\em117_00"})};
static SELECTOR:MonsterSelector=MonsterSelector::for_species(port::SPECIES);
static HOOKS:BehaviorHooks=BehaviorHooks{on_spawn:Some(spawned),on_action_tick:Some(tick),on_event:Some(event),..BehaviorHooks::EMPTY};
static AILMENTS:mhgu_sdk::monster::ailments::AilmentRules=mhgu_sdk::monster::ailments::AilmentRules{
 allow_capture:false, on_reaction_enter:Some(reaction_enter),..frontier::EMD_AILMENTS};
static PORT: mhgu_sdk::monster::MonsterDefinition = mhgu_sdk::monster::MonsterDefinition {
    entities: &[mhgu_sdk::monster::MonsterEntity {
        selector: SELECTOR,
        ailments: Some(&AILMENTS),
        hooks: Some(&HOOKS),
        directions: Some(&port::ATTACK_DIRECTIONS),
        on_damage_queued: Some(damaged),
        on_damage_credit: Some(credit),
        attack_rate_bonus: Some(bonus),
        ..mhgu_sdk::monster::MonsterEntity::new(&SPECIES)
    }],
    ..mhgu_sdk::monster::MonsterDefinition::DEFAULT
};



#[derive(Default)]
struct State {
 audio:mhfz_sdk::sound::MonsterAudio,
 spawn:Option<MonsterSpawn>,targeting:target::Tracking, rage:u16, parts:[u8;8], stage:u8, armor:bool, active:bool,
 air:u8, queued:Vec<Request>, req:Request, rest:&'static [u16], clip:u16, previous:f32,
 angle:Option<Angle>, pivot:u16, turn:f32, travel:f32, time:f32, hold:f32, dying:bool, done:bool,
 hits:Vec<u32>, breath:Option<combat::Breath>, waves:Vec<combat::Wave>, powder:powder::Warning, seed:u16, glow:f32,
 spin_fx:Option<powder::Effect>, residue:Vec<powder::Residue>, flight_yaw:u16,
}
static STATES:Shared<BTreeMap<u32,State>>=Shared::new(BTreeMap::new());
fn with_state<R>(ctx:&Ctx,f:impl FnOnce(&mut State)->R)->R{
 let spawn=Some(ctx.spawn());
 STATES.with(|all|{
  let s=all.entry(ctx.actor_address()).or_default();
  if s.spawn!=spawn{*s=State{spawn,..State::default()};}
  f(s)
 })
}
extern "C" fn created(ctx:&mut Ctx){
 STATES.with(|all|{all.remove(&ctx.actor_address());});
 // SpeciesActor::register owns this copy for the lifetime of the registered DTI.
 unsafe {
  let v=*(ctx.actor_address() as *const *mut usize);
  let base=forge::mem::text_addr() as usize;
  if v as usize!=base+0x1734d44 && *v.add(170)==base+0x6c028 && *v.add(198)==base+0x6c0f0 {
   *v.add(170)=refresh as *const () as usize;
   *v.add(198)=base+0xe1daac;
  }
  port::EFFECTS.preload();
 }
}
unsafe extern "C" fn refresh(actor:u32){
 let active=STATES.with(|all|all.get(&actor).is_some_and(|s|s.active));
 if active {
  let update:unsafe extern "C" fn(u32)=unsafe{core::mem::transmute(forge::mem::text_addr()+0xc03a0)};
  unsafe{update(actor)};
 }
}
fn armor(ctx:&mut Ctx,a:ActionId){
 let status=unsafe{*((ctx.actor_address()+5160) as *const u32)};
 let suppressed=unsafe{*((status+24072)as *const u8)}&0x17!=0 || a.group==11 || ctx.health().0==0;
 let (changed,on)=with_state(ctx,|s|{
  let now=s.armor && s.parts[0]<2 && !suppressed;
  let changed=s.active!=now;s.active=now;(changed,now)
 });
 if changed{
  ctx.select_alternate_zones(7,on);
  if on{unsafe{refresh(ctx.actor_address())}}
  else{unsafe{*((status+24044) as *mut u32)=0;}}
 }
}
unsafe extern "C" fn spawned(ctx:&mut Ctx){
 sound::preload();
 // 81C491F0: default airborne branch. The normalized Frontier scene
 // for quest 23344 is unknown (176 and 278 use the ground branch).
 with_state(ctx,|s|s.air=1);
}
fn appearance(ctx:&mut Ctx){
 tail::update(ctx);
 let mut mask=with_state(ctx,|s| (u16::from(s.parts[0]>=2)<<1)|(u16::from(s.parts[5]>=2)<<2));
 if ctx.locally_owned() && mask!=0 {
  ctx.mark_broken_parts(mask);
  for slot in 1..=2u8 {
   if mask & (1 << slot)!=0 {
    ctx.report_part_break_reward(slot);
   }
  }
 }
 mask|=u16::from(ctx.tail_detached());
 for &(group,phases,required,forbidden) in port::BODY_GROUPS{
  if required|forbidden!=0 || phases==0{
   ctx.set_draw_group_visible(group,phases!=0 && mask&required==required && mask&forbidden==0);
  }
 }
}
extern "C" fn reaction_enter(ctx:&mut Ctx,a:ActionId){
 if a.group==10 && (114..=117).contains(&a.slot) && ctx.break_reaction_part()==port::TAIL_PART{return}
 combat::clear(ctx);with_state(ctx,|s|{s.done=false;s.residue.clear();});
}
unsafe extern "C" fn event(ctx:&mut Ctx,e:BehaviorEvent){
 match e{
  BehaviorEvent::PartThresholdCrossed{part} if part<8=>with_state(ctx,|s|{
    let p=&mut s.parts[part as usize];*p=p.saturating_add(1);
  }),
  BehaviorEvent::AreaChanged{..}=>{combat::clear(ctx);with_state(ctx,|s|{s.queued.clear();s.residue.clear();s.targeting=target::Tracking::default();});},
  _=>()
 }
}
extern "C" fn damaged(ctx:&Ctx,_:u8,amount:i32){
 let (hp,max)=ctx.health();
 if hp!=0 && max!=0 && !ctx.is_enraged() && amount>0 {
  let band=10-(10*u64::from(hp.min(max))/u64::from(max))as usize;
  with_state(ctx,|s|s.rage=s.rage.saturating_add((amount as f32*port::RAGE_GAINS[band])as u16));
 }
}
extern "C" fn credit(ctx:&Ctx,slot:u8){if slot<4{with_state(ctx,|s|s.targeting.credit_hit(slot))}}
extern "C" fn bonus(ctx:&Ctx)->f32{if ctx.is_enraged(){ctx.attack_rate()*(port::RAGE_ATTACK-1.)}else{0.}}
fn roll()->usize{(unsafe{random_u32()} as usize)&31}
fn delta(ctx:&Ctx)->u16{target::current(ctx).map_or(0,|b|b.yaw.units().wrapping_sub(ctx.yaw()))}
fn decide(ctx:&mut Ctx,b:Bearing){
 if with_state(ctx,|s|s.rage>=port::RAGE_THRESHOLD) && ctx.start_enrage(port::RAGE_FRAMES){with_state(ctx,|s|s.rage=0);}
 let (hp,max)=ctx.health();let percent=u64::from(hp)*100/u64::from(max.max(1));
 let emd=if ctx.is_enraged(){0}else if percent<95{1}else{2};
 let band=data::BANDS.partition_point(|&x|b.distance>x);
 let (stage,air)=with_state(ctx,|s|(s.stage,s.air));
 let dir=if air==1{4}else{3};
 // 82699E98 calls 16 02 before 0:16/17. Subroutine 8269E3A0
 // lands from flight (09) or hover (1F), then FF 03 resumes the
 // same HP branch. Consume the stage only on entering the roar.
 let next=if percent<50&&stage<2{17}else if (50..95).contains(&percent)&&stage==0{16}else{0};
 let angle=delta(ctx);
 let seq:&[Request]=if next==17{&[(0,17)]}else if next==16{&[(0,16)]}else if air==2{&[(2,1)]}else{
  let slot=data::PICK[emd][dir-3][band][roll()];
  match(dir,slot){
   (3,2) if (angle as i16).unsigned_abs()>=16384=>&[(1,2),DASH_BRANCH],
   (3,2)=>&[DASH_BRANCH],
   (3,5) if angle<=0x8000=>&[(3,0)],(3,5)=>&[(3,1)],
   (4,3|6)=>{
    let last=if slot==3{(3,10)}else{(3,21)};
    let mut q=alloc::vec![(1,25)];
    // 80 01 10: opcode 84. 80 02 10: 06 06 03 00, then 1:29.
    q.push(if roll()<16{NEXT_SEED}else{(1,29)});
    q.extend([RETARGET,last]);with_state(ctx,|s|s.queued=q);return
   },
   (4,5)=>&[(1,25),(1,29)], (4,7)=>&[RETARGET,(3,22)],
   _=>data::script(dir as u8,slot)
  }
 };
 with_state(ctx,|s|{s.queued.clear();s.queued.extend_from_slice(seq);});
}
fn play(ctx:&mut Ctx,clip:u16,start:u32){
 let old=with_state(ctx,|s|s.clip);
 // 81C2F856 enters the armor animation from battle idle at sample 30.
 let armor_entry=(old,clip)==(31,32);
 let start=if armor_entry{30}else{start};
 let carry=matches!((old,clip),(21,22)|(22,23)|(23,23)|(41,33)|(59,60));
 if matches!((old,clip),(47,48)|(50,40)){combat::end_breath(ctx);}
 if !carry {combat::clear(ctx);}
 with_state(ctx,|s|{
  s.previous=start as f32;s.clip=clip;s.time=0.;s.hold=0.;s.done=false;
  // 81C39764 switches to ground on 17 for 2:1. The separate
  // hover landing 1:26 keeps its own sample-70 transition.
  if clip==65 || (clip==17 && s.req==(2,1)){s.air=0;}
  if clip==50{s.flight_yaw=ctx.yaw();}
 });
 // 81695980 selects the new entry or saved exit. 817315F8 uses half
 // the duration plus one update. Each Frontier update spans two GU samples.
 let entry=port::MOTION_BLEND[clip as usize].0;
 let duration=if armor_entry{10}else if entry!=0{entry}else{port::MOTION_BLEND[old as usize].1};
 let blend=if old==0 || duration<2 || (old==clip && ctx.character().motion_ended()){
  0.
 }else{2.*f32::from(duration/2+1)};
 ctx.restart_motion_sequence();
 ctx.tick_motion_sequence_with(start,&[MotionSegment{clip,markers:&[],transition:MotionSegment::ON_END}],|_,_|blend,|_,_,_,_|{},|_|{});
 sound::begin(ctx,clip,start);
}
fn begin(ctx:&mut Ctx,id:Request){
 let aim=target::motion_target(ctx).map(|p|target::bearing(ctx.simulation_position(),p));
 let yaw=aim.map(|b|b.yaw);
 let d=yaw.map_or(0,|to|to.units().wrapping_sub(ctx.yaw()));
 // 81C491F0 initializes +2680 to 1. With a recognized target,
 // 81C47FAE redirects 1:2 to the combat pivot 1:3.
 let id=if id==(1,2) && yaw.is_some(){(1,3)}else{id};
 let clips:&'static[u16]=match id{
  (1,3)=>match d{0..=0x2aab|0xd555..=0xffff=>&[7],0x2aac..=0x7fff=>&[8],_=>&[9]},
  (1,25)=>if (d as i16).unsigned_abs()<=0x4000{&[11]}else{&[18]},
  (1,8..=12)=>&[21,22,23],
  (10,29)=>&[38],(10,30)=>&[39],(10,69)=>&[37],
  (10,31|32)=>&[71,66,67],
  _=>data::clips(id)
 };
 let Some((&first,rest))=clips.split_first() else{finish(ctx);return};
 let scale=ctx.character().scale()[2];
 // 816A2C1E: a live hunter uses mode 1, the fallback is 1000.
 // Every 1:29 in the normal G scripts follows 06 06 03 00.
 // 81696E72 mode 6:3 targets a point 500 behind the actor. 816A2C1E
 // does not apply its hunter-only correction to this target.
 let distance=if id==(1,29){500.}else{
  let correction=match id{(1,8..=12)=>-700.,(1,28)=>-200.,_=>0.};
  aim.map_or(1000.*scale,|b|(b.distance-correction*scale).max(0.))
 };
 // 816991C2 samples +1096 on a request, never on each motion tick.
 let seed=unsafe{random_u32()} as u16;
 with_state(ctx,|s|{
  s.seed=seed;s.req=id;s.rest=rest;s.travel=distance;s.turn=0.;s.pivot=(d as i16).unsigned_abs();
  s.angle=yaw;
  match id{
    (0,16|17)=>{s.stage=id.1-15;s.armor=true;},
    (4,3|8|11)|(10,_)=>s.armor=false,
    _=>()
  }
 });
 play(ctx,first,if id==(0,23){146}else{0});
}
fn finish(ctx:&mut Ctx){
 combat::clear(ctx);
 with_state(ctx,|s|{s.done=true;s.queued.clear();});
 ctx.resume_emc_at_state(0);
}
fn advance(ctx:&mut Ctx){
 loop{
  let Some(mut id)=with_state(ctx,|s|(!s.queued.is_empty()).then(||s.queued.remove(0))) else {finish(ctx);return};
  if id==NEXT_SEED{
   with_state(ctx,|s|s.seed=s.seed.wrapping_add(1));continue
  }
  if id==RETARGET{target::choose(ctx);continue}
  if target::current(ctx).is_none() && target::choose(ctx).is_none(){finish(ctx);return}
  // A hover flinch (4:2) preserves the queue but interrupts the landing.
  // Recheck at dispatch so the pending roar cannot start in midair.
  if matches!(id,(0,16|17)){
   let air=with_state(ctx,|s|s.air);
   if air!=0{
    with_state(ctx,|s|s.queued.insert(0,id));
    id=if air==1{(1,26)}else{(2,1)};
   }
  }
  if id==DASH_BRANCH{
   let a=delta(ctx);
   id=(1,if (a as i16).unsigned_abs()<1820{8}else{match a{0..=0x1800=>9,0x1801..=0x4000=>10,0x4001..=0xc000=>8,0xc001..=0xe800=>11,_=>12}});
  }
  begin(ctx,id);return
 }
}
fn reaction(ctx:&mut Ctx,slot:u8){
 let part=ctx.break_reaction_part() as usize;
 let id=with_state(ctx,|s|{
  if slot!=7{s.queued.clear();s.air=0;return (10,slot)}
  let r=match (s.air,part){
   (2,0)=>8,(2,_)=>4,(1,0)=>11,(1,_)=>2,(0,0)=>3,
   (_,3|4|6|7) if s.parts[part]>=2=>1,_=>0
  };
  if r!=0 && r!=2{s.queued.clear();}
  (4,r)
 });
 begin(ctx,id);
}
fn run_z(clip:u16,x:f32)->f32{
 let path:&[f32]=match clip{21=>include!("generated/run21.rs"),22=>include!("generated/run22.rs"),_=>include!("generated/run23.rs")};
 let i=x as usize;
 if i+1>=path.len(){return path[path.len()-1]}
 path[i]+(path[i+1]-path[i])*(x-i as f32)
}
fn translate(ctx:&mut Ctx,yaw:Angle,len:f32){
 let [x,y,z]=ctx.simulation_position();let (sn,cs)=yaw.sin_cos();
 ctx.set_motion_position([x+sn*len,y,z+cs*len]);
}
fn steer(ctx:&mut Ctx,id:Request,c:u16,prev:f32,t:f32,dt:f32)->bool{
 let yaw=Angle::from_units(ctx.yaw());
 let overlap=|lo:f32,hi:f32|(t.min(hi)-prev.max(lo)).max(0.);
 if (21..=23).contains(&c){
  let dz=(run_z(c,t)-run_z(c,prev))*ctx.character().scale()[2];
  let stop=with_state(ctx,|s|{s.travel-=dz;s.travel<=0.});
  if stop{with_state(ctx,|s|s.rest=&[]);play(ctx,24,0);return true}
  let rate=[0.,91.,227.,-91.,-227.][(id.1-8) as usize];
  let step=with_state(ctx,|s|{s.turn+=rate*dt*0.5;let n=s.turn as i32;s.turn-=n as f32;n});
  ctx.set_yaw(yaw.offset(step));
 }else if matches!(id,(1,3|25)){
  // 81C3B504 / 81C3BBA8: 19 source ticks over [16,54).
  if let Some((to,arc))=with_state(ctx,|s|s.angle.map(|a|(a,s.pivot))){
   let angle=|x:f32|(((x-16.).clamp(0.,38.)/38.)*f32::from(arc)) as u16;
   ctx.set_yaw(yaw.step_toward(to,angle(t)-angle(prev)));
  }
 }else if c==32 && prev<60.{
  // 81C2F958: 0x200 per source update until sample 60.
  if let Some(to)=with_state(ctx,|s|s.angle){
   let step=with_state(ctx,|s|{
    s.turn+=dt*256.*if t>60.{(60.-prev)/(t-prev)}else{1.};
    let n=s.turn as u16;s.turn-=f32::from(n);n
   });
   ctx.set_yaw(yaw.step_toward(to,step));
  }
 }else if matches!(id,(1,28|29)){
  // 81C3A98A. Travel at 30 units per source tick in the current heading
  // or its reverse, then let the current motion finish.
  let len=with_state(ctx,|s|{let step=s.travel.min(15.*dt);s.travel-=step;step});
  translate(ctx,if id.1==29{yaw.offset(32768)}else{yaw},len);
 }else if c==50{
  // 81C3631E: 0 advances, 1 weaves while advancing along the original
  // heading, 2 turns in place by 0x1ca per source tick.
  let start=with_state(ctx,|s|Angle::from_units(s.flight_yaw));
  let clock=with_state(ctx,|s|s.time);
  if id.1==22{ctx.set_yaw(start.offset((clock*229.)as i32));}
  else{
   if id.1==21{
    let phase=Angle::from_units((clock*(65536.*2.5/360.))as u32 as u16);
    ctx.set_yaw(start.offset((phase.sin_cos().0*8192.)as i32));
   }
   translate(ctx,start,10.*dt);
  }
 }else if c==55 || c==56{
  // 81C366A0 / 81C37790 set 0x666. 81C38460 adds and 81C38402 subtracts.
  let sign=if c==55{1}else{-1};
  let sweep=|x:f32|(819.*(x-40.).clamp(0.,20.))as i32;
  ctx.set_yaw(yaw.offset(sign*(sweep(t)-sweep(prev))));
 }else if c==90{
  if t>=116.{with_state(ctx,|s|s.air=2);}
  if let Some(p)=target::motion_target(ctx){
   let q=ctx.simulation_position();
   let b=target::bearing(q,p);
   ctx.set_yaw(yaw.step_toward(b.yaw,(overlap(26.,70.)*182.) as u16));
   let distance=Bearing::between_xz((0.,0.),(Bearing::between_xz((q[0],q[2]),(p[0],p[2])).distance,p[1]-q[1])).distance;
   let length=15.*overlap(118.,290.);
   if length>0. && distance>0.{ctx.set_motion_position(core::array::from_fn(|i|q[i]+(p[i]-q[i])*(length/distance).min(1.)));}
  }
 }else if c==91{
  let spin=|x:f32|(-26214.*(x-20.).clamp(0.,110.)/22.)as i32;
  ctx.set_yaw(yaw.offset(spin(t)-spin(prev)));
  if t>=110.{with_state(ctx,|s|s.air=0)}
 }else if c==17 && t>=70.{with_state(ctx,|s|s.air=0)}
 false
}
fn progress(ctx:&mut Ctx,a:ActionId,dt:f32,speed:f32){
 let (id,c,mut prev)=with_state(ctx,|s|(s.req,s.clip,s.previous));
 let mut t=ctx.character().motion_sample();
 let ended=ctx.character().motion_ended();
 if !t.is_finite(){return}
 // The loop is owned by the GU track. Its restart must not rewind the
 // action timer or make a previous-cycle marker fire again.
 let held=matches!(c,59|64|71);
 if held && t<prev {
  // Flush the last samples once and skip the intro of a looped hold.
  sound::sample(ctx,c,f32::MAX);
  sound::begin(ctx,c,sound::restart(c));
  prev=t;
 }
 if !held && ended && data::end(c)>0.{t=data::end(c);}
 t=t.max(prev);
 with_state(ctx,|s|{s.previous=t;s.time+=dt;});
 let until=match (c,id){
  (90,_)=>216.,(49,_)=>40.,(73,(4,1))=>104.,(17,(2,1))=>146.,_=>t,
 };
 sound::sample(ctx,c,t.min(until));
 if steer(ctx,id,c,prev,t,dt){return}
 combat::tick(ctx,id,c,prev,t,dt,speed);
 let ready=match c{
  64=>{
   let mut p=ctx.simulation_position();
   let floor=ctx.character().floor_at([p[0],p[1]+500.,p[2]]).unwrap_or_else(||ctx.ground_height());
   p[1]=(p[1]-25.*dt).max(floor);ctx.set_motion_position(p);p[1]<=floor
  }
  11 if matches!(id,(1,28|29))=>{
   if ended && with_state(ctx,|s|s.travel>0.){play(ctx,11,0);return}
   ended
  },
  // 81C47FAE routes combat 2:1 to 2:14 (81C3A424, argument 1).
  17 if id==(2,1)=>t>=146.,
  59=>with_state(ctx,|s|s.time>=180.),
  90=>t>=216.,49=>t>=40.,73 if id==(4,1)=>t>=104.,
  66=>with_state(ctx,|s|{if ended||s.hold>0.{s.hold+=dt;} s.hold>=4.}),
  71 if id.0==10=>ctx.ailment_frames()<=0.,
  39 if id==(10,30)=>ctx.ailment_frames()<=0.,
  _=>ended
 };
 if !ready{return}
 if c==23{play(ctx,23,0);return}
 if c==38 && id==(10,29){ctx.request_action(ActionId::new(10,30),TransitionMode::Interrupt);return}
 if c==39 && id==(10,30){ctx.request_action(ActionId::new(10,69),TransitionMode::Interrupt);return}
 if (c==71 && id.0==10) || id==(10,69){ctx.finish_timed_ailment();}
 if let Some(next)=with_state(ctx,|s|{let (&n,rest)=s.rest.split_first()?;s.rest=rest;Some(n)}){
  play(ctx,next,if next==66 && id==(4,3){24}else{0});return
 }
 if a.group==11{ctx.finish_slain_motion();with_state(ctx,|s|s.done=true);return}
 if a==IDLE{play(ctx,c,0);return}
 // 81C3376A -> 81C2F3C0 -> 81C48D02. Start battle stance on
 // recovery without waiting for a whole idle cycle before selection.
 if c==91 && target::current(ctx).is_some(){
  begin(ctx,(0,3));finish(ctx);return
 }
 // 81C2F3C0 reserves 0:23 for disengagement. In combat the
 // continuation stays in the stance of 31, including queued attacks.
 if id!=(0,23) && data::TAIL.contains(&c) && with_state(ctx,|s|s.air==0)
     && target::current(ctx).is_none(){begin(ctx,(0,23));return}
 advance(ctx)
}
unsafe extern "C" fn tick(ctx:&mut Ctx,a:ActionId){
 let dt=scene_frames();
 appearance(ctx);
 combat::advance_residue(ctx,dt);
 if ctx.locally_owned() && ctx.health().0>0 {target::update(ctx,dt);}
 let first=ctx.entering_action();
 if !ctx.in_active_area() && with_state(ctx,|s|s.breath.is_some() || !s.hits.is_empty() || !s.waves.is_empty() || s.powder.live() || s.spin_fx.is_some()){combat::clear(ctx);}
 if a.group==11{
  if !with_state(ctx,|s|s.dying){
   let air=with_state(ctx,|s|{s.dying=true;s.residue.clear();s.queued.clear();s.armor=false;s.air==2});
   combat::clear(ctx);begin(ctx,if air{(5,2)}else{(5,0)});armor(ctx,a);ctx.set_motion_speed(1.);return
  }
 }else if ctx.health().0==0{combat::clear(ctx);return}
 else if a==IDLE {
  if ctx.locally_owned()&&let Some((b,_))=target::choose(ctx){
   decide(ctx,b);
   ctx.request_action(ACT,TransitionMode::Force);
   if ctx.current_action()==ACT{return}
  }
  if first{
   let relaxed=with_state(ctx,|s|s.req==(0,23));
   begin(ctx,if with_state(ctx,|s|s.air==1){(0,2)}else if relaxed{(0,1)}else{(0,3)});
   ctx.set_motion_speed(1.);return
  }
 }else if a==ACT{
  if first{combat::clear(ctx);advance(ctx);armor(ctx,a);ctx.set_motion_speed(motion_speed(ctx));return}
 }else if a.group==10 && (114..=117).contains(&a.slot) && ctx.break_reaction_part()==port::TAIL_PART{
  // 816A0CDA keeps em064's current clip on a cut. Recover to the
  // normal selector when that clip and its continuation have finished.
  if first{with_state(ctx,|s|{s.air=0;s.queued.clear();});}
  if with_state(ctx,|s|s.done||s.clip==0){finish(ctx);return}
 }else if a.group==10 && matches!(a.slot,7|29..=32|69){
  if first{reaction(ctx,a.slot);armor(ctx,a);ctx.set_motion_speed(1.);return}
 }else{
  if first{combat::clear(ctx);}
  return
 }
 armor(ctx,a);
 if with_state(ctx,|s|s.done){return}
 let speed=if a==ACT{motion_speed(ctx)}else{1.};
 progress(ctx,a,dt,speed);
 // AFDA4 resets speed to 1 on clip start, including pivot -> attack.
 // Apply the multiplier to the newly playing segment before GU advances it.
 if ctx.current_action()==a{ctx.set_motion_speed(speed);}
}
fn motion_speed(ctx:&Ctx)->f32{if ctx.is_enraged(){port::BASE_SPEED}else{1.}}
// GU 2A3814 (red health recovery) and 2A5344 (heat damage) share
// 6A160. Keep its native result, including coexisting Teostra. FZ
// 81847CCA uses joint 2 and 750 * scale, even for G rank.
// MHXR em092 owns the entry. Both GU returns converge at 6A2F8.
// r6=roster, r5=area, r9=hunter throughout the GU loop. The frame
// still owns the incoming LR, r4-r11 and d8-d11. SP is 16-byte aligned.
core::arch::global_asm!(r#"
.syntax unified
.arm
.text
.balign 4
.global lunastra_heat_exit
.hidden lunastra_heat_exit
.type lunastra_heat_exit,%function
lunastra_heat_exit:
 cmp r0,#0
 bne 2f
 mov r0,r6
 mov r1,r5
 mov r2,r9
 bl {check}
2:
 sub sp,r11,#64
 vpop {{d8-d11}}
 add sp,sp,#4
 pop {{r4-r11,pc}}
.size lunastra_heat_exit,.-lunastra_heat_exit
"#,check=sym lunastra_heat);
unsafe extern "C" { fn lunastra_heat_exit(); }
fn install_heat()->bool {
 let p=(forge::mem::text_addr()+0x6a2f8) as *const u32;
 unsafe {
  if core::ptr::read_volatile(p.cast::<[u32;4]>())!=[0xe24bd040,0xecbd8b08,0xe28dd004,0xe8bd8ff0] {return false}
  let detour=lunastra_heat_exit as *const core::ffi::c_void;
  let hook=forge::sys::hook::forge_hook_create(p.cast(),detour,core::ptr::null_mut());
  hook.target==p.cast() && hook.detour==detour
 }
}
unsafe extern "C" fn lunastra_heat(roster:u32, area:u32, hunter:u32)->u32{
 // 5CEB4 is a sparse table of ten live slots. Never dereference a
 // cached actor from a prior quest or an unloaded area.
 for slot in 0..mhgu_sdk::scene::MONSTER_CAPACITY as u32{
  let actor=unsafe{*((roster+28+4*slot) as *const u32)};
  if actor==0 || unsafe{*((actor+46585) as *const u8)}==0
    || unsafe{*((actor+30290) as *const u8)}!=1
    || unsafe{*((actor+46576) as *const u16)}!=port::SPECIES.0{continue}
  let Some(ctx)=(unsafe{Ctx::from_raw(actor)}) else{continue};
  let ch=ctx.character();
  if u32::from(ch.area())!=area || ctx.health().0==0{continue}
  let spawn=ctx.spawn();
  if !STATES.with(|all|all.get(&actor).is_some_and(|s|s.active && s.spawn==Some(spawn))){continue}
  let Some([x,y,z])=ch.joint_position(port::JOINT_2 as u16) else{continue};
  let [hx,hy,hz]=unsafe{*(hunter as *const [f32;3])};
  let (dx,dy,dz)=(x-hx,y-hy,z-hz);
  let radius=750.*ch.scale()[2];
  if dx*dx+dy*dy+dz*dz<=radius*radius{return 1}
 }
 0
}
// QST4 runs before manifest evaluation. Defer success and all unrelated quests to GU.
static MAP_READY: AtomicBool = AtomicBool::new(false);

extern "C" fn quest_guard(id: u32) -> mhgu_sdk::quest::UnlockDecision {
    use mhgu_sdk::quest::UnlockDecision;
    if id == 11023344 && (!MAP_READY.load(Ordering::Acquire) || !REGISTERED.load(Ordering::Acquire)) {
        UnlockDecision::Locked
    } else {
        UnlockDecision::Native
    }
}

extern "C" fn bind(){
    if !mhgu_sdk::quest::QuestManager::current().is_some_and(|m| m.register_unlock(quest_guard).is_ok()) {
        forge::log::prelude::error!("QST4 registration failed");
        return;
    }
 if !powder::bind() {
  forge::log::prelude::error!("Lunastra particle release service unavailable");
  return;
 }
 if let Err(e)=frontier::register_port(&PORT){forge::log::prelude::error!("Lunastra: {e:?}");}
 else {
  if !install_heat(){forge::log::prelude::error!("Lunastra heat exit unavailable at 6A2F8");return}
  if !bgm::bind() { return; }
  REGISTERED.store(true, Ordering::Release);
  forge::log::prelude::info!("Lunastra Test-005 em117_00 registered");
 }
}
#[forge::entry]
fn start(){mhgu_sdk::stage::when_ready(bind_stage);monster::when_ready(bind);}

// Match the stage provider exactly. StageRegistry accepts equal definitions.
extern "C" fn bind_stage() {
    if let Some(manager)=mhgu_sdk::stage::StageManager::current() {
        let mut names=[Some(c"Tower Summit");9]; names[7]=Some(c"古塔之顶");names[8]=Some(c"古塔之顶");
        if let Err(error)=manager.register(mhgu_sdk::stage::MapId(54),2,names) {
            forge::log::prelude::error!("Lunastra tower: {error:?}");
            return;
        } else {
            MAP_READY.store(true, Ordering::Release);
        }
    }
}


