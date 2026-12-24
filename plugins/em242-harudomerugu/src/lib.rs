#![no_std]
extern crate alloc;

use alloc::collections::BTreeMap;

use mhgu_sdk::{
    combat::collision::{hurt::MonsterSpawn, scene_frames},
    geometry::Angle,
    monster::{
        self, ActionId, BehaviorEvent, MonsterDefinition, MonsterEntity,
        behavior::BehaviorHooks,
        context::MonsterContext,
        species::{SpeciesDefinition, SpeciesIcon, SpeciesName},
    },
    scene::random_u32,
    sound::Bank,
    stage,
    sync::Shared,
};

#[allow(dead_code, unused_imports)]
#[path = "../../field/em242_00.bindings.rs"]
pub(crate) mod port;
use port::*;
static SPECIES: SpeciesDefinition = SpeciesDefinition {
    alerts_hunters: Some(true),
    on_create: Some(created),
    ..SpeciesDefinition::custom(
        port::SPECIES,
        RESOURCES,
        SpeciesName::Localized([
            Some(c"司銀龍"),
            Some(c"Harudomerugu"),
            None,
            None,
            None,
            None,
            None,
            Some(c"司銀龍"),
            Some(c"司银龙"),
        ]),
        SpeciesIcon::Texture {
            code: 10140,
            path: c"GUI\\frontier\\species\\em242_00",
        },
    )
};

static HOOKS: BehaviorHooks = BehaviorHooks {
    on_spawn: Some(spawned), on_event: Some(event),
    on_action_tick: Some(tick),
    ..BehaviorHooks::EMPTY
};

static RULES: monster::ailments::AilmentRules = monster::ailments::AilmentRules {
    allow_capture: false,
    ..mhfz_sdk::monster::EMD_AILMENTS
};

static DEFINITION: MonsterDefinition = MonsterDefinition {
    entities: &[MonsterEntity {
        ailments: Some(&RULES),
        hooks: Some(&HOOKS),
        directions: Some(&ATTACK_DIRECTIONS),
        attack_rate_bonus: Some(rage_bonus),
        on_damage_queued: Some(damaged),
        on_damage_credit: Some(credit),
        ..MonsterEntity::new(&SPECIES)
    }],
    on_destroy: Some(destroyed),
};

pub(crate) static BASE: Bank = Bank::new(SOUND_BASE);
static STATES: Shared<BTreeMap<u16, Instance>> = Shared::new(BTreeMap::new());
#[derive(Default)]
pub(crate) struct Instance {
    spawn: Option<MonsterSpawn>,
    actor: u32,
    pub(crate) rage: u16, thresholds:[u8;6],
    pub(crate) last_position: Option<[f32; 3]>,
    pub(crate) wall_reports: u8,
    pub(crate) tracking: Tracking,
    pub(crate) controller: Controller,
}
pub(crate) fn state<R>(ctx: &MonsterContext<'_>, f: impl FnOnce(&mut Instance) -> R) -> R {
    STATES.with(|all| {
        let spawn = ctx.spawn();
        let s = all.entry(spawn.set_id).or_default();
        if s.actor != ctx.actor_address() || s.spawn != Some(spawn) {
            *s = Instance {
                actor: ctx.actor_address(),
                spawn: Some(spawn),
                ..Default::default()
            };
        }
        f(s)
    })
}
pub(crate) struct Target;
impl Targeting for Target {
    const PERCEPTION: Perception = Perception {
        close_range: 400.0,
        missing_timer: 0.0,
    };
    fn with_tracking<R>(ctx: &MonsterContext<'_>, f: impl FnOnce(&mut Tracking) -> R) -> R {
        state(ctx, |s| f(&mut s.tracking))
    }
}
extern "C" fn credit(ctx: &MonsterContext<'_>, slot: u8) {
    if slot < 4 {
        state(ctx, |s| s.tracking.credit_hit(slot));
    }
}

extern "C" fn damaged(ctx: &MonsterContext<'_>, _: u8, amount: i32) {
    let (hp, max) = ctx.health();
    if max > 0 && hp > 0 && amount > 0 && !ctx.is_enraged() {
        let i = (10 - (10 * u64::from(hp.min(max)) / u64::from(max)) as usize).min(10);
        state(ctx, |s| {
            s.rage = s.rage.saturating_add((amount as f32 * port::RAGE.4[i]) as u16).min(port::RAGE.0);
        });
    }
}

// Same SDK service as em111. C0528 freshly calculated the base rate.
// DTT +34 == 1: GU 57740 did not create the optional +140 multiplier row.
extern "C" fn rage_bonus(ctx:&MonsterContext<'_>)->f32 {
    if ctx.is_enraged(){ctx.attack_rate()*(RAGE.3-1.)}else{0.}
}

#[allow(dead_code)] mod tracking;
use tracking::{Perception, Targeting, Tracking};

