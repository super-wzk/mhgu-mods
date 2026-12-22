//! Normal 23424. Legacy projectile approximations remain outside the verified routes.
//! 0x810776DA chooses banks by phase. 1286 is independent of that switch.

use alloc::vec::Vec;
use mhfz_sdk::effects::ChildClock;
use mhgu_sdk::{
    geometry::{Angle, Bearing, world_offset},
    monster::{context::MonsterContext, world::WorldAttack},
    particle::{Anchor, transform_offset},
};

use crate::{
    BASE,
    frontier_reaction::{self, SpecialKind},
    native,
    particle::Effect,
    port::*,
};


struct Pulses {
    route: usize,
    clock: ChildClock,
    elapsed:f32,
    anchor:[f32;3],
    facing:u16,
}

impl Pulses {
    fn start(route: usize, pos: [f32; 3], yaw: u16) -> Option<Self> {
        if child_tracks(route).is_empty() {
            return None;
        }
        let mut owner = Self {
            route,
            clock: ChildClock::default(), elapsed:0., anchor:pos, facing:yaw,
        };
        owner.advance(0.0, pos, yaw);
        Some(owner)
    }

    fn advance(&mut self, dt: f32, pos: [f32; 3], yaw: u16) -> bool {
        // Interpolate visual anchors at the actual two-bank-frame sample, including
        // zero exactly once. Never subdivide physics or submit extra world attacks.
        let tracks=child_tracks(self.route);
        let end=self.elapsed+dt;
        let mut cursor=self.elapsed;
        let turn=yaw.wrapping_sub(self.facing) as i16;
        let alive=loop {
            let next=(((cursor*0.5) as u32+1)*2) as f32;
            let at=next.min(end);
            let active=self.clock.advance(at-cursor,tracks,f32::INFINITY,|child|{
                if is_red_crack_route(child.route) {return;}
                let u=if dt>0. {(at-self.elapsed)/dt} else {1.};
                let p=core::array::from_fn(|i|self.anchor[i]+(pos[i]-self.anchor[i])*u);
                let y=self.facing.wrapping_add((f32::from(turn)*u) as i16 as u16);
                unsafe {EFFECTS.emit(child.route,Anchor::World(child.world_position(p),y));}
            });
            if !active || at>=end {break active;}
            cursor=at;
        };
        self.anchor=pos;
        self.facing=yaw;
        self.elapsed=end;
        alive
    }
}

#[derive(Clone,Copy)]
struct Wave {
    t:f32,
    limit:u16,
    scale:f32,
    ordinary:bool, // 77 is a pair of joint-attached emitters, 1/5 use the 3504 bank.
}

struct TimedEffect {
    joint: Option<(u16,[f32;3])>,
    _fx: Option<Effect>,
    pulses: Option<Pulses>,
    pos: [f32; 3],
    yaw: u16,
    ttl: f32,
}

struct Projectile {
    shadow:Option<(usize,Option<Effect>)>,
    pos: [f32; 3],
    vel: [f32; 3],
    delay: f32,
    gravity: f32,
    yaw: u16,
    age: f32,
    life: f32,
    fx: Option<Effect>,
    pulses: Option<Pulses>,
    shell_fx: usize,
    trail_fx: Option<usize>,
    trail_cd: f32,
    impact_fx: usize,
    extra_impact_fx: Option<usize>,
    third_impact_fx: Option<usize>,
    lingering_pool: Option<(usize, f32)>,
    impact_sfx: Option<u8>,
    impact_sfx2: Option<u8>,
    shake: Option<(u16, u16, u16)>,
    contact: Option<u32>,
    row: u16,
    breath_group: Option<u8>,
    impact_row: Option<u16>,
    scale: f32,
    impact_scale: f32,
    detonate_on_ground: bool,
}

impl Projectile {
    fn stop_contact(&mut self, ctx: &MonsterContext<'_>) {
        if let Some(id) = self.contact.take() {
            if let Some(group)=self.breath_group {
                frontier_reaction::forget_breath(ctx.actor_address(),group,id);
                crate::contact_readback::cancel(ctx,id);
            } else if self.row==ATTACK_SDT_13.0 {
                crate::contact_readback::cancel(ctx,id);
            } else {ctx.cancel_world_attack(id);}
        }
    }
}

include!("awakening.rs");
// 21 uses a live muzzle until 356. Velocity retains the spawn yaw.
// 64 copies the ball's XZ and scale, never the actor's floor position.
struct Solar {
    cannon:bool,
    origin:[f32;3], yaw:u16, phase:u8, age:u32, flight:Option<u32>,
    shell:Option<Effect>, shadow:Option<Effect>, pulses:Option<Pulses>,
    contact:Option<u32>, scale:f32, previous:[f32;3],
}
struct TravelSound {
    position:[f32;3], yaw:u16, age:f32, sound:u8,
}

// SDT 8 visual children have an independent clock and no damage.
struct GustLayer {
    route:usize, key:u16, heading:u16, unit:Option<Effect>,
}
struct Gust {
    origin:[f32;3], scale:f32, age:u16, layers:Vec<GustLayer>,
}
// SDT 14 and 27 are FZ release cues. No GU attack id is issued.
struct Field127 {
    row:u16, age:f32, center:[f32;3], yaw:u16, sampled:bool, inside:bool,
}
#[derive(Default)]
pub struct Volley {
    field:Option<Field127>,
    gusts:Vec<Gust>,
    pub handles: Vec<u32>,
    rear_jets:Vec<(u32,Effect)>,
    // These contacts span several motion clips but only one attack request.
    travel_contact: Option<u32>,
    landing_contact:Option<u32>,
    dive_contact: Option<u32>,
    pub pass_50:u8,
    projectiles: Vec<Projectile>,
    timed_fx: Vec<TimedEffect>,
    sweep_tick: u16,
    muzzle:Option<([f32;3],u16)>,
    body11: Option<u32>,
    charge17: Option<Effect>,
    solar: Option<Solar>,
    ticks: u32,
    last_ticks: u32,
    mobile_audio: Vec<TravelSound>,
    // Contact and visual clocks are independent. A visual row 1 never emits a row 5 hit.
    roar_clock: Option<(f32,u16)>,
    wave: Option<Wave>,
    walk_cry: bool,
    palm: Option<([f32;3],u16,Option<Effect>)>,
    jet: Option<f32>,
    jet_pos: [f32;3],
    throat_contact: Option<u32>,
    barrage: Option<[f32;3]>,
    pub permanent_rage: bool,
    storm_origin: Option<[f32;3]>,
    storm_reports: u8,
    last_special_stamp: (u16, u8, u16),
}

fn degrees(d: i32) -> i32 {
    (d as f32 * 65536.0 / 360.0 + 0.5) as i32
}

fn chips(phase:u8)->usize { if phase==0 {FX_1280_14} else {FX_1283_14} }
// Retain the previous exclusions except for verified normal-bank and PAC events.
pub(crate) fn is_red_crack_route(route: usize) -> bool {
    (FX_460_0..=FX_464_16960).contains(&route)
        || matches!(
            route,
            FX_1280_87
                | FX_1280_88
                | FX_1280_89
                | FX_1283_87
                | FX_1283_88
                | FX_1283_89
                | FX_1286_1
                | FX_1286_2
                | FX_1286_3
                | FX_1286_4
                | FX_1286_18
        )
}

/// World-local 0xfffe shapes must use the moving world API.
fn is_bone_bound_row(row: u16) -> bool {
    matches!(
        row,
        r if r == ATTACK_SDT_10.0
            || r == ATTACK_SDT_11.0
            || r == ATTACK_SDT_20.0
            || r == ATTACK_SDT_24.0
            || r == ATTACK_SDT_25.0
            || r == ATTACK_SDT_39.0
            || r == ATTACK_SDT_40.0
            || r == ATTACK_SDT_42.0
            || r == ATTACK_SDT_48.0
            || r == ATTACK_SDT_49.0
            || r == ATTACK_SDT_50.0
            || r == ATTACK_SDT_51.0
            || r == ATTACK_SDT_53.0
            || r == ATTACK_SDT_55.0
            || r == ATTACK_SDT_56.0
            || r == ATTACK_SDT_57.0
            || r == ATTACK_SDT_59.0
            || r == ATTACK_SDT_65.0
            || r == ATTACK_SDT_76.0
            || r == ATTACK_SDT_89.0
            || r == ATTACK_SDT_90.0
            || r == ATTACK_SDT_91.0
            || r == ATTACK_SDT_92.0
            || r == ATTACK_SDT_105.0
    )
}

/// Returns `true` if `route` is one of the persistent/looping EFL emitters (`duration >= 500`)
/// or owns `child_tracks` that must be driven and stopped cleanly via `TimedEffect`.
fn is_looping_route(route: usize) -> bool {
    !child_tracks(route).is_empty()
        || matches!(
            route,
            FX_1280_4
                | FX_1280_7
                | FX_1280_9
                | FX_1280_15
                | FX_1280_16
                | FX_1280_17
                | FX_1280_18
                | FX_1280_21
                | FX_1280_22
                | FX_1280_23
                | FX_1283_4
                | FX_1283_7
                | FX_1283_9
                | FX_1283_15
                | FX_1283_16
                | FX_1283_18
                | FX_1283_23
                | FX_1286_5
                | FX_1286_6
        )
}

impl Volley {
    fn stop_dive(&mut self,ctx:&MonsterContext<'_>) {
        if let Some(h)=self.dive_contact.take(){crate::contact_readback::cancel(ctx,h);}
    }

    pub fn stop_landing(&mut self,ctx:&MonsterContext<'_>) {
        if let Some(id)=self.landing_contact.take() {crate::contact_readback::cancel(ctx,id);}
    }
    fn stop_travel(&mut self, ctx: &MonsterContext<'_>) {
        if let Some(id) = self.travel_contact.take() {
            crate::contact_readback::cancel(ctx,id);
        }
    }

    // Death clip 107 emits FX_1283_18 at 120/240/340. Keep its authored
    // 42-frame cleanup running even when all attack simulation is stopped.
    pub fn advance_effects(&mut self, ctx: &MonsterContext<'_>, dt: f32) {
        self.timed_fx.retain_mut(|t| {
            t.ttl -= dt;
            if t.ttl <= 0.0 {
                return false;
            }
            if let Some((bone,offset))=t.joint {
                let Some(m)=ctx.character().joint_transform(bone) else {return false;};
                t.pos=transform_offset(&m,offset);
                t.yaw=ctx.yaw();
                if t.pulses.is_none() && let Some(fx)=&t._fx {
                    if !fx.alive() {return false;}
                    fx.move_to(t.pos,[0,t.yaw,0]);
                }
            }
            if let Some(pulses)=&mut t.pulses {pulses.advance(dt,t.pos,t.yaw);}
            true
        });
    }

    pub fn retire_effects(&mut self) {
        self.timed_fx.clear();
    }

    pub fn clear(&mut self, ctx: &mut MonsterContext<'_>) {
        self.stop_landing(ctx);
        self.stop_field(ctx);
        self.stop_travel(ctx);
        for (id,_) in self.rear_jets.drain(..) {ctx.cancel_world_attack(id);}
        for id in self.handles.drain(..) {
            crate::contact_readback::cancel(ctx,id);
        }
        for mut p in self.projectiles.drain(..) {
            p.stop_contact(ctx);
        }
        self.release_bound(ctx);
        self.stop_solar(ctx);
        self.palm=None;
        self.stop_dive(ctx);
        self.walk_cry=false;
        self.gusts.clear();
        self.mobile_audio.clear();
        self.timed_fx.clear();
        self.wave=None;
        self.sweep_tick = 0;
        self.roar_clock=None;
        self.end_jet(ctx);
        frontier_reaction::end_breath(ctx.actor_address());
        self.barrage=None;
        self.storm_origin=None;
        self.last_special_stamp = (u16::MAX, 255, u16::MAX);
    }

    pub fn reset_clip_stamp(&mut self) {
        self.storm_origin=None;
        self.last_special_stamp = (u16::MAX, 255, u16::MAX);
    }

    pub fn retire_handles(&mut self, ctx: &MonsterContext<'_>, next:u16) {
        if next!=173 {self.stop_landing(ctx);}
        if !matches!(next, 9 | 11 | 18 | 20) {
            self.stop_travel(ctx);
        }
        if self.solar.as_ref().is_some_and(|a|if a.cannon {!matches!(next,171|172)} else {next!=162}) {self.stop_solar(ctx);}
        if next!=153 || self.field.as_ref().is_some_and(|f|f.row!=ATTACK_SDT_27.0) {
            self.stop_field(ctx);
        }
        if next!=174 {self.stop_dive(ctx);}
        if next!=160 {self.pull_palm();}
        if next!=167 {self.walk_cry=false; self.end_jet(ctx); self.wave=None;}
        for (id,_) in self.rear_jets.drain(..) {ctx.cancel_world_attack(id);}
        for id in self.handles.drain(..) {
            crate::contact_readback::cancel(ctx,id);
        }
        self.release_bound(ctx);
        self.barrage=None;
        self.roar_clock=None;
        self.storm_origin=None;
        self.last_special_stamp = (u16::MAX, 255, u16::MAX);
    }

    fn push_handle(&mut self, ctx: &MonsterContext<'_>, id: u32) {
        if self.handles.len() >= 36 {
            let old = self.handles.remove(0);
            crate::contact_readback::cancel(ctx,old);
        }
        self.handles.push(id);
    }

    /// Snap any world `[x, y, z]` onto the arena floor (`st439` `Y = 0.0`) so ground effects never float in mid-air!
    fn floor_pos(ctx: &MonsterContext<'_>, mut p: [f32; 3]) -> [f32; 3] {
        p[1] = ctx
            .character()
            .floor_at(p)
            .unwrap_or_else(|| ctx.ground_height().min(0.0));
        p
    }

    /// Project a skeleton joint's XZ position directly onto the arena floor.
    fn joint_floor_pos(ctx: &MonsterContext<'_>, joint: i16) -> [f32; 3] {
        let raw = ctx
            .character()
            .joint_position(joint as u16)
            .unwrap_or_else(|| ctx.simulation_position());
        Self::floor_pos(ctx, raw)
    }

    /// World floor position under Guanzorumu's forebody/chest (`+fwd` ahead of pelvis origin).
    fn chest_floor_pos(ctx: &MonsterContext<'_>, fwd: f32) -> [f32; 3] {
        let p = world_offset(
            ctx.simulation_position(),
            Angle::from_units(ctx.yaw()),
            [0.0, 0.0, fwd],
        );
        Self::floor_pos(ctx, p)
    }

    fn play_sfx(ctx: &MonsterContext<'_>, cue: u8, pos: [f32; 3]) {
        BASE.play_monster_at(ctx, cue, pos);
    }

    fn emit_ground_shatter_rocks(&mut self, phase: u8, floor_pos: [f32; 3], yaw: u16) {
        self.emit_burst(chips(phase), floor_pos, yaw);
    }

    /// Emit authentic MHF-Z `sub_81FA1DC8` (`STAGE_DUST_WAVE`) radial ground dust shockwave & airwave ring.
    fn emit_ground_dust_airwave(&mut self, phase: u8, floor_pos: [f32;3], yaw:u16) {
        // 1280:18 is a long-lived orange pair (2040 / 2041), not stage dust.
        // Keep the wind cue separate from the planted-foot emitter.
        self.emit_burst(if phase==0 {FX_1281_6} else {FX_1284_6},floor_pos,yaw);
    }

    /// Emit a one-shot or child-tracked particle route at `pos`, blocking Extreme routes.
    fn emit_burst(&mut self, route: usize, pos: [f32; 3], yaw: u16) {
        if is_red_crack_route(route) {
            return;
        }
        if is_looping_route(route) {
            self.emit_timed(route, pos, yaw, 42.0);
        } else {
            unsafe {
                EFFECTS.emit(route, Anchor::World(pos, yaw));
            }
        }
    }

    /// Emit a release-tracked effect (plus any `child_tracks` via `Pulses`) guaranteed to stop after `ttl` frames.
    fn emit_timed(&mut self, route: usize, pos: [f32; 3], yaw: u16, ttl: f32) {
        if is_red_crack_route(route) {
            return;
        }
        let fx = Effect::new(route, Anchor::World(pos, yaw));
        if route==FX_1283_8 || route==FX_1280_8 {
            forge::log::prelude::info!("em240 solar ground route={} accepted={} point={:?}",
                route,fx.as_ref().map_or(0,Effect::accepted_units),pos);
        }
        let pulses = Pulses::start(route, pos, yaw);
        if fx.is_some() || pulses.is_some() {
            self.timed_fx.push(TimedEffect {
                joint: None,
                _fx: fx,
                pulses,
                pos,
                yaw,
                ttl,
            });
        }
    }

    /// World-space mouth/snout tip position and true forward XZ yaw (`JOINT_33` snout tip).
    fn snout_pose(ctx: &MonsterContext<'_>) -> ([f32; 3], u16) {
        let actor_yaw = ctx.yaw();
        let snout = if let Some(m33) = ctx.character().joint_transform(JOINT_33 as u16) {
            transform_offset(&m33, [0.0, 105.0, 10.0])
        } else {
            ctx.character()
                .joint_position(JOINT_33 as u16)
                .unwrap_or_else(|| {
                    let mut p = ctx.simulation_position();
                    p[1] += 250.0;
                    p
                })
        };
        let neck = ctx
            .character()
            .joint_position(JOINT_31 as u16)
            .unwrap_or_else(|| ctx.simulation_position());
        let b = Bearing::between_xz((neck[0], neck[2]), (snout[0], snout[2]));
        let yaw = if b.distance >= 25.0 {
            let delta = (b.yaw.units().wrapping_sub(actor_yaw) as i16).clamp(-0x4200, 0x4200);
            actor_yaw.wrapping_add(delta as u16)
        } else {
            actor_yaw
        };
        (snout, yaw)
    }

    // 810888D2/81088A2C: long roar. The mouth jet and the 93 volume
    // share a joint but have different local Z offsets and lifetimes.
    fn throat(ctx:&MonsterContext<'_>,z:f32)->([f32;3],u16) {
        let Some(m)=ctx.character().joint_transform(JOINT_33 as u16) else {return Self::snout_pose(ctx)};
        let p=transform_offset(&m,[0.0,0.0,z]);
        let o=transform_offset(&m,[0.0;3]);
        let d=Bearing::between_xz((o[0],o[2]),(p[0],p[2]));
        (p,if d.distance>0.0 {d.yaw.units()} else {ctx.yaw()})
    }

    fn pull_palm(&mut self) {
        // 8116D690. Row 34 owns the cracked floor until extraction or interruption.
        if let Some((p,y,_held))=self.palm.take() {
            Self::scaled(FX_1286_3,p,y,1.3);
        }
    }

    fn impact_floor(ctx:&MonsterContext<'_>,joint:i16)->[f32;3] {
        let mut at=ctx.character().joint_position(joint as u16).unwrap_or_else(||ctx.simulation_position());
        at[1]=1000.;
        Self::floor_pos(ctx,at)
    }

    fn end_jet(&mut self,ctx:&MonsterContext<'_>) {
        if let Some(id)=self.throat_contact.take() {ctx.cancel_world_attack(id);}
        if self.jet.take().is_some() {
            frontier_reaction::finish_jet_report();
        }
    }

    fn begin_jet(&mut self,ctx:&mut MonsterContext<'_>,elapsed:f32) {
        if self.jet.is_some() {return;}
        let (mouth,_)=Self::throat(ctx,50.0);
        let yaw=ctx.yaw();
        // 8116C196..C2A6: center at J33. Both side calls pass actor+0xAC in r2.
        let scale=EMD[167].floats[0];
        Self::scaled(FX_3504_7,mouth,yaw,scale);
        let origin=ctx.simulation_position();
        self.emit_burst(FX_3504_8,origin,yaw.wrapping_add(0x1555));
        self.emit_burst(FX_3504_9,origin,yaw.wrapping_sub(0x1555));
        let (position,yaw)=Self::throat(ctx,EMD[167].floats[1]);
        self.throat_contact=ctx.spawn_world_attack(&WorldAttack{
            row:ATTACK_SDT_93.0,position,yaw,scale:1.0,elapsed,delay:0.0,damage_flags:0
        });
        self.jet_pos=position;
        frontier_reaction::new_roar();
        frontier_reaction::start_jet_report();
        self.jet=Some(elapsed*0.5);
        self.jet_child(ctx,0.);
    }

    fn jet_child(&mut self,ctx:&mut MonsterContext<'_>,birth_offset:f32) {
        // 8116B750: the shell is 3504:24. 8116E6A8 moves it on ticks 4..28.
        let (pos,yaw)=Self::throat(ctx,50.0);
        let speed=EMD[167].floats[0]*200.0;
        let vel=world_offset([0.0;3],Angle::from_units(yaw),[0.0,0.0,speed]);
        // 824E2DB8/BC and 824E2F60/64 share this visual and flight path for 81/82.
        // 166/167 call 8116A070(1) -> 6 -> 82. 81169D50(0) -> 1, never 2 -> 81.
        let route=FX_3504_24;
        self.spawn_projectile(ctx,Projectile {
            shadow:None,
            pos,vel,yaw,breath_group:None,row:ATTACK_SDT_82.0,delay:0.0,gravity:0.0,age:-birth_offset,life:120.0,
            fx:None,pulses:None,shell_fx:route,trail_fx:None,trail_cd:0.0,
            impact_fx:route,extra_impact_fx:None,third_impact_fx:None,
            lingering_pool:None,impact_sfx:None,impact_sfx2:None,shake:None,contact:None,
            impact_row:None,scale:0.5,impact_scale:1.0,detonate_on_ground:false,
        });
    }

    fn scaled(route:usize,position:[f32;3],yaw:u16,scale:f32) {
        unsafe { EFFECTS.emit(route,Anchor::ScaledWorld{position,angles:[0,yaw,0],scale}); }
    }

    fn quake_fx(origin:[f32;3],center:[f32;3],yaw:u16,scale:f32) {
        // 8116A73A. The main effect uses SDT 7; the eight dust plumes
        // reference the owner's position, including on the second palm.
        Self::scaled(FX_3504_10,origin,yaw,scale);
        for i in 0..8 {
            let a=Angle::from_units(0).offset(degrees(i*45));
            Self::scaled(FX_3504_11,world_offset(center,a,[0.,0.,800.*scale]),a.units(),scale);
        }
    }

    fn super_wind_fx(&mut self,origin:[f32;3],yaw:u16,scale:f32) {
        // 8116A868, 8116C402..CBA6. Birth key, selector, starting azimuth, count.
        Self::scaled(FX_3504_12,origin,yaw,scale);
        let mut layers=Vec::with_capacity(30);
        for (key,route,start,count) in [
            (0,FX_3504_13,0,3),(0,FX_3504_14,60,3),
            (2,FX_3504_21,30,3),(2,FX_3504_22,90,3),
            (4,FX_3504_15,30,3),(6,FX_3504_19,0,3),
            (8,FX_3504_16,90,3),(10,FX_3504_20,60,3),(12,FX_3504_17,60,6)
        ] {
            for j in 0..count {
                let heading=degrees(start+j*(360/count)) as u16;
                layers.push(GustLayer{route,key,heading,unit:None});
            }
        }
        let mut gust=Gust{origin,scale,age:0,layers};
        Self::gust_key(&mut gust);
        self.gusts.push(gust);
    }
    fn gust_key(g:&mut Gust) {
        for l in &mut g.layers {
            let Some(age)=g.age.checked_sub(l.key) else {continue;};
            if age>=48 {l.unit=None;continue;}
            let rapid=matches!(l.route,FX_3504_13|FX_3504_14|FX_3504_19|FX_3504_20);
            let n=f32::from(age);
            let radius=if rapid {
                if age<=8 {200.+100.*n} else {1000.+5.*(n-8.)}
            } else { (200.+800.*n/12.).min(1000.) };
            let turn=if rapid || l.route==FX_3504_17 {910i32}else{-910};
            let yaw=l.heading.wrapping_add((turn*i32::from(age)) as u16);
            let p=world_offset(g.origin,Angle::from_units(yaw),[0.,0.,radius*g.scale]);
            if age==0 {
                l.unit=Effect::new(l.route,Anchor::ScaledWorld{position:p,angles:[0,yaw,0],scale:g.scale});
            } else if let Some(f)=&l.unit {f.move_to(p,[0,yaw,0]);}
        }
    }

    fn wave_key(&mut self, ctx:&MonsterContext<'_>, wave:Wave, n:u16) {
        if wave.ordinary {
            // 8116B5E6 and 8116E4B6 decrement the remaining counter before testing it.
            if n==0 || (wave.limit-n)%8==0 {
                let route=if n==0 {FX_1286_20} else {FX_1286_21};
                self.bind_wave(ctx,route,wave.scale);
                // 8108891E + 81088956 / 81088A6E + 81088AA6: two
                // 77 parents in the non-enraged 166/167 branch, one hitbox.
                if wave.limit==130 {self.bind_wave(ctx,route,wave.scale);}
            }
            return;
        }
        let (p,_)=Self::throat(ctx,50.);
        let y=ctx.yaw();
        let emit=|r|Self::scaled(r,p,y,wave.scale);
        if n==0 {emit(FX_3504_0);}
        if n<=110 && n%5==0 {emit(FX_3504_1);}
        if (2..=86).contains(&n) && (n-2)%6==0 || matches!(n,96|106|116|126) {emit(FX_3504_2);}
        if n<=112 && n%8==0 {emit(FX_3504_3);}
        if matches!(n,0|10|20|30|40|54|68|82|100|118) {emit(FX_3504_4);}
        // 8116C0E4 calls 810776FA before route 6. Project only this layer.
        if n%8==0 {Self::scaled(FX_3504_6,Self::floor_pos(ctx,p),y,wave.scale);}
    }

    fn bind_wave(&mut self,ctx:&MonsterContext<'_>,route:usize,scale:f32) {
        let (p,y)=Self::throat(ctx,50.);
        let fx=Effect::new(route,Anchor::ScaledWorld{position:p,angles:[0,y,0],scale});
        if fx.is_some() {
            self.timed_fx.push(TimedEffect{joint:Some((JOINT_33 as u16,[0.,0.,50.])),
                _fx:fx,pulses:None,pos:p,yaw:y,ttl:200.});
        }
    }

    fn begin_wave(&mut self,ctx:&MonsterContext<'_>,clip:u16,ordinary:bool,elapsed:f32) {
        let (limit,scale)=match clip {
            32=>(30,1.3), 33=>(70,1.5), 36=>(35,1.3), 148=>(40,1.3),
            149=>(50,1.5), 157=>(50,1.3), 158=>(30,1.5), 166|167=>(130,EMD[167].floats[0]),
            _=>return,
        };
        let wave=Wave{t:0.,limit,scale,ordinary};
        self.wave=Some(wave);
        self.wave_key(ctx,wave,0);
        self.advance_wave(ctx,elapsed);
    }

    fn advance_wave(&mut self,ctx:&MonsterContext<'_>,dt:f32) {
        let Some(mut wave)=self.wave else {return;};
        let end=(wave.t+dt*0.5).min(f32::from(wave.limit));
        for n in ((wave.t as u16)+1)..=(end as u16) {self.wave_key(ctx,wave,n);}
        wave.t=end;
        self.wave=(end<f32::from(wave.limit)).then_some(wave);
    }

    fn spawn_projectile(&mut self, ctx: &mut MonsterContext<'_>, mut p: Projectile) {
        // Four helpers alone can have 80 live contacts. Each projectile
        // has a finite life; never retire unrelated attacks to make room.
        if p.delay <= 0.0 {
            if p.row!=ATTACK_SDT_13.0 && p.row!=ATTACK_SDT_32.0 && p.fx.is_none() && !is_red_crack_route(p.shell_fx) {
                p.fx = Effect::new(p.shell_fx, Anchor::RotatedWorld(p.pos, [0, p.yaw, 0]));
                if p.row!=ATTACK_SDT_23.0 || p.fx.is_some() {p.pulses = Pulses::start(p.shell_fx, p.pos, p.yaw);}
            }
            if (p.breath_group.is_some() || p.row==ATTACK_SDT_23.0) && p.fx.is_none() {return;}
            p.contact = ctx.spawn_world_attack(&WorldAttack {
                row: p.row,
                position: p.pos,
                scale: p.scale,
                yaw: p.yaw,
                delay: 0.0,
                elapsed: 0.0,
                damage_flags: 0,
            });
            if let (Some(id),Some(group))=(p.contact,p.breath_group) {
                frontier_reaction::record_breath(ctx,group,id,p.row);
            } else if p.row==ATTACK_SDT_13.0 && let (Some(id),Some(serial))=(p.contact,crate::contact_readback::serial()) {
                crate::contact_readback::remember(ctx,id,p.row,true,serial);
            }
        }
        self.projectiles.push(p);
    }