include!("mot.rs");
include!("passage.rs");
mod particle;
mod combat;
mod score;
mod pac;
mod light;
mod root_speed;
mod native;
use mhgu_sdk::{stage::{MapId, StageManager},particle::Anchor};
// FZ 81B04C50 runs 81B03986 after both movement and 81B04152.
// The source counter (81730260) advances outside rage and across motion changes.
// 81B03C8C and 81E0B598 use identical 16-node lists; checked at build time.
fn hunter_mark(h:&mhgu_sdk::hunter::Hunter)->Option<particle::Effect>{
    let parent=h.character().particle_parent()?;
    let joint=SILVER_HUNTER_BONES[(unsafe{random_u32()}&15) as usize];
    particle::Effect::new(FX_1172_10,Anchor::Joint{parent,joint,offset:None})
}
#[derive(Default)]
struct SilverAura {
    remainder:f32,
    ticks:u16,
    marks:alloc::vec::Vec<(particle::Effect,f32)>,
}
impl SilverAura {
    // +1040 == 2 excludes these motion windows. The blend may still
    // be sampling an old layer, so use the controller's accepted playhead.
    fn suspended(clip:u16,t:f32)->bool {
        match clip {
            131=>true,                      // 81B07B4E, released on 132
            133=>(82.0..414.0).contains(&t),// 81B0825C / 81B08278
            134=>t>=76.,                    // 81B084D8, released on 155
            145=>(144.0..350.0).contains(&t),// 81B08438 / 81B08454
            150=>t>=138.,                   // 81B08760, continues into 156
            156=>t<264.,                    // 81B08830 / 81B08868
            _=>false
        }
    }
    // 81730260: one wrapping global source count, two bank frames per tick.
    fn advance(&mut self,dt:f32)->(u16,u32){
        self.remainder+=dt;
        let elapsed=(self.remainder*0.5) as u32;
        self.remainder-=2.*elapsed as f32;
        let before=self.ticks;
        self.ticks=before.wrapping_add(elapsed as u16);
        (before,elapsed)
    }
    fn update(&mut self,ctx:&MonsterContext<'_>,a:ActionId,clip:u16,frame:f32,dt:f32,(before,elapsed):(u16,u32)) {
        let live=ctx.locally_owned() && ctx.in_active_area() && a.group!=11 && ctx.health().0>0;
        if !live {self.marks.clear();}
        else {self.marks.retain_mut(|(_,left)|{*left-=dt;*left>0.});}
        if elapsed==0 || !live || !ctx.is_enraged() || Self::suspended(clip,frame)
            || ctx.ailment_frames()>0. || ctx.trap_frames()>0. {return;}
        // Both events use the same visibility, range and invulnerability test.
        // 81B03BC6 uses abs(Y); 8171B126 clears the Y term before measuring XZ.
        for step in 1..=elapsed {
            let tick=before.wrapping_add(step as u16);
            if tick%45==0 {BASE.play_monster_at(ctx,16,ctx.simulation_position());}
            if tick%5!=0 && tick%26!=0 {continue;}
            let Some(h)= (unsafe {mhgu_sdk::hunter::Hunter::local()}) else {return;};
            if !h.is_quest() || h.area()!=ctx.character().area() || !h.in_displayed_area()
                || unsafe{!h.is_alive() || h.evade_invulnerability_remaining()>0.} {continue;}
            let [x,y,z]=h.character().position();
            let [mx,my,mz]=ctx.simulation_position();
            if !((y-my).abs()<=200. && (x-mx)*(x-mx)+(z-mz)*(z-mz)<=750.*750.) {continue;}
            if tick%26==0 {BASE.play_monster_at(ctx,61,ctx.simulation_position());}
            if tick%5!=0 {continue;}
            if tick%15==0 {
                // 81B03CD4 -> 8183F288(h,1,0); SDK -> GU 2F4930(h,-1).
                unsafe{h.deal_environment_damage(1);}
                if unsafe{!h.is_alive()} {self.marks.clear();return;}
            }
            // 81B03C8C: row 9 is a 10-tick hunter attachment, never an HDE.
            let left=20.-(self.remainder+2.*(elapsed-step) as f32);
            if left>0. && let Some(fx)=hunter_mark(&h){self.marks.push((fx,left));}
        }
    }
}
// Only aggregate actual callback samples around the two airborne attacks.
// Model matrices are from the last evaluated pose. Do not equate them
// with the simulation coordinates GU A8138 will consume on this update.
#[derive(Default)]
struct FlightPeak {
    last:Option<[f32;3]>, max2:f32, record:[i32;6],
}
impl FlightPeak {
    fn sample(&mut self,p:[f32;3],clip:u16,frame:f32,dt:f32) {
        let Some(old)=self.last.replace(p) else{return;};
        let [x,y,z]=core::array::from_fn(|i|p[i]-old[i]);
        let d2=x*x+y*y+z*z;
        if d2>self.max2 {
            self.max2=d2;
            self.record=[clip as i32,frame as i32,(dt*100.) as i32,x as i32,y as i32,z as i32];
        }
    }
}
#[derive(Default)]
struct FlightReport {
    first:u16, written:u8, sim:FlightPeak, body:FlightPeak,
}
impl FlightReport {
    fn update(&mut self,ctx:&MonsterContext<'_>,clip:u16,frame:f32,dt:f32){
        if self.written>=4 {return;}
        if !ctx.in_active_area() || !ctx.locally_owned() {
            self.first=0;
            return;
        }
        if self.first==0 {
            if !matches!(clip,134|150|156){return;}
            self.first=if clip==134 {134}else{150};
            self.sim=FlightPeak::default();
            self.body=FlightPeak::default();
        }
        self.sim.sample(ctx.simulation_position(),clip,frame,dt);
        if let Some(m)=ctx.character().joint_transform(2){
            self.body.sample([m[12],m[13],m[14]],clip,frame,dt);
        }else{self.body.last=None;}
        let keep=if self.first==134 {clip==134 || (clip==155 && frame<8.)}
                 else {clip==150 || (clip==156 && frame<272.)};
        if !keep {
            forge::log::prelude::info!("em242 flight {} end={} sim={:?} joint2={:?}",
                self.first,clip,self.sim.record,self.body.record);
            self.written+=1;
            self.first=0;
        }
    }
}
#[derive(Default)]
pub(crate) struct Controller {
    death_motion:Option<u16>, settled:bool,
    aura:SilverAura, pub(crate) trip:Passage,
    dive_floor:f32, flight:FlightReport,
    previous_pose:Option<(u16,f32,[f32;3],u16)>, pose_notes:u8,
    parents:pac::Parents, action: Option<ActionId>,combat:combat::Combat,
    decisions:u8, turn:Angle,delta:i16,milestone:usize,backstep:bool,pub(crate) spiral:Option<Spiral>,repeat:u16,
    broken:u16,exposed:u16, morph:u8, morph_wait:f32,silver:[f32;6],
    pub(crate) clip:u16, pub(crate) packed:u16, pub(crate) outgoing_clip:u16,
    pub(crate) outgoing:Option<native::BlendRoot>, pub(crate) native_left:f32, pub(crate) motion_rate:f32,
    last:f32, rest:&'static [u16],
}
// 82C56398[18] -> 82C562EC. 82 03 n selects a script, not vtable[150+n].
fn chain(id:u8)->Option<&'static [u16]> {
    Some(match id {
        1=>&[133], // 82620708: turn 1:1 then group 3 request 2
        2=>&[131,132],
        3=>&[135],4=>&[137],5=>&[136,157,158],6=>&[144],7=>&[145],
        8=>&[134,155],9=>&[138],10=>&[139],11=>&[141],12=>&[142],
        13=>&[148,149],14=>&[150,156],15=>&[151],16=>&[153],17=>&[21,24],
        _=>return None,
    })
}
unsafe extern "C" fn event(ctx:&mut MonsterContext<'_>,e:BehaviorEvent){
    if let BehaviorEvent::PartThresholdCrossed{part}=e {
        state(ctx,|s|if let Some(n)=s.thresholds.get_mut(part as usize){*n=n.saturating_add(1)});
    }
}
fn skin(ctx:&mut MonsterContext<'_>,mask:u16) {
    // Hide outgoing draws first. There are more than 32 draw groups.
    for visible in [false,true] {
        for &(g,phase,need,hide) in BODY_GROUPS {
            let show=phase&1!=0 && mask&need==need && mask&hide==0;
            if visible==show && ctx.character().draw_group_visible(g)!=show {
                ctx.set_draw_group_visible(g,show);
            }
        }
    }
}
use mhgu_sdk::geometry::Bearing;
const HUB:[f32;3]=[266.,9.5,1559.];
fn radial(ctx:&MonsterContext<'_>)->Bearing{
    let p=ctx.simulation_position();
    Bearing::between_xz((HUB[0],HUB[2]),(p[0],p[2]))
}
pub(crate) struct Spiral {
    r:f32, theta:f32, y:f32, vy:f32, clock:f32, pulse:u8, extra:u8,
    pose:[f32;3], yaw:Angle, landed:bool, first:bool
}
impl Spiral {
 fn begin(ctx:&MonsterContext<'_>)->Self {
    // GU keeps the displacement of clip 131. Use its live endpoint in the
    // same hub frame; reconstructing the old angle would undo that motion.
    let b=radial(ctx);
    Self{r:b.distance,theta:b.yaw.radians(),y:5.,vy:750.,clock:0.,pulse:0,extra:0,
         pose:ctx.simulation_position(),yaw:Angle::from_units(ctx.yaw()),landed:false,first:true}
 }
 // Preview the next 81B07B4E sample without modifying the source clock,
 // radius, velocity or pulse counters. The start is always the last full sample.
 fn next_pose(&self,ctx:&MonsterContext<'_>)->([f32;3],Angle,bool) {
    // No angular travel on the first source sample. Quantizing atan2 then
    // taking a bearing from that round-trip error can flip the actor yaw.
    let mut p=if self.first {self.pose} else {
        mhgu_sdk::geometry::world_offset(HUB,Angle::from_radians(self.theta),[0.,0.,self.r])
    };
    let mut yaw=self.yaw;
    if self.r>=1500. {
        let d=Bearing::between_xz((self.pose[0],self.pose[2]),(p[0],p[2]));
        if d.distance>0. {yaw=d.yaw;}
        p[1]=self.y;
    }else{
        if self.r<=10. {
            let floor=ctx.character().floor_at(p).unwrap_or(HUB[1]);
            if self.y<=floor {p[1]=floor;return (p,yaw,true);}
        }
        p[1]=self.y+self.vy;
    }
    (p,yaw,false)
 }
 fn update(&mut self,ctx:&mut MonsterContext<'_>,combat:&mut combat::Combat,dt:f32,tick:u16)->bool {
    let mut pending=dt;
    self.clock+=dt;
    if self.landed {
        ctx.set_simulation_position(self.pose);ctx.set_yaw(self.yaw);
        return self.clock>=2.;
    }
    while self.clock>=2. {
        self.clock-=2.;
        let (p,yaw,landed)=self.next_pose(ctx);
        self.first=false;self.pose=p;self.yaw=yaw;
        ctx.set_simulation_position(p);ctx.set_yaw(yaw);
        if landed {
            combat.follow(ctx,pending-self.clock);
            combat.land();
            combat.voice(64,p);
            self.landed=true;
            unsafe {EFFECTS.emit(FX_1170_2,Anchor::World(p,ctx.yaw()));}
            return false;
        }
        let airborne=self.r<1500.;
        let now=tick.wrapping_sub((self.clock*0.5) as u16);
        if !airborne && now%30==0 {combat.voice(63,p);}
        self.r-=10.;
        if !airborne && self.r<1500. {combat.voice(29,p);}
        if airborne {
            self.y=p[1];
            self.vy-=80.;
            self.r-=100.;
        }
        if airborne || self.r>=1500. {self.theta+=(5.+(5000.-self.r).max(0.)/300.).to_radians();}
        if self.pulse==0 {
            combat.silver(ctx,self.clock,false);
            self.pulse=12;
        }
        self.pulse-=1;
        if self.r<1500. {
            if self.extra==0 {combat.silver(ctx,self.clock,true);self.extra=12;}
            self.extra-=1;
        }
        combat.follow(ctx,(pending-self.clock).max(0.));
        pending=self.clock;
    }
    // Sample the GU frame along the same swept segment, including the short
    // arc across yaw rollover. Never integrate this partial pose back into FZ.
    if self.clock>0. {
        let (end,yaw,_)=self.next_pose(ctx);
        let f=self.clock*0.5;
        let turn=yaw.units().wrapping_sub(self.yaw.units()) as i16;
        ctx.set_yaw(self.yaw.offset((turn as f32*f) as i32));
        ctx.set_simulation_position(core::array::from_fn(|i| self.pose[i]+(end[i]-self.pose[i])*f));
        combat.follow(ctx,pending);
    }
    false
 }
}
impl Controller {
    // +162 goes from 3 (coated) down to 0. Preserve the intermediate
    // object and direction across motion changes, independently of hit zones.
    fn display(&self,ctx:&mut MonsterContext<'_>){
        let phase=match self.morph {
            1=>512|4096|16384,
            2=>512|8192|if self.exposed&8==0 {4096} else {0},
            3=>512,
            _=>0
        };
        let rage=if ctx.is_enraged(){32768}else{0};
        skin(ctx,self.broken|((self.exposed&!8)<<6)|phase|rage);
    }
    fn parts(&mut self,ctx:&mut MonsterContext<'_>,c:u16,from:f32,to:f32,dt:f32) {
        let counts=state(ctx,|s|s.thresholds);
        if ctx.locally_owned(){
            for &(part,threshold,bit) in BREAKS{
                if counts[part as usize].max(ctx.part_break_state(part))>=threshold && self.broken&bit==0 {
                    self.broken|=bit;
                    ctx.mark_broken_parts(bit);
                    ctx.report_part_break_reward(bit.trailing_zeros() as u8);
                }
            }
        }
        let opt=&EMD[c as usize];
        let [start,end,ttl,_]=opt.floats;
        let mut off=0u16;
        for (i,timer) in self.silver.iter_mut().enumerate() {
            if *timer>0. && ctx.ailment_frames()<=0. {*timer-=dt;}
            if opt.shorts[0]&(1<<i)!=0 {
                if start>0. && from<start && to>=start {
                    *timer=if ttl>0.{2.*ttl}else{2.*(((MOT[c as usize].0 as f32-to)*0.5) as u16) as f32};
                }
                if end>0. && from<end && to>=end {*timer=0.;}
            }
            if *timer>0. {off|=1<<i;}
        }
        if end>0. && from<end && to>=end {self.combat.recover(ctx,c);}
        if (off^self.exposed)&8!=0 {self.morph_wait=0.;} else {self.morph_wait-=dt;}
        let goal=if off&8!=0 {3}else{0};
        while self.morph!=goal && self.morph_wait<=0. {
            if goal==3 {self.morph+=1;}else{self.morph-=1;}
            self.morph_wait+=2.;
        }
        if self.morph==goal {self.morph_wait=0.;}
        if off!=self.exposed {
            ctx.reset_hit_zones();
            for (zone,required) in [1,63,8,16,2,32,4].into_iter().enumerate(){
                if off&required==required {ctx.set_hit_zone(zone as u8,zone as u8);}
            }
            self.exposed=off;
        }
        self.display(ctx);
    }
    fn run(&mut self,ctx:&mut MonsterContext<'_>,seq:&'static [u16]){
        self.single(ctx,seq[0]);
        self.rest=&seq[1..];
    }
    fn single(&mut self,ctx:&mut MonsterContext<'_>,clip:u16){
        self.combat.clip_end(ctx);
        ctx.close_attacks();
        let blend=if self.clip==0||self.clip==clip {0.} else {MOT[clip as usize].1 as f32};
        self.outgoing=(blend>0. && self.clip!=0 && self.packed!=u16::MAX
            && ctx.character().packed_motion()==self.packed)
            .then(||native::BlendRoot::capture(ctx));
        self.outgoing_clip=self.clip;
        // 81B08490 stores +1800 before playing 134. Its +176 stays
        // at that height even when the motion's body bone climbs.
        if clip==134 {self.dive_floor=ctx.ground_height();}
        ctx.play_clip_blended(clip,0,blend);
        self.packed=ctx.character().packed_motion();
        self.native_left=ctx.character().motion_frame().blend.max(0.);
        if blend==0. {native::BlendRoot::clear(ctx);}
        if clip==68 {self.death_motion=Some(self.packed);}
        self.clip=clip; self.last=-1.; self.rest=&[];
    }
    fn cues(&mut self,ctx:&mut MonsterContext<'_>,c:u16,t:f32,rate:f32){
            for row in motion_effects(c) {
                let f=row.frame as f32;
                if self.last<f && f<=t {
                    self.parents.spawn(ctx,(row.frame,row.route,row.joint as i16,row.offset,row.flags),true,(t-f)/rate);
                }
            }
            for &cue in motion_sounds(c) {
                let f=cue.0 as f32;
                if self.last<f && f<=t && !cue.1 { mhfz_sdk::sound::play_monster_event(ctx,cue,&BASE,&BASE); }
            }
    }
    fn next(&mut self,ctx:&mut MonsterContext<'_>){
        let alert=ctx.in_active_area() && state(ctx,|s|s.tracking.has_recognized_hunter());
        if self.depart(ctx,alert){return;}
        if !ctx.in_active_area() || !ctx.locally_owned() {
            self.run(ctx,&[1]);return;
        }
        if !alert {self.run(ctx,&[1]);return;}
        if ctx.character().area()==3 && [0.80,0.50,0.25,0.05].get(self.milestone).is_some_and(|&x|ctx.health_ratio()<=x) {
            self.milestone+=1;
            self.backstep=true;
            self.run(ctx,&[25,26,25,26]);return;
        }
        let Some((t,height))=Target::choose(ctx) else {self.run(ctx,&[1]);return};
        let dist2=t.distance*t.distance+height*height;
        let band=LIMITS.partition_point(|d| dist2>*d * *d);
        let list=&BANDS[usize::from(ctx.is_enraged())][band];
        let n=((unsafe{random_u32()}&0xffff)*32)>>16;
        let slot=list[n as usize];
        let Some(seq)=chain(slot) else {self.run(ctx,&[1]);return};
        if self.decisions<16 {
            self.decisions+=1;
            forge::log::prelude::info!("em242 ai #{} target={:?} xz={} dy={} delta={} table={} band={} roll={} slot={}",
                self.decisions,ctx.primary_hunter(),t.distance as i32,height as i32,
                Angle::from_units(ctx.yaw()).delta_to(t.yaw),if ctx.is_enraged(){152}else{151},band,n,slot);
        }
        if matches!(slot,12|13|15){self.run(ctx,seq);return;}
        self.turn=Angle::from_units(ctx.yaw());
        self.delta=self.turn.delta_to(t.yaw);
        let turn=if self.delta.unsigned_abs()<=0x2aab {7}else if self.delta>0 {8}else{9};
        self.run(ctx,match turn{7=>&[7],8=>&[8],_=>&[9]});
        self.rest=seq;
    }
    // Diagnostic only. Peak decoded ground travel is 147.x/clip frame.
    // Include the 134 callback's 100 per source tick, and one interval
    // of sampling tolerance. Never alter the pose or the motion clock.
    fn note_discontinuity(&mut self,ctx:&MonsterContext<'_>,dt:f32){
        if self.pose_notes>=4 {return;}
        if !ctx.in_active_area() || !ctx.locally_owned() {
            self.previous_pose=None;
            return;
        }
        let now=ctx.simulation_position();
        let yaw=ctx.yaw();
        let Some((before,frame,old,dir))=self.previous_pose.replace((self.clip,self.last,now,yaw))else{return;};
        if self.spiral.is_some(){return;}
        let [x,y,z]=core::array::from_fn(|i|now[i]-old[i]);
        let speed=148.*RAGE.2.max(1.)+if before==134 || self.clip==134 {50.}else{0.};
        let limit=speed*(dt+1.);
        let turn=yaw.wrapping_sub(dir) as i16;
        if x*x+y*y+z*z>limit*limit || turn.unsigned_abs()>0x4000 {
            self.pose_notes+=1;
            forge::log::prelude::info!("em242 pose {}@{} -> {}@{} dt100={} delta=({},{},{}) yaw={} blend100={}",
                before,frame as i32,self.clip,self.last as i32,(dt*100.) as i32,x as i32,y as i32,z as i32,
                turn,(ctx.character().motion_frame().blend*100.) as i32);
        }
    }
    fn flight_step(ctx:&mut MonsterContext<'_>,clip:u16,ticks:f32){
        use mhgu_sdk::geometry::world_offset;
        let start=ctx.simulation_position();
        let heading=Angle::from_units(ctx.yaw());
        // 81B08D3A / 81D96E82: the 150 probe precedes +100 XZ.
        // 81B0B54A..81B0B624: the other attack tests -100, then
        // accepts only a level or lower floor. Preserve Y on both.
        let forward=clip==134;
        let offset=if forward {100.}else{-100.};
        let span=ticks.max(1.);
        let probe=world_offset(start,heading,[0.,0.,offset*span+if forward {50.}else{0.}]);
        if ctx.terrain_blocks_path(start,probe)!=Some(false){return;}
        if !forward {
            let Some(y)=ctx.character().floor_at(probe) else{return;};
            if y>ctx.ground_height(){return;}
        }
        let mut next=world_offset(start,heading,[0.,0.,offset*ticks]);
        next[1]=start[1];
        ctx.set_simulation_position(next);
    }
    fn step(&mut self,ctx:&mut MonsterContext<'_>,a:ActionId,dt:f32,seen:bool) {
        if ctx.in_active_area(){self.parents.update(ctx,true,dt);}else{self.parents.clear();}
        if !ctx.in_active_area() || a.group==11 || !ctx.locally_owned(){self.combat.clear(ctx);}else{self.combat.advance(ctx,dt);}
        let entering=ctx.take_action_entry() || self.action!=Some(a);
        let from_reaction=self.action.is_some_and(|last|last.group==10);
        // Keep the real terminal layer when GU advances the slain phase.
        if a.group==11 && self.death_motion.is_some() {
            if self.settled {return;}
        } else if a.group!=11 {
            self.settled=false;
            self.death_motion=None;
        }
        let owned=ctx.locally_owned();
        let interrupt=matches!(a.group,10|11) || ctx.health().0==0;
        if owned && ctx.health().0>0 {
            self.trip.clock(dt*0.5,seen);
        }
        if self.trip.moving() && owned {
            if !interrupt {
                self.action=Some(a);
                self.fly(ctx,dt);
                return;
            }
            self.finish_trip(ctx,true);
            self.action=None;
        }
        if (entering || self.action.is_none()) && self.death_motion.is_none() {
            self.action=Some(a);self.combat.interrupt(ctx);
            if a.group==11 {self.parents.clear();}
            self.backstep=false;self.repeat=0;
            if self.spiral.take().is_some() {
                let mut p=ctx.simulation_position();p[1]=ctx.character().floor_at(p).unwrap_or(HUB[1]);
                ctx.set_simulation_position(p);
            }
            self.display(ctx);
            // A scheduled transition out of group 10 used to force an extra
            // 89-frame idle before returning to the ordinary HC decision.
            if from_reaction && !interrupt && owned && ctx.in_active_area()
                && ctx.ailment_frames()<=0. && ctx.trap_frames()<=0. {
                self.next(ctx);return;
            }
            self.run(ctx,match a.group {
                11=>&[68],
                10=>match ctx.break_reaction_part(){0=>&[61],_=>&[62]},
                _=>&[1],
            });
            return;
        }
        // Off-area poses need not finish on GU. Keep the idle departure clock live.
        if owned && !interrupt && self.clip==1 && self.rest.is_empty() && self.trip.due(false) {
            let alert=ctx.in_active_area() && state(ctx,|s|s.tracking.has_recognized_hunter());
            if self.depart(ctx,alert){return;}
        }
        let c=self.clip;
        let layer=ctx.character().motion_frame();
        let t=layer.frame;
        if !ctx.in_active_area() || !ctx.locally_owned() {
            if self.spiral.take().is_some(){
                let mut p=ctx.simulation_position();
                p[1]=ctx.character().floor_at(p).unwrap_or(HUB[1]);
                ctx.set_simulation_position(p);
            }
            if !matches!(a.group,10|11) && c!=1 {
                self.backstep=false; self.repeat=0;
                self.run(ctx,&[1]);return;
            }
        }
        // During a GU blend the sampled layer may still belong to the previous clip.
        // Retain time-based recovery but do not consume new clip keys from it.
        let bound=self.packed!=u16::MAX && ctx.character().packed_motion()==self.packed;
        let blending=!bound || (layer.blend>0. && !layer.ended);
        if ctx.in_active_area(){self.parts(ctx,c,self.last,if blending{self.last}else{t},dt);}
        if let Some(s)=self.spiral.as_mut(){
            if s.update(ctx,&mut self.combat,dt,self.aura.ticks){
                self.spiral=None;
                self.combat.finish_roll(ctx);
                self.run(ctx,&[132]);
            }
            return;
        }
        if c==131 {self.combat.follow(ctx,dt);}
        if a.group==10 && c==1 && ctx.ailment_frames()<=0. {
            ctx.finish_timed_ailment();ctx.schedule_emc();return;
        }
        if matches!(c,7..=9) && Target::current(ctx).is_none() {
            self.rest=&[];
        }
        if ctx.in_active_area() && ctx.locally_owned() && !matches!(a.group,10|11) {
            let floor=match c {
                134=>Some(self.dive_floor),
                // 81B08728 / 81B0881E: airborne flag 2 enforces a
                // lower bound only. No such constraint after 156@264.
                150 if t>=138.=>Some(ctx.ground_height()),
                156 if t<264.=>Some(ctx.ground_height()),
                _=>None,
            };
            if let Some(y)=floor {
                let mut p=ctx.simulation_position();
                if c==134 || p[1]<y {
                    p[1]=y;
                    ctx.set_simulation_position(p);
                }
            }
        }
        if blending {return;}
        let rate=if ctx.is_enraged() && !matches!(a.group,10|11) {RAGE.2}else{1.};
        if ctx.in_active_area() {
            if ctx.locally_owned() && !matches!(a.group,10|11) {
                if matches!(c,7..=9) && !self.rest.is_empty() && t>=16. {
                    ctx.set_yaw(self.turn.offset((self.delta as f32*((t-16.)/38.).min(1.)) as i32));
                }
                // 81C5B83C is called by the motion callbacks, independently of turn 1:1.
                // 8173331C: >= threshold, 81D9711C: half-open range.
                let steer=match c {
                    133=>Some((130.,260.,0x38e)),
                    134=>Some((330.,379.,0x333)),
                    136=>Some((66.,82.,0x222)),
                    157=>Some((6.,28.,0x222)),
                    158=>Some((24.,66.,0x222)),
                    141=>Some((100.,160.,0x222)),
                    156=>Some((18.,80.,0xe39)),
                    _=>None
                };
                if let Some((lo,hi,step))=steer {
                    // The callback and the LMT root are independent. Do not
                    // pay back an entire skipped pose interval on one update.
                    let elapsed=|a:f32,b:f32| {
                        let start=self.last.max(a);
                        let end=t.min(b);
                        let span=(end-start).max(0.)/rate;
                        (if matches!(c,134|156){span.min(dt)}else{span})*0.5
                    };
                    let ticks=elapsed(lo,hi);
                    if ticks>0. {
                        if let Some(target)=Target::current(ctx) {
                            ctx.set_yaw(Angle::from_units(ctx.yaw()).step_toward(target.yaw,(step as f32*ticks) as u16));
                        }
                        if matches!(c,134|156) {
                            let moving=if c==134 {ticks} else {elapsed(56.,80.)};
                            if moving>0. {Self::flight_step(ctx,c,moving);}
                        }
                    }
                }
                self.combat.events(ctx,c,self.last,t,rate);
            }
            self.cues(ctx,c,t,rate);
        }
        self.last=t;
        let end=match c {136=>116.,157=>58.,150=>196.,_=>MOT[c as usize].0 as f32};
        if !layer.ended && t<end {return;}
        if c==131 {
            // 81B07B4E state 1 enters 2 and checks the shared pulse immediately.
            let mut s=Spiral::begin(ctx);
            self.combat.roll_start(ctx);
            self.combat.voice(28,ctx.simulation_position());
            self.combat.silver(ctx,0.,false);
            s.pulse=11;
            self.spiral=Some(s);
            return;
        }
        if c==21 && self.repeat>1 {
            self.repeat-=1;
            self.run(ctx,&[21,24]);return;
        }
        if !self.rest.is_empty() {
            let mut seq=self.rest;
            if seq[0]==139 && Target::current(ctx).is_some_and(|t|t.yaw.units().wrapping_sub(ctx.yaw())>0x8000) {seq=&[140];}
            if seq[0]==21 {
                self.repeat=Target::current(ctx).map_or(1,|t|((t.distance/2000.) as u16).max(1));
            }
            self.run(ctx,seq);return;
        }
        if self.backstep {
            self.backstep=false;
            if ctx.in_active_area() && ctx.character().area()==3 && ctx.hunters_in_area().iter().any(Option::is_some) && radial(ctx).distance>=3500. {
                self.run(ctx,chain(2).unwrap());return;
            }
        }
        match a.group {
            11=>{
                let bound=self.death_motion.is_some_and(|m|m!=u16::MAX && ctx.character().packed_motion()==m);
                if c==68 && bound && layer.ended {
                    self.settled=true;
                    self.parents.clear();
                }
            },
            10=>{if ctx.ailment_frames()>0. {self.run(ctx,&[1]);} else {ctx.finish_timed_ailment();ctx.schedule_emc();}},
            _=>self.next(ctx)
        }
    }
}
unsafe extern "C" fn tick(ctx:&mut MonsterContext<'_>,a:ActionId) {
    let dt=scene_frames();
    light::apply();
    let mut seen=false;
    if ctx.locally_owned() && ctx.health().0>0 {
        seen=Target::update(ctx,dt)!=0 && ctx.in_active_area();
        if !ctx.is_enraged() && state(ctx,|s|s.rage>=RAGE.0) && ctx.start_enrage(2.*RAGE.1 as f32) {
            state(ctx,|s|s.rage=0);
        }
    }
    let mut c=state(ctx,|s|core::mem::take(&mut s.controller));
    let span=c.aura.advance(dt);
    c.combat.set_phase(c.aura.ticks,c.aura.remainder);
    c.step(ctx,a,dt,seen);
    score::update(ctx,a.group==11);
    if !c.trip.moving(){c.note_discontinuity(ctx,dt);}
    c.flight.update(ctx,c.clip,c.last,dt);
    c.combat.finish_sounds(ctx);
    if !c.trip.moving(){c.aura.update(ctx,a,c.clip,c.last,dt,span);}
    c.motion_rate=if !c.trip.moving() && ctx.is_enraged() && !matches!(a.group,10|11) {RAGE.2}else{1.};
    ctx.set_motion_speed(c.motion_rate);
    // 53A0F8 rescales the native clock without updating GU 72170's outgoing velocity (+5072).
    if c.native_left>0. {
        c.native_left=ctx.character().motion_frame().blend.max(0.);
        if c.native_left>0. && c.packed!=u16::MAX
            && ctx.character().packed_motion()==c.packed
            && let Some(root)=&c.outgoing
        {
            root.apply(ctx,c.motion_rate);
        }
    }
    let anchor=(ctx.locally_owned() && ctx.in_active_area() && !c.trip.moving()
        && c.spiral.is_none() && a.group!=11).then(||ctx.simulation_position());
    let corpse=a.group==11 && c.settled;
    state(ctx,|s|{s.last_position=anchor;s.controller=c;});
    if corpse {
        // A5334 resets both gates. 17CEC8 reads hunter contact separately.
        let st=unsafe{*((ctx.actor_address()+5160) as *const u32)};
        if st!=0 {
            unsafe{((st+0x528) as *mut u8).write(1);}
            ctx.suppress_monster_push();
        }
        // SDK checks phase, native end, existing gather point and hunt kind.
        // Never touch the actor again after the native body-point callback.
        ctx.finish_slain_motion();
    }
}
extern "C" fn destroyed(actor:u32){score::clear(actor);STATES.with(|m|m.retain(|_,s|s.actor!=actor));
}
extern "C" fn created(ctx:&mut MonsterContext<'_>){
    destroyed(ctx.actor_address());
    native::install_vtable(ctx);
    unsafe { BASE.preload(); }
}
unsafe extern "C" fn spawned(ctx:&mut MonsterContext<'_>){state(ctx,|_|());}
extern "C" fn map(){
    if let Some(stage)=StageManager::current() {
        if let Err(e)=stage.register(MapId(76),4,[Some(c"迎撃拠点"),Some(c"Interception Base"),None,None,None,None,None,Some(c"迎擊據點"),Some(c"迎击据点")]) {
            forge::log::prelude::error!("register m76: {e:?}");
        }
    }
}
extern "C" fn bind(){if let Err(e)=monster::register(&DEFINITION){forge::log::prelude::error!("register em242: {e:?}");}else{native::install_sweep_model();score::register();}}
#[forge::entry]
fn start(){stage::when_ready(map);monster::when_ready(bind);}