    // 8116A8D4, 8116AE1C, 8116B9C6, 8116D314. These four rows move
    // on the source clock. Row 13 has a separate stationary emitter (62).
    fn create_shot(&mut self,ctx:&mut MonsterContext<'_>,row:u16,pos:[f32;3],yaw:u16,phase:u8,delay:f32) {
        let day=phase==0;
        let side=row==ATTACK_SDT_43.0;
        let meteor=row==ATTACK_SDT_29.0;
        let small=row==ATTACK_SDT_86.0;
        let (y,z,g,scale,route,impact,blast)=if side {
            let f=EMD[120].floats;
            (f[0],f[1],f[2],f[3],if day {FX_1280_15}else{FX_1283_15},
                if day {FX_1280_10}else{FX_1283_10},Some(ATTACK_SDT_44.0))
        } else if small {
            let c=EMD[50];
            (c.floats[0],c.floats[1]+f32::from(c.shorts[0])*f32::from(self.pass_50),c.floats[2],
                c.floats[3],if day {FX_1280_9}else{FX_1283_9},
                if day {FX_1280_13}else{FX_1283_13},Some(ATTACK_SDT_87.0))
        } else if meteor {
            (-100.,0.,-3.,1.,if day {FX_1280_4}else{FX_1283_4},
                if day {FX_1280_6}else{FX_1283_6},Some(ATTACK_SDT_30.0))
        } else {(-25.,100.,0.,1.,0,0,None)};
        let shadow=(small||meteor).then_some((if day {FX_1280_16}else{FX_1283_16},None));
        let vel=world_offset([0.;3],Angle::from_units(yaw),[0.,y,z]);
        let fx=if side {Effect::new(route,Anchor::ScaledWorld{position:pos,angles:[0,yaw,0],scale})}else{None};
        self.spawn_projectile(ctx,Projectile{
            shadow,pos,vel,yaw,row,delay,breath_group:None,gravity:g,age:0.,life:200.,fx,
            pulses:if side {Pulses::start(route,pos,yaw)}else{None},
            shell_fx:route,trail_fx:None,trail_cd:0.,impact_fx:impact,
            extra_impact_fx:if side {Some(if day {FX_1280_12}else{FX_1283_12})}
                else if small {Some(chips(phase))} else {None},
            third_impact_fx:side.then_some(chips(phase)),lingering_pool:None,
            impact_sfx:small.then_some(19),impact_sfx2:None,
            shake:if small||side {Some((40,11,4400))}else{None},
            contact:None,impact_row:blast,scale,impact_scale:1.,detonate_on_ground:row!=ATTACK_SDT_13.0,
        });
    }

    // 81086FA4..871EC. Delay is 81169A28's +148 counter, in source ticks.
    fn rain_153(&mut self,ctx:&mut MonsterContext<'_>,phase:u8,request:u8) {
        let a=EMD[152].shorts;
        let c=EMD[153];
        let [_,rings,spread,wait]=c.shorts.map(i32::from);
        // 81087078 -> 8182BB4E tests the current (3,10), not the animation ID.
        let seed=i32::from(EMD[if request==10 {153} else {191}].shorts[0]);
        let base=Angle::from_units(ctx.yaw());
        for i in 0..rings {
            let count=i32::from(a[2])+i*i32::from(a[3]);
            let step=360/count;
            for j in 0..count {
                let rnd=(176*seed*(j+1)*(i+1))%65363;
                let ang=base.offset(degrees(step/2+step*j)+degrees(rnd%spread-spread/2));
                let radius=c.floats[0]+(i as f32-0.5)*c.floats[1]+(rnd%i32::from(a[1])) as f32;
                let pos=world_offset(ctx.simulation_position(),ang,[0.,3000.,radius]);
                if crate::stage439::inside_arena_floor(pos[0],pos[2]) {
                    self.create_shot(ctx,ATTACK_SDT_29.0,pos,0,phase,2.*((rnd%wait)+2) as f32);
                }
            }
        }
    }

    fn stop_solar(&mut self,ctx:&MonsterContext<'_>) {
        if let Some(a)=self.solar.take() && let Some(id)=a.contact {
            ctx.cancel_world_attack(id);
        }
    }

    // 810882FC -> 8116AA8C / 8116CF54 / 8116DFD6. Clock in Frontier ticks.
    fn begin_solar(&mut self,ctx:&MonsterContext<'_>,phase:u8,cannon:bool) {
        self.stop_solar(ctx);
        let origin=if cannon {ctx.simulation_position()} else {
            let Some(p)=Self::sun_center(ctx,0.) else {return;};
            p
        };
        let yaw=ctx.yaw();
        let route=Self::charged_route(phase,cannon);
        self.solar=Some(Solar {cannon,origin,yaw,phase,age:0,flight:None,
            contact:None,shell:None,shadow:None,scale:0.,previous:origin,pulses:Pulses::start(route,origin,yaw)});
    }

    fn charged_route(phase:u8,cannon:bool)->usize {
        match (phase==0,cannon) {
            (true,true)=>FX_1280_9,(false,true)=>FX_1283_9,
            (true,false)=>FX_1280_7,(false,false)=>FX_1283_7,
        }
    }

    // 8116AA8C registers 82B39654. Its first callback, 8116A150,
    // writes object+56 via 811697A8 before returning the particle anchor.
    fn sun_center(ctx:&MonsterContext<'_>,scale:f32)->Option<[f32;3]> {
        let m=ctx.character().joint_transform(JOINT_34 as u16)?;
        let d=200.*scale;
        Some(transform_offset(&m,[0.,d,d]))
    }

    fn advance_solar(&mut self,ctx:&mut MonsterContext<'_>,motion:Option<(f32,f32)>,clock:f32,dt:f32) {
        let Some(mut a)=self.solar.take() else {return;};
        let cfg=EMD[if a.cannon {172} else {162}];
        let ticks=self.ticks.wrapping_sub(self.last_ticks);
        let old=a.age;
        let yaw=if a.cannon {ctx.yaw()} else {a.yaw};
        let full=cfg.shorts[0] as u32;
        let growth=|age:u32|cfg.floats[3]*(age.min(full) as f32/full as f32);
        let mut pos=a.origin;
        let mut floor;
        let mut hit=false;
        if a.cannon {
            a.age+=ticks;
            if let Some(n)=&mut a.flight {
                *n+=ticks;
                let t=*n as f32;
                // 8116DD2A rotates each velocity step by the actor's live yaw.
                a.origin=world_offset(a.origin,Angle::from_units(yaw),[0.,0.,cfg.floats[1]*ticks as f32]);
                pos=a.origin;
                pos[1]+=cfg.floats[0]*t+cfg.floats[2]*t*(t-1.)*0.5;
            }
            if !crate::stage439::inside_arena_floor(pos[0],pos[2]) {
                if let Some(id)=a.contact {ctx.cancel_world_attack(id);}
                return;
            }
            floor=Self::floor_pos(ctx,pos);
            hit=a.flight.is_some() && pos[1]<=floor[1];
        } else {
            let Some((from,to))=motion else {
                if let Some(id)=a.contact {ctx.cancel_world_attack(id);}
                return;
            };
            let release=cfg.shorts[1] as f32;
            // Stop sampling the bone even on a GU half-tick crossing the key.
            // Only integrate the original whole 30 Hz steps, up to first contact.
            let start=a.origin;
            let last=if to<release {Self::sun_center(ctx,growth(old+ticks)).unwrap_or(start)} else {start};
            floor=[0.;3];
            for step in 1..=ticks {
                let u=((2.*(self.last_ticks+step) as f32-(clock-dt))/dt).clamp(0.,1.);
                let key=from+(to-from)*u;
                a.age+=1;
                if a.flight.is_none() && key>=release {
                    a.flight=Some(0);
                    forge::log::prelude::info!("em240 solar detach key={} age={} center={:?} yaw={}",
                        key,a.age,a.origin,yaw);
                }
                // 8116CF64: query at previous XZ, then move, then check the
                // new footprint again before creating 22. st439 has Y=0.
                floor=Self::floor_pos(ctx,pos);
                if !crate::stage439::inside_arena_floor(pos[0],pos[2]) {floor[1]-=2000.;}
                if let Some(n)=&mut a.flight {
                    *n+=1;
                    let t=*n as f32;
                    let y=cfg.floats[0]*t+cfg.floats[2]*t*(t-1.)*0.5;
                    pos=world_offset(a.origin,Angle::from_units(yaw),[0.,y,cfg.floats[1]*t]);
                } else {
                    pos=core::array::from_fn(|i|start[i]+(last[i]-start[i])*u);
                    a.origin=pos;
                }
                floor[0]=pos[0];floor[2]=pos[2];
                if pos[1]<=floor[1] {hit=true;break;}
            }
            if !hit && a.flight.is_none() {pos=last;a.origin=last;}
            if !hit {
                floor=Self::floor_pos(ctx,pos);
                if !crate::stage439::inside_arena_floor(pos[0],pos[2]) {floor[1]-=2000.;}
            }
        }
        let scale=growth(a.age);
        if hit {
            if let Some(id)=a.contact {ctx.cancel_world_attack(id);}
            if !a.cannon {
                // Release the parent shell and its projection before the
                // 54-layer burst. The 4/4 impulse is outside the floor gate.
                drop(a.shell.take());
                drop(a.shadow.take());
                native::trigger_camera_shake(floor,62,16,5200);
                if !crate::stage439::inside_arena_floor(pos[0],pos[2]) {
                    forge::log::prelude::info!("em240 solar chute age={} point={:?}",a.age,floor);
                    return;
                }
            }
            // 8116DDDC copies current scale to 47. No second scripted explosion.
            let (row,radius,sounds)=if a.cannon {
                Self::scaled(if a.phase==0 {FX_1280_13}else{FX_1283_13},floor,yaw,scale);
                Self::scaled(chips(a.phase),floor,yaw,scale);
                native::trigger_camera_shake(floor,40,11,4400);
                (ATTACK_SDT_47.0,scale,[17,20])
            } else {
                self.emit_timed(if a.phase==0 {FX_1280_8} else {FX_1283_8},floor,yaw,400.);
                (ATTACK_SDT_22.0,1.,[43,44])
            };
            let contact=ctx.spawn_world_attack(&WorldAttack{row,
                position:floor,scale:radius,yaw,delay:0.,elapsed:0.,damage_flags:0});
            if !a.cannon {
                if contact.is_some(){frontier_reaction::record_solar(ctx.actor_address());}
                forge::log::prelude::info!("em240 solar impact age={} flight={} floor={:?} row22={}",a.age,a.flight.unwrap_or(0),floor,contact.is_some());
            }
            if let Some(id)=contact {self.push_handle(ctx,id);}
            for sound in sounds {Self::play_sfx(ctx,sound,floor);}
            return;
        }
        // SDK only exposes scale at creation. Sample on the bank's child cadence.
        // Keep the child clock independent so replacing the shell never replays :98.
        let route=Self::charged_route(a.phase,a.cannon);
        let interval=child_tracks(route)[0].interval.div_ceil(2); // bank frames -> FZ ticks
        if scale>0. && (old==0 || old.min(full)/interval!=a.age.min(full)/interval) {
            let at=|r,position|Effect::new(r,Anchor::ScaledWorld{position,angles:[0,yaw,0],scale});
            a.shell=at(route,pos);
            a.shadow=at(if a.phase==0 {FX_1280_16} else {FX_1283_16},floor);
        } else if !a.cannon || a.flight.is_some() {
            if let Some(fx)=&a.shell {fx.move_to(pos,[0,yaw,0]);}
            if let Some(fx)=&a.shadow {fx.move_to(floor,[0,yaw,0]);}
        }
        if let Some(p)=&mut a.pulses {p.advance((2*ticks) as f32,pos,yaw);}
        if scale>0. && scale!=a.scale {
            if let Some(id)=ctx.spawn_world_attack(&WorldAttack{row:if a.cannon {ATTACK_SDT_46.0}else{ATTACK_SDT_21.0},
                // On resize the SDK creates a new sphere. Start at the
                // previous world center so keep_swept sees a real segment.
                position:if !a.cannon && a.contact.is_some() {a.previous} else {pos},
                scale,yaw,delay:0.,elapsed:0.,damage_flags:0}) {
                if let Some(prev)=a.contact.replace(id) {ctx.cancel_world_attack(prev);}
                a.scale=scale;
            }
        }
        if let Some(id)=a.contact && !ctx.sustain_world_attack_swept(id,pos) {
            ctx.sustain_world_attack(id,pos);
        }
        a.previous=pos;
        self.solar=Some(a);
    }

    fn launch_fan_161(&mut self,ctx:&mut MonsterContext<'_>,phase:u8) {
        let Some(m)=ctx.character().joint_transform(JOINT_17 as u16) else {return;};
        let cfg=EMD[161];
        let mut p=transform_offset(&m,[0.,0.,800.]);
        p[1]+=cfg.floats[3];
        let (count,span)=(i32::from(cfg.shorts[2]),i32::from(cfg.shorts[3]));
        let base=Angle::from_units(ctx.yaw());
        for i in 0..count {
            let angle=base.offset(degrees(-span/2+i*span/(count-1)));
            self.source_shot(ctx,ATTACK_SDT_41.0,p,angle.units(),phase);
        }
    }

    // 0x810865D8 -> 0x8116B8B0: 83 controls twelve row-14 children.
    // 84 is only a legacy dispatch key in tables.rs. It never becomes a hitbox.
    fn stop_field(&mut self,_ctx:&MonsterContext<'_>) {
        self.field=None;
    }
    fn start_field(&mut self,ctx:&mut MonsterContext<'_>,row:u16,center:[f32;3],yaw:u16,elapsed:f32) {
        self.stop_field(ctx);
        self.field=Some(Field127{row,center,yaw,age:elapsed,sampled:false,inside:false});
        self.advance_field(ctx,0.);
    }
    fn advance_field(&mut self,ctx:&mut MonsterContext<'_>,dt:f32) {
        let Some(f)=self.field.as_mut() else {return;};
        let ring=f.row==ATTACK_SDT_14.0;
        let delay=if ring {20.}else{40.};
        let before=f.age;
        f.age+=dt;
        // 8116CC80 keeps row 14 alive to 386. 8116D266 does not
        // extend 27. Preserve the 200 source ticks of the timed emitter.
        if !ring && f.age>=delay+400. { self.stop_field(ctx); return; }
        if !ring && self.last_ticks/15!=self.ticks/15 && dt>0. {
            Self::play_sfx(ctx,0x21,f.center);
        }
        if f.age<delay {return;}
        // 817C3EBE: SDT 154 +14h -> 6BE80, slots 0 and 2 +10h = 2.
        // Sample the common scene counter once. Do not replay expired
        // contacts after a long frame or advance while the scene is paused.
        if before>=delay && self.last_ticks/2==self.ticks/2 && f.sampled {return;}
        f.sampled=true;
        let params=EMD[149].floats;
        let positions=(0..if ring {12}else{1}).map(|i| {
            let angle=Angle::from_units(f.yaw).offset(degrees(i*30));
            if ring {world_offset(f.center,angle,[0.,0.,params[0]*params[1]])} else {f.center}
        });
        f.inside=frontier_reaction::field_contact(ctx,f.row,positions,params[1],f.inside);
    }
    fn launch_aerial_barrage(&mut self,ctx:&mut MonsterContext<'_>,phase:u8) {
        let center=Self::floor_pos(ctx,ctx.simulation_position());
        self.barrage=Some(center);
        let yaw=ctx.yaw();
        self.emit_timed(if phase==0 {FX_1281_10} else {FX_1284_10},center,yaw,400.);
        self.start_field(ctx,ATTACK_SDT_14.0,center,yaw,0.);
    }

    // 0x8116E7A2: once at 1149@386 or 1195@328, +200 along current yaw.
    fn end_barrage(&mut self,ctx:&mut MonsterContext<'_>,phase:u8) {
        let Some(center)=self.barrage.take() else {return};
        self.stop_field(ctx);
        let yaw=ctx.yaw();
        let pos=world_offset(center,Angle::from_units(yaw),[0.0,0.0,200.0]);
        self.emit_burst(if phase==0 {FX_1281_2} else {FX_1284_2},pos,yaw);
        if let Some(id)=ctx.spawn_world_attack(&WorldAttack{row:ATTACK_SDT_15.0,position:pos,
            scale:EMD[149].floats[2],yaw,delay:0.0,elapsed:0.0,damage_flags:0}) {
            if let Some(serial)=crate::contact_readback::serial() {
                crate::contact_readback::remember(ctx,id,ATTACK_SDT_15.0,true,serial);
            }
            self.push_handle(ctx,id);
        }
    }

    // 0x8108856E: joint 34, local +80 Z. Derive yaw from two points on the same axis.
    fn sweep_pose(ctx:&MonsterContext<'_>) -> ([f32;3],u16) {
        let Some(m)=ctx.character().joint_transform(JOINT_34 as u16) else {return Self::snout_pose(ctx)};
        let p=transform_offset(&m,[0.0,0.0,80.0]);
        let o=transform_offset(&m,[0.0;3]);
        let d=Bearing::between_xz((o[0],o[2]),(p[0],p[2]));
        (p,if d.distance>0.0 {d.yaw.units()} else {ctx.yaw()})
    }
    fn root_offset(ctx:&MonsterContext<'_>,z:f32) -> [f32;3] {
        let offset=[0.0,0.0,z];
        ctx.character().joint_transform(JOINT_0 as u16).map(|m|transform_offset(&m,offset))
            .unwrap_or_else(||world_offset(ctx.simulation_position(),Angle::from_units(ctx.yaw()),offset))
    }

    fn release_bound(&mut self,ctx:&MonsterContext<'_>) {
        if let Some(id)=self.body11.take(){crate::contact_readback::cancel(ctx,id);}
        self.charge17=None;
        self.muzzle=None;
        self.sweep_tick=0;
    }

    // 0x8116990E / 0x81169C56: row 9 owns a joint emitter for the specified source ticks.
    fn bind_route(&mut self,ctx:&MonsterContext<'_>,route:usize,joint:i16,offset:[f32;3],ticks:f32) {
        let Some(parent)=ctx.character().particle_parent() else {return};
        let Some(m)=ctx.character().joint_transform(joint as u16) else {return};
        let pos=transform_offset(&m,offset);
        let yaw=ctx.yaw();
        let fx=Effect::new(route,Anchor::Joint{parent,joint,offset:Some(offset)});
        let pulses=Pulses::start(route,pos,yaw);
        if fx.is_some() || pulses.is_some() {
            self.timed_fx.push(TimedEffect{joint:pulses.as_ref().map(|_|(joint as u16,offset)),_fx:fx,pulses,pos,yaw,ttl:ticks*2.0});
        }
    }

    // Same ownership and swept contact path as the accepted SDK shots. GU dt is 60 Hz.
    // 8108C458 -> 8116AC9C -> 8116D58C, normal quest 23424.
    fn helper_spit(&mut self,ctx:&mut MonsterContext<'_>,shot:crate::coop::Spit) {
        use crate::em241_port as helper;
        let crate::coop::Spit{pos,yaw,phase,slot,clip}=shot;
        // 8116ACB4 compares motion 1055/56 and 1065/66. 81077710
        // normal phase 1 maps selector 9 -> 10 and selector 0 -> 3.
        let middle=matches!(clip,55|56|65|66);
        let vel=world_offset([0.;3],Angle::from_units(yaw),[0.,if middle {-15.}else{-20.},EMD[156].floats[1]*0.5]);
        let route=match (middle,phase) {
            (true,0)=>helper::FX_1287_9,(true,_)=>helper::FX_1287_10,
            (false,0)=>helper::FX_1287_0,(false,_)=>helper::FX_1287_3,
        };
        let fx=Effect::from_bank(&helper::EFFECTS,route,Anchor::RotatedWorld(pos,[0,yaw,0]));
        self.spawn_projectile(ctx,Projectile{
            shadow:None,
            pos,vel,yaw,row:ATTACK_SDT_32.0,breath_group:Some(2+slot as u8),
            delay:0.,gravity:0.,age:0.,life:120.,fx,pulses:None,
            shell_fx:route,trail_fx:None,trail_cd:0.,impact_fx:route,
            extra_impact_fx:None,third_impact_fx:None,lingering_pool:None,
            impact_sfx:None,impact_sfx2:None,shake:None,contact:None,impact_row:None,
            scale:1.,impact_scale:1.,detonate_on_ground:false,
        });
    }

    fn source_shot(&mut self,ctx:&mut MonsterContext<'_>,row:u16,pos:[f32;3],yaw:u16,phase:u8) {
        let fan=row==ATTACK_SDT_18.0 || row==ATTACK_SDT_41.0;
        let stream=row==ATTACK_SDT_31.0;
        let (forward,vertical,life,route)=if fan {
            let cfg=EMD[if row==ATTACK_SDT_41.0 {161} else {154}];
            (cfg.floats[1],cfg.floats[0],100.0,FX_1286_5)
        } else if stream {
            (EMD[156].floats[0],0.0,60.0,if phase==0 {FX_1282_3} else {FX_1285_3})
        } else {
            // 0x8116AEF4: row 45 has an independent moving sphere. The callback emits the beam.
            (120.0,0.0,ATTACK_SDT_45.1 as f32,if phase==0 {FX_1282_2} else {FX_1285_2})
        };
        let vel=world_offset([0.0;3],Angle::from_units(yaw),[0.0,vertical*0.5,forward*0.5]);
        self.spawn_projectile(ctx,Projectile {
            shadow:None,
            breath_group:if fan {None} else {Some(u8::from(stream))},
            pos,vel,yaw,row,delay:0.0,gravity:0.0,age:0.0,life:life*2.0,
            fx:None,pulses:None,shell_fx:route,trail_fx:None,trail_cd:0.0,
            impact_fx:FX_1286_6,extra_impact_fx:None,third_impact_fx:None,
            lingering_pool:None,impact_sfx:None,impact_sfx2:None,shake:None,contact:None,
            impact_row:if fan {Some(ATTACK_SDT_19.0)} else {None},
            scale:1.0,impact_scale:1.0,detonate_on_ground:fan,
        });
    }

    // 810869CC / 8116AB9E. The five moving attacks share neither the
    // opening pressure wave nor the hunter reaction of row 61.
    fn storm_151(&mut self,ctx:&mut MonsterContext<'_>,phase:u8) {
        let cfg=EMD[151];
        let count=i32::from(cfg.shorts[0]);
        let span=i32::from(cfg.shorts[1]);
        let step=if count>1 {span/(count-1)} else {0};
        let base=Angle::from_units(ctx.yaw());
        // 810869C2 writes the projected joint 43 to controller+6C at 118.
        // 81086A36 reads that snapshot, with the current yaw, at 176.
        let Some(center)=self.storm_origin.take() else {return;};
        let start=self.projectiles.len();
        if phase>0 || self.permanent_rage {
            self.emit_burst(if phase==0 {FX_1281_6} else {FX_1284_6},center,0);
        }
        let route=if phase==0 {FX_1281_3} else {FX_1284_3};
        for i in 0..count {
            let angle=base.offset(degrees(-span/2+step*i));
            let pos=world_offset(center,angle,[0.,0.,cfg.floats[1]]);
            self.spawn_projectile(ctx,Projectile {
            shadow:None,
                pos,yaw:angle.units(),vel:[0.;3],row:ATTACK_SDT_23.0,breath_group:None,
                delay:0.,gravity:0.,age:0.,life:600.,fx:None,pulses:None,shell_fx:route,
                trail_fx:None,trail_cd:0.,impact_fx:route,extra_impact_fx:None,third_impact_fx:None,
                lingering_pool:None,impact_sfx:None,impact_sfx2:None,shake:None,contact:None,
                impact_row:None,scale:1.,impact_scale:1.,detonate_on_ground:false,
            });
        }
        if self.storm_reports<3 {
            self.storm_reports+=1;
            let batch=&self.projectiles[start..];
            let visible=batch.iter().filter(|p|p.fx.is_some()).count();
            let hits=batch.iter().filter(|p|p.contact.is_some()).count();
            forge::log::prelude::info!("em240 fan151 phase={} rage={} origin={:?} fx={} contacts={} count={}",
                phase,self.permanent_rage,center,visible,hits,count);
        }
        Self::play_sfx(ctx,38,center);
    }

    fn launch_fan_154(&mut self,ctx:&mut MonsterContext<'_>) {
        let cfg=EMD[154];
        let count=i32::from(cfg.shorts[2]);
        let span=i32::from(cfg.shorts[3]);
        let base=Angle::from_units(ctx.yaw());
        for i in 0..count {
            let angle=base.offset(degrees(-span/2+i*span/(count-1)));
            let p=world_offset(ctx.simulation_position(),angle,[0.0,cfg.floats[3],cfg.floats[2]]);
            self.source_shot(ctx,ATTACK_SDT_18.0,p,angle.units(),0);
        }
    }

    fn travel_sound(&mut self,ctx:&MonsterContext<'_>,p:[f32;3],yaw:u16,phase:u8) {
        let sound=if phase==0 {30} else {33};
        Self::play_sfx(ctx,sound,p);
        self.mobile_audio.push(TravelSound{position:p,yaw,age:0.0,sound});
    }

    // 0x810874C2. cadence is tied to the Frontier source timer; animation gates use actual keys.
    // When a long GU frame spans multiple FZ ticks, interpolate the
    // actual two J34 samples. Particle and sweep start at the same point.
    // No synthetic simulation substeps. A regular single tick stays exact.
    fn source_pose(a:([f32;3],u16),b:([f32;3],u16),w:f32)->([f32;3],u16) {
        if w>=1. {return b;}
        let delta=b.1.wrapping_sub(a.1) as i16;
        (core::array::from_fn(|j|a.0[j]+(b.0[j]-a.0[j])*w),
            a.1.wrapping_add((f32::from(delta)*w) as i32 as u16))
    }
    fn spray_156(&mut self,ctx:&mut MonsterContext<'_>,from:f32,end:f32,phase:u8) {
        let d=[0.0,0.0,80.0];
        let now=ctx.character().joint_position(JOINT_34 as u16).map(|p|(p,ctx.yaw()));
        let before=core::mem::replace(&mut self.muzzle,now);
        for tick in self.last_ticks..self.ticks {
            let n=tick&0xffff;
            let w=(tick+1-self.last_ticks) as f32/(self.ticks-self.last_ticks) as f32;
            let frame=if w>=1. {end}else{from+(end-from)*w};
            if (70.0..=160.0).contains(&frame) {
                if n%2==0 {self.bind_route(ctx,if phase==0 {FX_1280_2} else {FX_1283_2},JOINT_34,d,30.0);}
                if n%6==0 {self.bind_route(ctx,if phase==0 {FX_1282_6} else {FX_1285_6},JOINT_34,d,60.0);}
            } else if (180.0..=300.0).contains(&frame) {
                if let Some(current)=now {
                    let (p,yaw)=Self::source_pose(before.unwrap_or(current),current,w);
                    if n%3==0 {self.source_shot(ctx,ATTACK_SDT_31.0,p,yaw,phase);}
                    if frame<220. && self.sweep_tick%17==0 {self.travel_sound(ctx,p,yaw,phase);}
                    self.sweep_tick=self.sweep_tick.wrapping_add(1);
                }
            } else if (320.0..=390.0).contains(&frame) && n%5==0 {
                self.bind_route(ctx,if phase==0 {FX_1282_7} else {FX_1285_7},JOINT_34,d,60.0);
            }
        }
    }

    // 0x810885C2/DE: beam + row 45. Row 94 is a travelling sound producer
    // (0x8116EACC), not two stationary row-87 explosions on every update.
    fn emit_sweeping_flame_beam(&mut self,ctx:&mut MonsterContext<'_>,phase:u8,(pos,yaw):([f32;3],u16)) {
        self.source_shot(ctx,ATTACK_SDT_45.0,pos,yaw,phase);
        if self.sweep_tick%17==0 { self.travel_sound(ctx,pos,ctx.yaw(),phase); }
        self.sweep_tick=self.sweep_tick.wrapping_add(1);
    }

    /// Advance all live timed effects (`Pulses`), continuous mouth roar vortexes (`sub_8116BC8E`),
    /// and moving projectiles (`dt` in 60 Hz GU frames).
    pub fn update(&mut self, ctx: &mut MonsterContext<'_>, dt: f32, scene_clock:f32, solar_motion:Option<(f32,f32)>) {
        if dt <= 0.0 {
            return;
        }
        // Same source span as helper spit. Inactive areas must not pause the shared phase.
        self.last_ticks=((scene_clock-dt)*0.5) as u32;
        self.ticks=(scene_clock*0.5) as u32;
        self.advance_field(ctx,dt);
        self.rear_jets.retain(|(id,fx)| {
            if fx.alive() {return true;}
            ctx.cancel_world_attack(*id);
            false
        });
        self.mobile_audio.retain_mut(|a| {
            let old=a.age;
            a.age=(a.age+dt*0.5).min(25.0);
            a.position=world_offset(a.position,Angle::from_units(a.yaw),[0.0,0.0,EMD[156].floats[0]*(a.age-old)]);
            if old<15.0 && a.age>=15.0 { Self::play_sfx(ctx,a.sound,a.position); }
            a.age<25.0
        });
        self.advance_solar(ctx,solar_motion,scene_clock,dt);
        for _ in self.last_ticks..self.ticks {
            self.gusts.retain_mut(|g| {
                g.age+=1;
                Self::gust_key(g);
                g.age<60
            });
        }
        self.advance_wave(ctx,dt);
        if let Some((t,limit))=self.roar_clock {
            let end=(t+dt*0.5).min(limit as f32);
            // HDE 5: after 4 GU frames, active for 10. Test the live
            // joint over that window, not an extra full-body AoE at startup.
            if end>=2.0 && t<7.0 {
                let (at,_)=Self::throat(ctx,50.0);
                frontier_reaction::trigger_radial_wave(ctx.character().area(),at,
                    ctx.simulation_position(),1300.0,SpecialKind::SuperRoar);
            }
            self.roar_clock=if end<limit as f32 {Some((end,limit))} else {None};
        }
        if let Some(t)=self.jet {
            let end=(t+dt*0.5).min(130.0);
            let (p,axis)=Self::throat(ctx,EMD[167].floats[1]);
            let old=core::mem::replace(&mut self.jet_pos,p);
            if end>=5.0 && t<125.0 {
                let point=|n:f32| -> [f32;3] {
                    let u=((n-t)*2./dt).clamp(0.,1.);
                    core::array::from_fn(|i|old[i]+(p[i]-old[i])*u)
                };
                frontier_reaction::wave_segment(ctx.character().area(),point(5.),point(125.),
                    ctx.simulation_position(),800.0,SpecialKind::SuperRoar,Some((93,axis)));
            }
            if end>=125.0 {
                if let Some(id)=self.throat_contact.take(){ctx.cancel_world_attack(id);}
            } else if let Some(id)=self.throat_contact {
                if !ctx.sustain_world_attack_swept(id,p) {ctx.sustain_world_attack(id,p);}
            }
            // 8116C2B4, 8116C364: test modulo before increment, including counter 130.
            for n in ((t/5.) as u16+1)..=((end/5.) as u16) {
                self.jet_child(ctx, (n as f32*5.-t)*2.);
            }
            if end>=130.0 {self.end_jet(ctx);} else {self.jet=Some(end);}
        }
        self.advance_effects(ctx, dt);
        struct Impact {
            fx1: usize,
            fx2: Option<usize>,
            fx3: Option<usize>,
            pool: Option<(usize, f32)>,
            sfx1: Option<u8>,
            sfx2: Option<u8>,
            shake: Option<(u16, u16, u16)>,
            pos: [f32; 3],
            yaw: u16,
            row: Option<u16>,
            scale: f32,
        }
        let mut impacts: Vec<Impact> = Vec::new();
        let mut trails: Vec<(usize, [f32; 3], u16)> = Vec::new();
        let mut delayed_sfx: Vec<(u8, [f32; 3])> = Vec::new();

        self.projectiles.retain_mut(|p| {
            let discrete=matches!(p.row,r if r==ATTACK_SDT_23.0 || r==ATTACK_SDT_18.0 || r==ATTACK_SDT_41.0 ||
                r==ATTACK_SDT_43.0 || r==ATTACK_SDT_86.0 || r==ATTACK_SDT_13.0 ||
                r==ATTACK_SDT_29.0 || r==ATTACK_SDT_31.0 || r==ATTACK_SDT_32.0 || r==ATTACK_SDT_45.0);
            let mut dt=if discrete {((self.ticks-self.last_ticks)*2) as f32} else {dt};
            if p.delay > 0.0 {
                p.delay -= dt;
                if p.delay > 0.0 {
                    return true;
                }
                if p.row!=ATTACK_SDT_13.0 && p.row!=ATTACK_SDT_32.0 && p.fx.is_none() && !is_red_crack_route(p.shell_fx) {
                    p.fx = Effect::new(p.shell_fx, Anchor::RotatedWorld(p.pos, [0, p.yaw, 0]));
                    p.pulses = Pulses::start(p.shell_fx, p.pos, p.yaw);
                }
                // 8116D356 decrements before testing. The first step is on -1.
                dt=if p.row==ATTACK_SDT_29.0 {2.-p.delay} else {(-p.delay).min(dt)};
                if p.row==ATTACK_SDT_29.0 {
                    // Delay elapses before the first fall step, including a partial GU frame.
                    delayed_sfx.push((47+((unsafe {crate::random_u32()}&1) as u8),Self::floor_pos(ctx,p.pos)));
                }
                if p.shell_fx == FX_1286_5 {
                    delayed_sfx.push((35, p.pos));
                }
                p.contact = ctx.spawn_world_attack(&WorldAttack {
                    row: p.row,
                    position: p.pos,
                    scale: p.scale,
                    yaw: p.yaw,
                    delay: 0.0,
                    elapsed: 0.0,
                    damage_flags: 0,
                });
                if p.row==ATTACK_SDT_13.0 && let (Some(id),Some(serial))=(p.contact,crate::contact_readback::serial()) {
                    crate::contact_readback::remember(ctx,id,p.row,true,serial);
                }
            }
            // A lost shell cannot renew or sweep its contact, including a
            // replacement on a growth tick. Ownership is checked by SDK release.
            if (p.breath_group.is_some() || p.row==ATTACK_SDT_23.0) && !p.fx.as_ref().is_some_and(Effect::alive) {
                p.stop_contact(ctx);
                return false;
            }
            let previous=p.pos;
            // Shell born inside a long update consumes only its post-birth remainder.
            let dt=if p.row==ATTACK_SDT_82.0 && p.age<0. {
                let remainder=(dt+p.age).max(0.);
                p.age=0.;
                remainder
            } else {dt};
            let storm=p.row==ATTACK_SDT_23.0;
            let dt=if storm {dt.min(p.life-p.age)} else {dt};
            p.age += dt;
            if p.age >= p.life && p.row!=ATTACK_SDT_82.0 && !storm {
                if p.row==ATTACK_SDT_45.0 && let Some(fx)=p.fx.take() {
                    fx.finish_naturally();
                }
                p.stop_contact(ctx);
                return false;
            }
            let stepped=p.row==ATTACK_SDT_13.0 || p.row==ATTACK_SDT_29.0 ||
                p.row==ATTACK_SDT_43.0 || p.row==ATTACK_SDT_86.0;
            if stepped {
                let side=p.row==ATTACK_SDT_43.0;
                for n in ((p.age-dt)*0.5) as u32..(p.age*0.5) as u32 {
                    // SDT 13, 8116CC0E..CC78: sample the OLD position for
                    // every source tick. Off the platform the kill plane drops
                    // by 2000, allowing a mouth jet to enter from outside.
                    let jet_floor=if p.row==ATTACK_SDT_13.0 {
                        let inside=crate::stage439::inside_arena_floor(p.pos[0],p.pos[2]);
                        let ground=Self::floor_pos(ctx,p.pos)[1];
                        Some(if inside {ground} else {ground-2000.})
                    } else {None};
                    for k in 0..3 {p.pos[k]+=p.vel[k];}
                    p.vel[1]+=p.gravity;
                    if jet_floor.is_some_and(|floor|p.pos[1]<=floor) {
                        p.stop_contact(ctx);
                        return false;
                    }
                    // 8116D8E8 reads the global halfword, unlike the object's own sound counter.
                    let clock=self.ticks.wrapping_sub((p.age*0.5) as u32-n)&0xffff;
                    if side && clock%3==0 {
                        let at=world_offset(p.pos,Angle::from_units(p.yaw),[0.,0.,100.]);
                        if crate::stage439::inside_arena_floor(at[0],at[2]) {
                            let ground=Self::floor_pos(ctx,at);
                            Self::scaled(if p.shell_fx==FX_1280_15 {FX_1280_19}else{FX_1283_19},ground,p.yaw,p.scale);
                            let _=ctx.spawn_world_attack(&WorldAttack{row:ATTACK_SDT_76.0,position:ground,
                                scale:1.,yaw:p.yaw,delay:0.,elapsed:0.,damage_flags:0});
                        }
                    }
                    if side && (n+1)%10==0 {
                        let cue=if p.shell_fx==FX_1280_15 {21} else {23};
                        delayed_sfx.push((cue+((unsafe{crate::random_u32()}&1) as u8),p.pos));
                    }
                }
                if let Some((route,fx))=&mut p.shadow {
                    let ground=Self::floor_pos(ctx,p.pos);
                    if let Some(f)=fx {f.move_to(ground,[0,p.yaw,0]);}
                    else {
                        *fx=Effect::new(*route,Anchor::ScaledWorld{position:ground,angles:[0,p.yaw,0],
                            scale:if p.row==ATTACK_SDT_29.0 {5.} else {p.scale}});
                    }
                }
            } else if p.row==ATTACK_SDT_23.0 {
                // 8116D116 rotates before translating. One FZ tick per two GU frames.
                let cfg=EMD[151];
                let turn=degrees(i32::from(cfg.shorts[2])) as u16;
                for n in ((p.age-dt)*0.5) as u32..(p.age*0.5) as u32 {
                    p.yaw=p.yaw.wrapping_add(turn);
                    p.pos=world_offset(p.pos,Angle::from_units(p.yaw),[0.,0.,cfg.floats[0]]);
                    if (n+1)%20==0 {delayed_sfx.push((39,p.pos));}
                    // Sample each source tick, including the final move before 8116D224.
                    if let Some(fx)=&p.fx {fx.move_to(p.pos,[0,p.yaw,0]);}
                    if let Some(clock)=&mut p.pulses {clock.advance(2.,p.pos,p.yaw);}
                }
                if p.age>=p.life {
                    p.stop_contact(ctx);
                    return false;
                }
            } else if p.row==ATTACK_SDT_82.0 {
                // Integrated at source tick boundaries. Tick 14 sets -v/14 AFTER moving.
                let travel=|age:f32| {
                    let x=(age*0.5-4.0).clamp(0.0,25.0);
                    let tail=(x-11.0).max(0.0);
                    let n=tail as u32 as f32;
                    x-(n*(n-1.0)*0.5+n*(tail-n))/14.0
                };
                // 8116B750, 8116E6A8: 4..=22 inclusive. GU's retained
                // sphere can translate but cannot resize. Rebind at the
                // prior centre with its original age; the normal SDK sweep
                // below connects it to the new centre. Never restart delay.
                let tick=(p.age*0.5) as u32;
                if tick>=4 && p.age-dt<56. {
                    let steps=(tick.min(22)-3) as f32;
                    let scale=0.5+steps*((EMD[167].floats[0]*3.0-0.5)/18.0);
                    if scale != p.scale {
                        // 8116E6A8 advances scale independently of native contact allocation.
                        p.scale = scale;
                        if let Some(next) = ctx.spawn_world_attack(&WorldAttack {
                            row:p.row, position:p.pos, scale, yaw:p.yaw, elapsed:p.age,
                            delay:0.0, damage_flags:0
                        }) {
                            p.stop_contact(ctx);
                            p.contact=Some(next);
                        }
                    }
                }
                let d=travel(p.age)-travel(p.age-dt);
                for j in 0..3 {p.pos[j]+=p.vel[j]*d;}
                if p.age>=8. && p.age-dt<56. {
                    let d=travel(p.age.min(56.))-travel(p.age-dt);
                    let end=core::array::from_fn(|i|previous[i]+p.vel[i]*d);
                    frontier_reaction::wave_segment(ctx.character().area(),previous,end,
                        ctx.simulation_position(),500.*p.scale,SpecialKind::SuperRoar,Some((82,p.yaw)));
                }
                // Sustain renews duration. Stop the HTS after delay 8 + duration 48.
                if p.age>=56.0 {p.stop_contact(ctx);}
                if p.age>=p.life {return false;}
            } else {
                p.vel[1] += p.gravity * dt;
                for j in 0..3 {p.pos[j]+=p.vel[j]*dt;}
                if let Some(group)=p.breath_group {
                    let helper=p.row==ATTACK_SDT_32.0;
                    if helper && crate::stage439::inside_arena_floor(p.pos[0],p.pos[2]) {
                        p.pos[1]=p.pos[1].max(0.); // st439 arena plane, 8116D640
                    }
                    // 8116D55E, D62C, DBE2. Elapsed consumes the HDE delay
                    // once; the independent source timer owns the remaining life.
                    let growth=if helper {EMD[156].floats[3]}else{0.05};
                    let scale=1.+growth*((p.age*0.5) as u32 as f32);
                    if scale!=p.scale {
                        // HTS 31 has a local -400 Z centre. Rebase it before
                        // sweeping to prevent a gap when its scale changes.
                        let position=if p.row==ATTACK_SDT_31.0 {
                            world_offset(previous,Angle::from_units(p.yaw),[0.,0.,400.*(scale-p.scale)])
                        } else {previous};
                        if let Some(id)=ctx.spawn_world_attack(&WorldAttack{
                            row:p.row,position,scale,yaw:p.yaw,elapsed:p.age.min(6.),
                            delay:0.,damage_flags:0
                        }) {
                            frontier_reaction::record_breath(ctx,group,id,p.row);
                            p.stop_contact(ctx);
                            p.contact=Some(id);
                            p.scale=scale;
                        }
                    }
                }
            }

            if let Some(tfx) = p.trail_fx {
                p.trail_cd = (p.trail_cd - dt).max(0.0);
                if p.trail_cd <= 0.0 {
                    p.trail_cd = 6.0;
                    trails.push((tfx, p.pos, p.yaw));
                }
            }

            let fan=p.row==ATTACK_SDT_18.0 || p.row==ATTACK_SDT_41.0;
            if fan {
                // 8116CDBE: 1193 (clip 193) alone selects /3. Normal 154 and 161 use /2.
                for tick in self.last_ticks..self.ticks {
                    if tick&1!=0 {continue;}
                    let elapsed=2.*((tick-self.last_ticks+1) as f32);
                    let at=core::array::from_fn(|i|previous[i]+p.vel[i]*elapsed);
                    let tip=world_offset(at,Angle::from_units(p.yaw),[0.,0.,300.]);
                    if crate::stage439::inside_arena_floor(tip[0],tip[2]) {
                        trails.push((FX_1286_19,Self::floor_pos(ctx,tip),p.yaw));
                    }
                }
            }
            let on_stage=p.row==ATTACK_SDT_13.0 || !(fan||stepped)
                || crate::stage439::inside_arena_floor(p.pos[0],p.pos[2]);
            if stepped && !on_stage {p.stop_contact(ctx);return false;}
            let floor=if p.detonate_on_ground && on_stage {
                let mut probe=p.pos;
                if stepped {probe[1]=probe[1].max(1000.);}
                Self::floor_pos(ctx,probe)[1]
            } else {0.0};
            if p.detonate_on_ground && on_stage && p.pos[1]<=floor+if fan||stepped {0.0} else {26.0} {
                p.pos[1] = floor;
                p.stop_contact(ctx);
                impacts.push(Impact {
                    fx1: p.impact_fx,
                    fx2: p.extra_impact_fx,
                    fx3: p.third_impact_fx,
                    pool: p.lingering_pool,
                    sfx1: if fan {Some(35+((unsafe { crate::random_u32() }&1) as u8))} else {p.impact_sfx},
                    sfx2: p.impact_sfx2,
                    shake: p.shake,
                    pos: p.pos,
                    yaw: p.yaw,
                    row: p.impact_row,
                    scale: p.impact_scale,
                });
                return false;
            }

            // 810885C2 is a world emission with its own EFL travel. Only
            // the independent row 45 sphere advances by 120 per source tick.
            if !storm && p.row!=ATTACK_SDT_45.0 && let Some(fx) = &p.fx {
                fx.move_to(p.pos, [0, p.yaw, 0]);
            }
            if !storm && let Some(pulses) = &mut p.pulses {
                pulses.advance(dt, p.pos, p.yaw);
            }
            if let Some(id) = p.contact {
                // HTS 15 is a vertical capsule. Only spheres accept the SDK sweep.
                if storm || !ctx.sustain_world_attack_swept(id, p.pos) {
                    ctx.sustain_world_attack(id, p.pos);
                }
            }
            true
        });
        for shot in crate::coop::take_spits(ctx.actor_address()) {
            self.helper_spit(ctx,shot);
        }
        // End only the exhausted stream. Helpers can still be firing while
        // the main action changes. Replacement serials stay in the same group.
        frontier_reaction::retire_empty_breaths(ctx.actor_address());

        for (cue, pos) in delayed_sfx {
            Self::play_sfx(ctx, cue, pos);
        }
        for (tfx, pos, yaw) in trails {
            self.emit_burst(tfx, pos, yaw);
        }
        for imp in impacts {
            let side=imp.row==Some(ATTACK_SDT_44.0);
            let show=|this:&mut Self,route| {
                if side {Self::scaled(route,imp.pos,imp.yaw,EMD[120].floats[3]);}
                else {this.emit_burst(route,imp.pos,imp.yaw);}
            };
            show(self,imp.fx1);
            if let Some(fx2) = imp.fx2 {
                show(self,fx2);
            }
            if let Some(fx3) = imp.fx3 {
                show(self,fx3);
            }
            if let Some((pool_fx, pool_ttl)) = imp.pool {
                self.emit_timed(pool_fx, imp.pos, imp.yaw, pool_ttl);
            }
            if let Some(s1) = imp.sfx1 {
                Self::play_sfx(ctx, s1, imp.pos);
            }
            if let Some(s2) = imp.sfx2 {
                Self::play_sfx(ctx, s2, imp.pos);
            }
            if let Some((frames, peak, range)) = imp.shake {
                native::trigger_camera_shake(imp.pos, frames, peak, range);
            }
            if let Some(blast_row) = imp.row
                && let Some(id) = ctx.spawn_world_attack(&WorldAttack {
                    row: blast_row,
                    position: imp.pos,
                    scale: imp.scale,
                    yaw: imp.yaw,
                    delay: 0.0,
                    elapsed: 0.0,
                    damage_flags: 0,
                })
            {
                self.push_handle(ctx, id);
            }
        }
    }

    /// Spawn a callback-driven Family 154 SDT row + its authentic Normal MHF-Z floor-snapped VFX, SFX, & projectiles!
    pub fn spawn_sdt_row(
        &mut self,
        ctx: &mut MonsterContext<'_>,
        clip: u16,
        frame_marker: u16,
        phase: u8,
        row: u16,
        flags: u8,
        elapsed: f32,
    ) {
        if row==ATTACK_SDT_39.0 {
            // 8116D7E4: a single MAA2 serial straddles 1164 and 1173.
            if clip==164 && self.landing_contact.is_none() {
                self.landing_contact=crate::contact_readback::attached(ctx,row,elapsed);
            }
            return;
        }
        if row==ATTACK_SDT_35.0 || row==ATTACK_SDT_36.0 {
            self.stop_dive(ctx);
            self.dive_contact=crate::contact_readback::attached(ctx,row,elapsed);
            return;
        }
        if row == ATTACK_SDT_48.0 || row == ATTACK_SDT_50.0 {
            // 810833F8 and 81083688: one serial even across 10->9 or 17->18.
            self.stop_travel(ctx);
            self.travel_contact=crate::contact_readback::attached(ctx,row,elapsed);
            return;
        }
        if row == ATTACK_SDT_49.0 || row == ATTACK_SDT_51.0 {
            self.stop_travel(ctx);
        }
        if row==ATTACK_SDT_93.0 {return;} // paired with 166:60, owned by begin_jet
        if row == ATTACK_SDT_59.0 || row == ATTACK_SDT_5.0 {
            self.trigger_special(ctx, clip, frame_marker, phase, 0, elapsed);
            return;
        }
        // 81088BA0..81088C12: impact and tremor share the projected actor
        // root. Only the phase-2 parent at 81088CF2 uses the 1.3 scale.
        if matches!(clip,153|168|176) && (row==ATTACK_SDT_60.0 || row==ATTACK_SDT_38.0
            || row==ATTACK_SDT_28.0 || row==ATTACK_SDT_37.0) {
            let mut position=ctx.simulation_position();
            if clip==168 {position[1]=1000.;position=Self::floor_pos(ctx,position);}
            let enhanced=row==ATTACK_SDT_60.0 && phase>0;
            let (row,scale)=if enhanced {
                frontier_reaction::arm_special(ctx.actor_address(),SpecialKind::SuperTremor,40.);
                frontier_reaction::trigger_radial_wave(ctx.character().area(),position,
                    ctx.simulation_position(),2200.*1.3,SpecialKind::SuperTremor);
                Self::quake_fx(position,ctx.simulation_position(),ctx.yaw(),1.3);
                (ATTACK_SDT_7.0,1.3)
            } else {(row,1.)};
            if let Some(id)=ctx.spawn_world_attack(&WorldAttack{row,position,scale,yaw:ctx.yaw(),
                delay:0.,elapsed,damage_flags:0}) {self.push_handle(ctx,id);}
            return;
        }
        if row == ATTACK_SDT_60.0 || row == ATTACK_SDT_7.0 {
            if clip==160 {
                // 81087AC6/81087B7A: both the strike and its vibration use the
                // same planted foot. 81087E1C/54 replace 60 with 7 after awakening.
                let (joint,scale)=if frame_marker==122 {(JOINT_27,1.1)} else {(JOINT_22,1.3)};
                let position=Self::impact_floor(ctx,joint);
                let (row,scale)=if phase==0 {(ATTACK_SDT_60.0,1.0)} else {
                    frontier_reaction::arm_special(ctx.actor_address(),SpecialKind::SuperTremor,40.0);
                    frontier_reaction::trigger_radial_wave(ctx.character().area(),position,
                        ctx.simulation_position(),2200.*scale,SpecialKind::SuperTremor);
                    Self::quake_fx(position,ctx.simulation_position(),ctx.yaw(),scale);
                    (ATTACK_SDT_7.0,scale)
                };
                if let Some(id)=ctx.spawn_world_attack(&WorldAttack{
                    row,position,scale,yaw:ctx.yaw(),delay:0.0,elapsed,damage_flags:0
                }) {self.push_handle(ctx,id);}
                return;
            }
            self.trigger_special(ctx, clip, frame_marker, phase, 2, elapsed);
            return;
        }
        if row == ATTACK_SDT_61.0 || row == ATTACK_SDT_8.0 {
            if clip==161 {
                let pos=ctx.simulation_position();
                let super_wind=phase==1 && self.permanent_rage;
                let row=if super_wind {ATTACK_SDT_8.0} else {ATTACK_SDT_61.0};
                if super_wind {
                    self.super_wind_fx(pos,ctx.yaw(),1.5);
                    frontier_reaction::arm_special(ctx.actor_address(),SpecialKind::SuperWind,40.);
                    frontier_reaction::trigger_radial_wave(ctx.character().area(),pos,pos,1500.,SpecialKind::SuperWind);
                }
                if let Some(id)=ctx.spawn_world_attack(&WorldAttack{row,position:pos,scale:1.5,
                    yaw:ctx.yaw(),delay:0.,elapsed,damage_flags:0}) {self.push_handle(ctx,id);}
                return;
            }
            if matches!(clip,37|151|154|158|174) {
                let position=match clip {
                    37=>Self::floor_pos(ctx,ctx.simulation_position()),
                    151=>Self::impact_floor(ctx,JOINT_43),
                    174=>{
                        let mut p=Self::root_offset(ctx,800.);
                        p[1]=1000.;
                        Self::floor_pos(ctx,p)
                    }
                    _=>ctx.simulation_position(),
                };
                if clip==151 {self.storm_origin=Some(position);self.emit_burst(if phase==0 {FX_1281_0} else {FX_1284_0},position,0);}
                let scale=if clip==174 {1.} else {1.5};
                let enhanced=phase==1 && self.permanent_rage;
                let row=if enhanced {
                    self.super_wind_fx(position,ctx.yaw(),scale);
                    frontier_reaction::arm_special(ctx.actor_address(),SpecialKind::SuperWind,40.);
                    frontier_reaction::trigger_radial_wave(ctx.character().area(),position,
                        ctx.simulation_position(),1000.*scale,SpecialKind::SuperWind);
                    ATTACK_SDT_8.0
                } else {ATTACK_SDT_61.0};
                if let Some(id)=ctx.spawn_world_attack(&WorldAttack{
                    row,position,scale,yaw:ctx.yaw(),delay:0.,elapsed,damage_flags:0,
                }) {self.push_handle(ctx,id);}
                return;
            }
            self.trigger_special(ctx, clip, frame_marker, phase, 3, elapsed);
            return;
        }

        let floor_origin = Self::floor_pos(ctx, ctx.simulation_position());
        let yaw = ctx.yaw();
        let mut world_pos = floor_origin;
        let mut world_scale = 1.15f32;


        match row {
            r if r==ATTACK_SDT_11.0 => {
                // 0x8116CBCE cancels the 41 attached shapes at EMD[148].shorts[1].
                if let Some(prev)=self.body11.take(){crate::contact_readback::cancel(ctx,prev);}
                self.body11=crate::contact_readback::attached(ctx,row,elapsed);
                return;
            }
            r if r==ATTACK_SDT_10.0 => {} // attached, no extra floor explosion
            r if r==ATTACK_SDT_12.0 => {
                // 81086250 / 81086368: roar visual, not another 1300-radius knockdown.
                if clip==148 {
                    self.begin_wave(ctx,148,phase==0 && !self.permanent_rage,elapsed);
                }
                world_pos=ctx.simulation_position();
                world_scale=1.0;
                self.emit_burst(FX_1283_17,world_pos,0);
                self.emit_burst(FX_1285_10,world_pos,0);
            }
            r if r==ATTACK_SDT_18.0 => {
                self.launch_fan_154(ctx);
                return;
            }
            // `3:14` (`clip 161@136` `SDT_41`, `sub_81087EA0`): crouching wing-flap wind wave + Black Energy Sphere fan!
            r if r == ATTACK_SDT_41.0 => {
                self.launch_fan_161(ctx, phase);
                return;
            }
            // Milestone sky sun-sphere nuke (`3:2 / 3:3` `clip 162@168` `SDT_21`, `0x8116AA8C -> 0x8116CF54`)!
            r if r == ATTACK_SDT_21.0 => {
                self.begin_solar(ctx,phase,false);
                forge::log::prelude::info!("em240 solar charge clip={} joint34={:?}",clip,self.solar.as_ref().map(|s|s.origin));
                return;
            }
            // 0x8108747A: only the 15 attached volumes of 20. Wind is a separate row.
            r if r==ATTACK_SDT_20.0 => {}
            // Body contacts: no extra slash, ring or fire sheet on top of PAC.
            r if r==ATTACK_SDT_24.0 || r==ATTACK_SDT_25.0 => {}
            // Aimed fireballs:
            // - `clip 50@22` (`3:42`): standard aerial fireball (`SDT_86`)
            // 152@260: central pulse field, independent of 153 rain impacts.
            r if r==ATTACK_SDT_27.0 && clip==152 => {
                // 81086D68: row 27 and the 200-tick emitter share the same point.
                let Some(m)=ctx.character().joint_transform(JOINT_0 as u16) else {return;};
                let at=transform_offset(&m,[50.,0.,600.]);
                self.emit_timed(if phase==0 {FX_1281_1} else {FX_1284_1},at,yaw,400.);
                self.start_field(ctx,row,at,yaw,elapsed);
                return;
            }
            r if r==ATTACK_SDT_86.0 => {
                if let Some(m)=ctx.character().joint_transform(JOINT_34 as u16) {
                    self.create_shot(ctx,row,transform_offset(&m,[0.,0.,80.]),yaw,phase,0.);
                }
                return;
            }
            // 0x8108848C through 0x81088540, root offsets +2000 and +1000.
            r if r==ATTACK_SDT_79.0 => {
                self.sweep_tick=0;
                let at=Self::root_offset(ctx,2000.0);
                self.emit_burst(if phase==0 {FX_1280_10} else {FX_1283_10},at,yaw);
                self.emit_burst(if phase==0 {FX_1282_0} else {FX_1285_0},Self::root_offset(ctx,1000.0),yaw);
                if let Some(id)=ctx.spawn_world_attack(&WorldAttack{row,position:at,scale:1.0,yaw,delay:0.0,elapsed,damage_flags:0}) {
                    self.push_handle(ctx,id);
                }
                return;
            }
            // Legacy key for source controller 83.
            r if r==ATTACK_SDT_33.0 || r==ATTACK_SDT_34.0 => {
                let first=r==ATTACK_SDT_33.0;
                world_pos=Self::impact_floor(ctx,if first {JOINT_27} else {JOINT_22});
                world_scale=if first {1.1} else {1.3};
                if first {
                    Self::scaled(FX_1286_0,world_pos,yaw,world_scale);
                } else {
                    let held=Effect::new(FX_1286_1,Anchor::ScaledWorld{
                        position:world_pos,angles:[0,yaw,0],scale:world_scale
                    });
                    self.palm=Some((world_pos,yaw,held));
                }
            }
            r if r == ATTACK_SDT_43.0 => {
                if let Some(p)=ctx.character().joint_position(JOINT_33 as u16) {
                    self.create_shot(ctx,row,p,yaw.wrapping_add(0x4000),phase,0.);
                }
                return;
            }
            r if r==ATTACK_SDT_46.0 => {
                self.begin_solar(ctx,phase,true);
                return;
            }
            r if r==ATTACK_SDT_49.0 => {}
            // Rush charge bite finisher (`clip 20@30..76` `SDT_51, 52`: `0x810838FC` — physical in P1, dark burst in P2!)
            // 81083928: row 51 follows the body. 81083968..39AE: each mouth
            // hit is a separate unscaled world sphere at J34, no floor projection.
            r if r == ATTACK_SDT_51.0 => {}
            r if r == ATTACK_SDT_52.0 => {
                let Some(pos) = ctx.character().joint_position(JOINT_34 as u16) else { return; };
                world_pos = pos;
                world_scale = 1.0;
                self.emit_burst(if phase == 0 { FX_1280_1 } else { FX_1283_1 }, pos, yaw);
            }

            r if r==ATTACK_SDT_90.0=>{}
            r if r==ATTACK_SDT_54.0=>{
                let Some(m)=ctx.character().joint_transform(JOINT_34 as u16) else {return;};
                world_pos=transform_offset(&m,[0.,300.,200.]);
                world_scale=1.;
                self.emit_burst(if phase==0 {FX_1280_1} else {FX_1283_1},world_pos,0);
            }
            r if r==ATTACK_SDT_88.0 || r==ATTACK_SDT_58.0 => {
                let (j,offset,angle)=if r==ATTACK_SDT_88.0 {
                    (JOINT_34,[0.0;3],yaw)
                } else {(JOINT_33,[50.0,200.0,150.0],0)};
                let Some(m)=ctx.character().joint_transform(j as u16) else {return;};
                world_pos=transform_offset(&m,offset);
                world_scale=1.0;
                self.emit_burst(if phase==0 {FX_1280_1} else {FX_1283_1},world_pos,angle);
            }
            _ => {}
        }

        let id = if is_bone_bound_row(row) {
            crate::contact_readback::attached(ctx,row,elapsed)
        } else {
            let _ = flags;
            ctx.spawn_world_attack(&WorldAttack {
                row,
                position: world_pos,
                scale: world_scale,
                yaw,
                delay: 0.0,
                elapsed,
                damage_flags: 0,
            })
        };
        if let Some(h) = id {
            self.push_handle(ctx, h);
        }
    }

    /// Dispatch `sub_81169EE0(actor, kind)` special reaction wave (Super Roar `165` / Super Tremor `166` / Super Wind `167`)
    /// with authentic MHF-Z bank `3504` + `1281/1284` + 3D flying stone shockwaves snapped to the arena floor!
    pub fn trigger_special(
        &mut self,
        ctx: &mut MonsterContext<'_>,
        clip: u16,
        frame_marker: u16,
        phase: u8,
        kind: u8,
        elapsed: f32,
    ) {
        if clip==151 && kind==3 && frame_marker==176 {self.storm_151(ctx,phase);return;}
        let bucket = frame_marker;
        if self.last_special_stamp == (clip, kind, bucket) {
            return;
        }
        self.last_special_stamp = (clip, kind, bucket);

        let rage = self.permanent_rage;
        let monster_pos = ctx.simulation_position();
        let floor_pos = Self::floor_pos(ctx, monster_pos);
        let mut pos = floor_pos;
        let yaw = ctx.yaw();
        let area = ctx.character().area();

        let (row, scale, special_kind) = match kind {
            // 0: Roar / Super Roar (`165`, `Row 5` `0x8116BC8E`)
            0 => {
                // +0xAA6 in 810888FE is rage, owned by the current Frontier phase.
                let enhanced = phase >= 1 || rage;
                if matches!(clip,166|167) && enhanced {
                    self.begin_wave(ctx,clip,false,elapsed);
                    self.begin_jet(ctx,elapsed);
                    return;
                }
                if matches!(clip,166|167) && self.walk_cry {return;}
                let super_roar=enhanced && matches!(clip,32|36|157);
                pos=Self::throat(ctx,50.0).0;
                self.begin_wave(ctx,clip,!super_roar,elapsed);
                if super_roar {
                    frontier_reaction::new_roar();
                    self.roar_clock=Some((elapsed*0.5,if clip==32 {30} else if clip==36 {35} else {50}));
                    (ATTACK_SDT_5.0, 1.3, Some(SpecialKind::SuperRoar))
                } else {
                    (ATTACK_SDT_59.0, 1.0, None)
                }
            }
            // 1: Flame shockwave burst
            1 => {
                self.emit_burst(if phase >= 1 { FX_1283_10 } else { FX_1280_10 }, floor_pos, yaw);
                self.emit_ground_shatter_rocks(phase, floor_pos, yaw);
                if !crate::data::shakes(clip).iter().any(|s|s.0==frame_marker) { native::trigger_camera_shake(floor_pos, 52, 15, 5000); }
                (ATTACK_SDT_12.0, 1.2, None)
            }
            // 2: Tremor / Super Tremor (`166`, `Row 7` `0x8116A73A` — neutral dust/pebbles in P1; `FX_3504_10/11` in P2!)
            2 => {
                let super_tremor = phase >= 1;
                let slam_floor = Self::chest_floor_pos(ctx, 200.0);
                pos = slam_floor;
                self.emit_ground_dust_airwave(phase, slam_floor, yaw);
                self.emit_ground_shatter_rocks(phase, slam_floor, yaw);
                if super_tremor {
                    Self::quake_fx(slam_floor,monster_pos,yaw,1.25);
                    if !crate::data::shakes(clip).iter().any(|s|s.0==frame_marker) { native::trigger_camera_shake(slam_floor, 78, 22, 6200); }
                    frontier_reaction::trigger_radial_wave(
                        area,
                        slam_floor,
                        monster_pos,
                        2600.0,
                        SpecialKind::SuperTremor,
                    );
                    (ATTACK_SDT_7.0, 1.25, Some(SpecialKind::SuperTremor))
                } else {
                    if !crate::data::shakes(clip).iter().any(|s|s.0==frame_marker) { native::trigger_camera_shake(slam_floor, 58, 15, 5000); }
                    (ATTACK_SDT_60.0, 1.2, None)
                }
            }
            // 3: Wind / Super Wind (`167`, `Row 8` `0x8116A868` — radial airwave `FX_1281_6 / 1284_6` + 3D flying stones,
            // plus `FX_3504_12` ONLY on Super Wind, eliminating constant Phase 1 tornado vortexes!)
            3 => {
                let super_wind=phase==1 && rage;
                self.emit_ground_dust_airwave(phase, floor_pos, yaw);
                self.emit_ground_shatter_rocks(phase, floor_pos, yaw);
                if super_wind {
                    self.super_wind_fx(floor_pos,yaw,1.8);
                    if !crate::data::shakes(clip).iter().any(|s|s.0==frame_marker) { native::trigger_camera_shake(floor_pos, 56, 15, 5200); }
                    frontier_reaction::trigger_radial_wave(
                        area,
                        floor_pos,
                        monster_pos,
                        2100.0,
                        SpecialKind::SuperWind,
                    );
                    (ATTACK_SDT_8.0, 1.8, Some(SpecialKind::SuperWind))
                } else {
                    if !crate::data::shakes(clip).iter().any(|s|s.0==frame_marker) { native::trigger_camera_shake(floor_pos, 38, 10, 4400); }
                    (ATTACK_SDT_61.0, 1.4, None)
                }
            }
            _ => return,
        };

        let scale=if clip==154 && kind==3 {1.5} else {scale};
        if let Some(sk) = special_kind {
            frontier_reaction::arm_special(ctx.actor_address(), sk, 40.0);
        }
        let id = if is_bone_bound_row(row) {
            crate::contact_readback::attached(ctx,row,elapsed)
        } else {
            ctx.spawn_world_attack(&WorldAttack {
                row,
                position: pos,
                scale,
                yaw,
                delay: 0.0,
                elapsed,
                damage_flags: 0,
            })
        };
        if let Some(h) = id {
            if row==ATTACK_SDT_59.0 && matches!(clip,166|167) {self.walk_cry=true;}
            self.push_handle(ctx, h);
        }
    }

    /// Drive authentic MHF-Z mouth-charge spheres/wisps (`sub_81169C56` pre-spit windows)
    /// and the joint-34 sweep in clip 163.
    pub fn update_breath_trails(
        &mut self,
        ctx: &mut MonsterContext<'_>,
        clip: u16,
        frame: f32,
        phase: u8,
        from: f32,
    ) {

        // 81085FF6..81086066: 122 has a joint-bound mouth emitter
        // in addition to the ground trace and the bite at key 106.
        if clip==122 && (76.0..106.0).contains(&frame) {
            for tick in self.last_ticks..self.ticks {
                if tick%2==0 {
                    self.bind_route(ctx,if phase==0 {FX_1280_2} else {FX_1283_2},JOINT_34,[0.0;3],20.0);
                }
            }
        }
        if clip==151 {
            for n in (self.last_ticks..self.ticks).map(|v|v&0xffff) {
                if (44.0..110.0).contains(&frame) && n%5==0 {
                    let j=[JOINT_41,JOINT_42,JOINT_43,JOINT_44][unsafe{crate::random_u32() as usize}&3];
                    if let Some(p)=ctx.character().joint_position(j as u16) {self.emit_burst(FX_1286_9,p,0);}
                }
                if (30.0..330.0).contains(&frame) && n%3==0 {
                    self.bind_route(ctx,if phase==0 {FX_1280_0} else {FX_1283_0},JOINT_34,[0.,0.,50.],30.);
                }
                if (30.0..200.0).contains(&frame) && n%5==0 {
                    self.bind_route(ctx,if phase==0 {FX_1282_6} else {FX_1285_6},JOINT_34,[0.,0.,50.],30.);
                }
            }
            return;
        }
        // 8116D71C / 8116D784. Row 35 rides into 174, row 36 is confined to 175.
        if (clip==174 && frame>=EMD[159].shorts[1] as f32)
            || (clip==175 && frame>=EMD[175].shorts[1] as f32) {self.stop_dive(ctx);}
        if clip==156 {
            self.spray_156(ctx,from,frame,phase);
            return;
        }
        if clip==163 {
            // 8108832A: J34 charge, J0 rear jet, sweeping muzzle, trailing haze.
            let now=Self::sweep_pose(ctx);
            let before=self.muzzle.replace(now).unwrap_or(now);
            for tick in self.last_ticks..self.ticks {
                let n=tick&0xffff;
                let w=(tick+1-self.last_ticks) as f32/(self.ticks-self.last_ticks) as f32;
                let frame=if w>=1. {frame}else{from+(frame-from)*w};
                if (30.0..170.0).contains(&frame) && n%3==0 {
                    self.bind_route(ctx,if phase==0 {FX_1280_0} else {FX_1283_0},JOINT_34,[0.;3],30.);
                }
                if (200.0..250.0).contains(&frame) && n%5==0 {
                    let p=Self::root_offset(ctx,-600.0);
                    let yaw=ctx.yaw();
                    // 810883F2/8400. Bound by both row 85 and the lifetime of its own jet.
                    if let Some(fx)=Effect::new(FX_1286_16,Anchor::World(p,yaw)) {
                        if let Some(id)=ctx.spawn_world_attack(&WorldAttack{row:ATTACK_SDT_85.0,position:p,
                            scale:1.0,yaw,delay:0.0,elapsed:0.0,damage_flags:0}) {
                            self.rear_jets.push((id,fx));
                        } else {fx.finish_naturally();}
                    }
                }
                if (286.0..344.0).contains(&frame) {self.emit_sweeping_flame_beam(ctx,phase,Self::source_pose(before,now,w));}
                if (390.0..510.0).contains(&frame) && n%5==0 {
                    self.bind_route(ctx,if phase==0 {FX_1282_7} else {FX_1285_7},JOINT_34,[0.,0.,80.],30.);
                }
            }
            return;
        }
        if clip==152 {
            for n in (self.last_ticks..self.ticks).map(|v|v&0xffff) {
                if (138.0..234.0).contains(&frame) {
                    if n%4==0 {self.bind_route(ctx,if phase==0 {FX_1280_95} else {FX_1283_95},JOINT_34,[0.;3],50.);}
                    if n%6==0 {self.bind_route(ctx,if phase==0 {FX_1282_6} else {FX_1285_6},JOINT_34,[0.;3],50.);}
                }
                if (256.0..310.0).contains(&frame) && n%3==0 {
                    // 8116ABFE / 8116D250: independent row 26, no attack row.
                    self.emit_timed(if phase==0 {FX_1282_2} else {FX_1285_2},ctx.simulation_position(),ctx.yaw(),400.);
                }
            }
            return;
        }
        if clip==162 {
            for n in (self.last_ticks..self.ticks).map(|v|v&0xffff) {
                if (168.0..356.0).contains(&frame) {
                    if n%3==0 {self.bind_route(ctx,if phase==0 {FX_1280_0} else {FX_1283_0},JOINT_34,[0.;3],20.);}
                    if n%5==0 {self.bind_route(ctx,if phase==0 {FX_1280_95} else {FX_1283_95},JOINT_34,[0.;3],40.);}
                }
                if (356.0..440.0).contains(&frame) && n%5==0 {
                    self.bind_route(ctx,if phase==0 {FX_1282_7} else {FX_1285_7},JOINT_34,[0.;3],30.);
                }
            }
            return;
        }

        // `3:15` (`clip 171@[148..210]` -> `clip 172@[0..72]`): live artillery cannon sphere (`FX_1280_9 / 1283_9`) held in mouth!
        if (clip==171 && frame>=148.) || (clip==172 && frame<74.) {
            for k in self.last_ticks..self.ticks {
                let n=k&0xffff;
                for (period,route) in [(3,if phase==0 {FX_1280_0} else {FX_1283_0}),
                                      (5,if phase==0 {FX_1280_95} else {FX_1283_95})] {
                    if n%period==0 {self.bind_route(ctx,route,JOINT_34,[0.,0.,80.],30.);}
                }
            }
            return;
        }

        let day=phase==0;
        let zero=if day {FX_1280_0}else{FX_1283_0};
        let smoke=if day {FX_1280_2}else{FX_1283_2};
        let spark=if day {FX_1282_6}else{FX_1285_6};
        for n in (self.last_ticks..self.ticks).map(|v|v&0xffff) {
            match clip {
                17|18=>{
                    if n%4==0 && (clip==18 || frame>=24.) {
                        self.bind_route(ctx,smoke,JOINT_34,[0.;3],30.);
                    }
                    if n%5==0 && (clip==18 || frame>=88.) {
                        self.emit_burst(FX_1286_13,ctx.simulation_position(),ctx.yaw());
                        if let Some(m)=ctx.character().joint_transform(JOINT_0 as u16) {
                            let offset=if clip==17 {[0.,0.,1000.]}else{[0.,300.,800.]};
                            self.emit_burst(FX_1286_12,transform_offset(&m,offset),ctx.yaw());
                        }
                    }
                }
                20 if frame<76. && n%4==0=>self.bind_route(ctx,smoke,JOINT_34,[0.;3],30.),
                45 if (60.0..236.0).contains(&frame) && n%4==0=>{
                    if let Some(p)=ctx.character().joint_position(JOINT_34 as u16){self.emit_burst(spark,p,0);}
                }
                50 if frame>=22.=>{
                    if n%3==0 {self.bind_route(ctx,zero,JOINT_34,[0.,0.,80.],30.);}
                    if n%5==0 {self.bind_route(ctx,if day {FX_1280_95}else{FX_1283_95},JOINT_34,[0.,0.,80.],30.);}
                }
                149=>{
                    if (184.0..224.0).contains(&frame) {
                        if n%2==0 {self.bind_route(ctx,smoke,JOINT_34,[0.,0.,30.],100.);}
                        if n%6==0 {self.bind_route(ctx,spark,JOINT_34,[0.,0.,30.],100.);}
                    }
                    if (232.0..310.0).contains(&frame) && n%3==0 &&
                        let Some(m)=ctx.character().joint_transform(JOINT_33 as u16) {
                        let p=transform_offset(&m,[-100.,10.,-150.]);
                        let yaw=Self::throat(ctx,50.).1;
                        self.emit_timed(if day {FX_1282_4}else{FX_1285_4},p,yaw,200.);
                        self.create_shot(ctx,ATTACK_SDT_13.0,p,yaw,phase,0.);
                    }
                    if (316.0..400.0).contains(&frame) && n%5==0 {
                        self.bind_route(ctx,if day {FX_1282_7}else{FX_1285_7},JOINT_34,[0.,0.,-30.],100.);
                    }
                }
                159 if n%4==0=>self.bind_route(ctx,smoke,JOINT_34,[0.;3],30.),
                168 if !day && n%5==0=>{
                    for j in [JOINT_20,JOINT_25] {
                        if let Some(p)=ctx.character().joint_position(j as u16) {self.emit_burst(FX_1283_18,p,0);}
                    }
                }
                // 81088732..AE: independent of the earlier contact threshold.
                164 if frame>=58. && n%3==0=>{
                    let mut p=Self::root_offset(ctx,800.);
                    p[1]=1000.;
                    self.emit_burst(FX_1286_7,Self::floor_pos(ctx,p),ctx.yaw());
                }
                175 if (130.0..156.0).contains(&frame) && n%2==0=>{
                    let mut p=Self::root_offset(ctx,1200.);
                    p[1]=1000.;
                    self.emit_burst(FX_1286_7,Self::floor_pos(ctx,p),ctx.yaw());
                }
                _=>{}
            }
        }
    }

    // Normal 8107B886 -> 8107B3B8, not the separate 8107AFF0 path.
    // 81D976CE takes a sampled world position. Only 81169C56 follows the bone.
    pub fn update_body_aura(&mut self,ctx:&MonsterContext<'_>,phase:u8,
        enraged:bool,scene_clock:f32,dt:f32) {
        const PICKS:[u16;27]=[4,5,6,9,10,11,19,20,21,24,25,26,29,30,31,32,38,39,40,42,43,44,45,46,47,48,49];
        let storm=phase>=1;
        let yaw=ctx.yaw();
        let at=|j:i16,d:[f32;3]|ctx.character().joint_transform(j as u16).map(|m|transform_offset(&m,d));
        let period=match (storm,enraged) {(false,false)=>6,(true,true)=>18,_=>12};
        for k in ((scene_clock-dt)*0.5) as u32..(scene_clock*0.5) as u32 {
            let t=k&0xffff;
            if storm && matches!(t%32,0|2|6) {
                let j=PICKS[(unsafe{crate::random_u32()} as usize)%PICKS.len()];
                if let Some(p)=ctx.character().joint_position(j) {self.emit_burst(FX_1284_5,p,yaw);}
            }
            if t%period==0 && let Some(p)=at(JOINT_2,[0.,-300.,0.]) {
                self.emit_burst(if storm {FX_1285_9}else{FX_1282_9},p,yaw);
            }
            if !enraged {continue;}
            if t%36==0 && let Some(p)=at(JOINT_33,[0.,-10.,130.]) {
                self.emit_burst(if storm {FX_1285_1}else{FX_1282_1},p,Self::snout_pose(ctx).1);
            }
            if matches!(t%62,0|15) {
                let x=if t%62==0 {35.} else {-35.};
                self.bind_route(ctx,FX_1286_22,JOINT_33,[x,40.,80.],100.);
            }
            for (j,d,angle,key) in [
                (JOINT_38,[300.,0.,0.],yaw.wrapping_sub(5461),10),
                (JOINT_42,[-300.,0.,0.],yaw.wrapping_add(5461),20),
                (JOINT_45,[0.,0.,-100.],yaw,0)] {
                for (interval,route) in [
                    (36,if storm {FX_1285_10}else{FX_1282_10}),
                    (56,if storm {FX_1285_12}else{FX_1282_12}),
                    (84,if storm {FX_1285_11}else{FX_1282_11})] {
                    if t%interval==key && let Some(p)=at(j,d) {self.emit_burst(route,p,angle);}
                }
            }
        }
    }

    pub fn emit_motion_cues(
        &mut self,
        ctx: &mut MonsterContext<'_>,
        clip: u16,
        from: f32,
        to: f32,
        wrap: bool,
        rate: f32,
        phase: u8,
        request:u8,
    ) {
        let floor = Self::floor_pos(ctx, ctx.simulation_position());
        let yaw = ctx.yaw();
        let ring_fx = if phase >= 1 { FX_1284_6 } else { FX_1281_6 };
        let hit = |frame: u16| crate::cross(clip, from, to, wrap, crate::marker(frame, rate));
        match clip {
            // 810843A4, 81084692, 81085F58: floor traces, not airborne slashes.
            15 | 16 if hit(2) && (phase > 0 || self.permanent_rage) => {
                self.emit_burst(ring_fx, ctx.simulation_position(), 0);
            }
            57|58|59|60|122 => {
                if clip==122 && hit(112) {
                    self.bind_route(ctx,if phase==0 {FX_1280_2} else {FX_1283_2},JOINT_34,[0.0;3],20.0);
                }
                let (keys,joint,angle)=match clip {
                    57|58 if phase>0 || self.permanent_rage=>
                        (&[54u16,58,62][..],if clip==57 {JOINT_27} else {JOINT_22},0),
                    59|60=>(&[100u16,106,112,116][..],JOINT_49,yaw),
                    122=>(&[66u16,74,82][..],JOINT_47,yaw.wrapping_add(0x8000)),
                    _=>(&[][..],JOINT_0,0),
                };
                for &key in keys {
                    if hit(key) {
                        let at=Self::impact_floor(ctx,joint);
                        self.emit_burst(if phase==0 {FX_1281_7} else {FX_1284_7},at,angle);
                    }
                }
            }
            160 => {
                if hit(298) {self.pull_palm();}
                if phase>=1 {
                    for (key,joint) in [(122,JOINT_26),(136,JOINT_26),(196,JOINT_21),(210,JOINT_21),
                                         (298,JOINT_21),(306,JOINT_21),(320,JOINT_21)] {
                        if hit(key) && let Some(m)=ctx.character().joint_transform(joint as u16) {
                            let p=transform_offset(&m,[0.,300.,0.]);
                            self.emit_burst(FX_1283_18,p,0);
                            if key>=196 {self.emit_burst(FX_1283_82,p,0);}
                            if key>=298 {self.emit_burst(FX_1283_83,p,0);}
                        }
                    }
                }
            }
            33 if hit(220) && (phase>0 || self.permanent_rage) => {
                self.emit_burst(ring_fx,ctx.simulation_position(),0);
            }
            148 => {
                if hit(EMD[148].shorts[1] as u16) {
                    if let Some(h)=self.body11.take(){ctx.cancel_world_attack(h);}
                }
                // 0x81086228: 1286:14 is valid here ONCE, attached to joint 34 for 50 ticks.
                if hit(346) {self.bind_route(ctx,FX_1286_14,JOINT_34,[0.0;3],50.0);}
                for &(key,joints) in AWAKEN_RIPPLE {
                    if hit(key) {
                        for &j in joints {
                            if let Some(p)=ctx.character().joint_position(j as u16) {
                                self.emit_burst(FX_1283_18,p,0);
                            }
                        }
                    }
                }
            }
            154 => {
                if hit(68) {
                    self.charge17=Effect::new(FX_1286_10,Anchor::World(ctx.simulation_position(),yaw));
                }
                if hit(224){self.charge17=None;}
            }
            156 if hit(100) && (phase!=0 || self.permanent_rage) => {
                self.emit_burst(ring_fx,ctx.simulation_position(),0);
            }
            _=>{}
        }

        match clip {
            21|32|36 if phase>0 || self.permanent_rage=>{
                let key=match clip {21=>44,32=>48,_=>50};
                if hit(key){self.emit_burst(ring_fx,ctx.simulation_position(),0);}
            }
            45=>{
                for key in [6,10,14,20,26] {
                    if hit(key) && let Some(m)=ctx.character().joint_transform(JOINT_34 as u16) {
                        self.emit_burst(if phase==0 {FX_1280_2}else{FX_1283_2},transform_offset(&m,[0.,20.,20.]),0);
                    }
                }
            }
            50 if hit(20)=>self.bind_route(ctx,if phase==0 {FX_1280_2}else{FX_1283_2},JOINT_34,[0.,0.,80.],30.),
            120 if phase>0 || self.permanent_rage=>{
                for key in [104,130,156,170,190] {
                    if hit(key) {self.emit_burst(ring_fx,ctx.simulation_position(),0);}
                }
            }
            153=>{
                let center=ctx.simulation_position();
                if hit(70) {
                    self.emit_burst(if phase==0 {FX_1280_13}else{FX_1283_13},center,0);
                    self.emit_burst(if phase==0 {FX_1280_3}else{FX_1283_3},center,0);
                }
                if hit(80){self.emit_burst(if phase==0 {FX_1280_5}else{FX_1283_5},center,0);}
                if hit(EMD[153].floats[2] as u16){self.rain_153(ctx,phase,request);}
                if hit(284) && (phase>0||self.permanent_rage) {self.emit_burst(ring_fx,center,0);}
            }
            158|174|175|176=>{
                let key=match clip {158=>256,174=>6,175=>166,_=>140};
                if hit(key) && (phase>0||self.permanent_rage) {
                    self.emit_burst(ring_fx,ctx.simulation_position(),0);
                }
                // 1286:4 is tied to these two ground impacts only.
                if clip==176 && hit(136) {Self::scaled(FX_1286_4,ctx.simulation_position(),yaw,1.);}
                if phase>0 && matches!(clip,175|176) {
                    let keys=if clip==175 {[160,172,190]}else{[140,156,170]};
                    for t in keys {
                        if hit(t) && let Some(m)=ctx.character().joint_transform(JOINT_0 as u16) {
                            self.emit_burst(FX_1283_18,transform_offset(&m,[0.,300.,0.]),0);
                        }
                    }
                }
            }
            168 if hit(56)=>Self::scaled(FX_1286_4,floor,0,1.),
            168 if hit(6) && (phase>0 || self.permanent_rage) => {
                self.emit_burst(ring_fx,ctx.simulation_position(),0);
            }
            152 | 161 | 162 => {
                let keys:&[u16]=match clip {152=>&[250],161=>&[150,260],_=>&[44,440]};
                if phase>0 || self.permanent_rage {
                    for &key in keys {
                        if hit(key) {self.emit_burst(ring_fx,ctx.simulation_position(),0);}
                    }
                }
            }
            171|172=>{
                let keys=if clip==171 {[52,100]} else {[12,110]};
                for key in keys {
                    if hit(key) {self.emit_burst(ring_fx,ctx.simulation_position(),0);}
                }
                if clip==172 && hit(EMD[172].shorts[1] as u16) && let Some(a)=&mut self.solar
                    && a.cannon && a.flight.is_none() {a.flight=Some(0);}
            }
            149=>{
                if hit(250) {self.launch_aerial_barrage(ctx,phase);}
                if hit(386) {self.end_barrage(ctx,phase);}
                if hit(450) && (phase>0||self.permanent_rage) {
                    self.emit_burst(ring_fx,ctx.simulation_position(),0);
                }
            }
            195 if hit(328) => self.end_barrage(ctx,phase),
            165 => {
                let mut p=ctx.simulation_position();
                if hit(112) {p[1]+=500.; self.emit_burst(ring_fx,p,0);}
                if hit(176) {self.emit_burst(ring_fx,ctx.simulation_position(),0);}
                if hit(184) {native::trigger_camera_shake(floor,54,15,5000);}
            }
            107 => {
                if hit(120) || hit(240) || hit(340) {
                    self.emit_burst(
                        if phase >= 1 { FX_1283_20 } else { FX_1280_20 },
                        floor,
                        yaw,
                    );
                    if phase>=1 {self.emit_burst(FX_1283_18,floor,yaw);}
                    native::trigger_camera_shake(floor, 36, 10, 4400);
                }
            }
            _ => {}
        }
    }
}
