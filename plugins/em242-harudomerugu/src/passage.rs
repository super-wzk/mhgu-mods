// Normal G / HC em140, day map 55. No fortress durability or siege callback.
#[derive(Clone,Copy)]
struct Airfield { area:u8, ground:[f32;3], edge:[f32;3], aim:[f32;3], limits:[f32;4] }
include!("airfields.rs");

#[derive(Clone,Copy,Default,PartialEq)]
enum Leg { #[default] Ground, Lift, Climb, Depart, Outbound, Inbound, Brake, Descend, Settle }

// Full source ticks own speed, position and bank. Only the presented pose
// interpolates between them when GU advances by a fraction of a Vita tick.
#[derive(Default,Clone,Copy)]
struct Cruise { pos:[f32;3], yaw:u16, bank:i32, speed:f32, ticks:u16 }
impl Cruise {
    fn tick(&mut self,field:Airfield,inbound:bool)->bool {
        // 81B0660C: 04e1. 81B069B8: 00e5. Both select the low-speed
        // bank column at <=130. Only departure pays the height/speed cost.
        let target=if inbound {field.ground}else{field.aim};
        let delta=Passage::bearing(self.pos,target).yaw.units().wrapping_sub(self.yaw) as i32;
        let gap=if delta>32768 {delta-65536}else{delta};
        let mut limit=0;
        for (max,low,high) in BANKS {
            if gap.abs()<=max {limit=if self.speed>130. {high}else{low};break;}
        }
        let bank=self.bank;
        if gap!=0 {
            let wanted=-gap.signum()*limit;
            let rate=if (gap>0 && bank>=0)||(gap<0 && bank<0) {512}else{256};
            self.bank+=(wanted-bank).clamp(-rate,rate);
        } else if bank.abs()<=limit {
            self.bank-=bank.signum()*256;
        }
        let tilt=self.bank.abs();
        if tilt>=4096 {
            let turn=64+(tilt-4096)/16;
            let yaw=if self.bank>0 {
                if delta>=65536-turn {gap}else{-turn}
            }else if delta<=turn {gap}else{turn};
            self.yaw=self.yaw.wrapping_add(yaw as u16);
        }
        if !inbound {
            let sink=if tilt<4096 {0.1}else{tilt as f32*6.2832/65536.};
            self.pos[1]-=sink;
            if self.speed>=50. && tilt>=4096 {self.speed-=sink;}
            // 8168758C reference is flight height - 2000 on both rooms.
            let above=self.pos[1]-(field.edge[1]-2000.);
            self.pos[1]+=if above>2100. {0.}else if above>2000. {1.}
                else if above>1500. {2.}else if above>1000. {3.}else{5.};
            if self.speed<120. { self.speed+=if above>2000. || above<=1000. {1.}else{0.5}; }
        }
        self.pos=mhgu_sdk::geometry::world_offset(self.pos,Angle::from_units(self.yaw),[0.,0.,self.speed]);
        self.ticks+=1;
        if inbound {
            return self.ticks>500 || Passage::bearing(self.pos,field.ground).distance<=1000.;
        }
        let [x,_,z]=self.pos;
        let [west,east,north,south]=field.limits;
        x<west+8. || x>=east-8. || z<north+8. || z>=south-8.
    }
}
#[derive(Default)]
pub(crate) struct Passage {
    air:Cruise, roll:i32, memory:f32, alert_left:f32,
    leg:Leg, residence:f32, battle:f32, phase:f32, pose:[f32;3],
    origin:[f32;3], heading:u16, start_y:f32, descent_speed:f32, committed:u8,
}
impl Passage {
    fn clock(&mut self,dt:f32,seen:bool) {
        self.residence+=dt;
        if self.moving(){return;}
        // 8169C722 -> 816B595A refreshes mode 1 while +2687 is set.
        // Never manufacture a hunter position for the +2678 grace period.
        if seen {
            self.memory=MEMORY;
            self.alert_left=LOST;
            self.battle+=dt;
        } else {
            let left=self.memory+self.alert_left;
            self.battle+=dt.min(left);
            self.alert_left=(self.alert_left-(dt-self.memory).max(0.)).max(0.);
            self.memory=(self.memory-dt).max(0.);
        }
    }
    fn cruise(&mut self,field:Airfield,inbound:bool)->bool {
        let t=self.phase*0.5;
        let mut done=false;
        while (self.air.ticks as f32)+1.<=t {
            if self.air.tick(field,inbound) {done=true;break;}
        }
        let mut view=self.air;
        let f=t-view.ticks as f32;
        if !done && f>0. {
            let mut next=view;
            next.tick(field,inbound);
            for i in 0..3 {view.pos[i]+=(next.pos[i]-view.pos[i])*f;}
            let delta=next.yaw.wrapping_sub(view.yaw) as i16;
            view.yaw=view.yaw.wrapping_add((delta as f32*f) as i16 as u16);
            view.bank+=((next.bank-view.bank) as f32*f) as i32;
        }
        self.pose=view.pos; self.heading=view.yaw; self.roll=view.bank;
        done
    }
    // Same status angles as GU AE42C/CB330, alongside SDK set_yaw (+84).
    fn level(ctx:&MonsterContext<'_>,roll:i32) {
        unsafe {
            let status=*((ctx.actor_address()+5160) as *const u32);
            *((status+80) as *mut u32)=0;
            *((status+88) as *mut u32)=roll as u16 as u32;
        }
    }
    pub(crate) fn moving(&self)->bool {self.leg!=Leg::Ground}
    fn due(&self,alert:bool)->bool {
        // 816B53D2 counts down both banks, +2912 only in mode 1.
        // 82C56220 tests 2A before attacking. 8262090C also tests 29 while idle.
        self.battle>=BATTLE || (!alert && self.alert_left<=0. && self.residence>=ROAM)
    }
    fn field(area:u8)->Airfield {if area==2 {AREA2}else{AREA3}}
    fn bearing(at:[f32;3],to:[f32;3])->Bearing {
        Bearing::between_xz((at[0],at[2]),(to[0],to[2]))
    }
    fn curve(&mut self,keys:&[(f32,f32,f32)],t:f32) {
        // 81D8B1CA uses accumulated height and distance, not per-frame offsets.
        let mut prev=keys[0];
        for &next in &keys[1..] {
            let f=((t-prev.0)/(next.0-prev.0)).clamp(0.,1.);
            let y=prev.1+(next.1-prev.1)*f;
            let z=prev.2+(next.2-prev.2)*f;
            self.pose=mhgu_sdk::geometry::world_offset(self.origin,Angle::from_units(self.heading),[0.,y,z]);
            if t<=next.0 {break;}
            prev=next;
        }
    }
    // SDK set_flying (BC8B0). The em242 DTB supplies both movement rows.
    fn mode(ctx:&MonsterContext<'_>,fly:bool)->bool {
        let a=ctx.actor_address();
        unsafe {
            let s=*((a+5160) as *const u32);
            let mode=(s+442) as *const u8;
            if *mode==fly as u8 {return true;}
            if *mode>1 {return false;}
            let switch:unsafe extern "C" fn(u32,u32)->u32=
                core::mem::transmute((forge_sys::mem::forge_mem_getMainTextAddr()+0xbc8b0) as usize);
            switch(a,fly as u32);
            *mode==fly as u8
        }
    }
    // Same GU handoff as Gigginox navigation::commit and CeadeusRuntime.
    // B5D6C takes a second word. C46C8 consumes a nullable position and slot.
    fn transfer(&mut self,ctx:&mut MonsterContext<'_>,dest:Airfield)->bool {
        let a=ctx.actor_address();
        let yaw=Self::bearing(dest.edge,dest.ground).yaw;
        unsafe {
            let base=forge_sys::mem::forge_mem_getMainTextAddr() as usize;
            let travel:unsafe extern "C" fn(u32,u32)->u32=core::mem::transmute(base+0xb5d6c);
            let flags:unsafe extern "C" fn(u32,u32,u32,u32,u32)->u32=core::mem::transmute(base+0xc6e14);
            let refresh:unsafe extern "C" fn(u32,u32,u32)->u32=core::mem::transmute(base+0xc46c8);
            *((a+0x73f8) as *mut u8)=dest.area;
            *((a+0x73f9) as *mut u8)=dest.area;
            ctx.set_simulation_position(dest.edge);
            ctx.set_yaw(yaw);
            travel(a,0);
            let ok=ctx.character().area()==dest.area;
            *((a+0x73f9) as *mut u8)=255;
            if !ok { *((a+0x73f8) as *mut u8)=ctx.character().area(); return false; }
            flags(a,6,255,0,0);
            refresh(a,0,0);
        }
        self.pose=dest.edge;
        self.heading=yaw.units();
        // 81B03612 -> 8169CFDE reloads timers at entry, not after landing.
        self.residence=0.; self.battle=0.; self.alert_left=0.; self.memory=0.;
        self.committed=self.committed.saturating_add(1);
        if self.committed<=6 {
            forge::log::prelude::info!("em242 transfer {} area={} hp={}",self.committed,dest.area,ctx.health().0);
        }
        ctx.clear_primary_target();
        state(ctx,|s|s.tracking=Tracking::default());
        true
    }
    // Each FZ tick advances two motion frames. Evaluate the vertical velocity
    // sequence at this elapsed time without writing a fractional step back.
    fn rise(t:f32)->f32 {
        let n=t as u32;
        let k=n.min(120) as f32;
        k*10.+0.375*k*(k-1.)+(n as f32-k)*100.+(t-n as f32)*(10.+0.75*k)
    }
    fn fall_speed(height:f32)->f32 {
        let mut left=height-1000.;
        let mut speed=10.;
        while left>0. && speed<=200. {speed+=0.75;left-=speed;}
        speed
    }
    fn fall(t:f32,speed:f32)->f32 {
        let n=t as u32;
        let k=n.min(((speed-10.)/0.75) as u32) as f32;
        k*speed-0.375*k*(k-1.)+(n as f32-k)*10.+(t-n as f32)*(speed-0.75*k)
    }
}
impl Controller {
    fn hop(&mut self,ctx:&mut MonsterContext<'_>,leg:Leg,clip:u16) {
        self.trip.leg=leg;self.trip.phase=0.;self.trip.origin=self.trip.pose;
        if matches!(leg,Leg::Outbound|Leg::Inbound){
            self.trip.air=Cruise{pos:self.trip.pose,yaw:self.trip.heading,speed:80.,..Default::default()};
            self.trip.roll=0;
        }
        self.single(ctx,clip);
    }
    fn depart(&mut self,ctx:&mut MonsterContext<'_>,alert:bool)->bool {
        use mhgu_sdk::scene::Scene;
        if !self.trip.due(alert) || !ctx.locally_owned() || !matches!(ctx.character().area(),2|3)
            || ctx.health().0==0 || ctx.ailment_frames()>0. || ctx.trap_frames()>0. {return false;}
        let Some(Scene::Quest(q))=Scene::current() else {return false};
        if q.number()!=11023367 || q.map_id().0!=76 || q.is_night(){return false;}
        self.backstep=false;self.repeat=0;
        self.trip.pose=ctx.simulation_position();
        self.trip.heading=ctx.yaw();
        self.trip.start_y=self.trip.pose[1];
        if self.trip.committed<6 {
            forge::log::prelude::info!("em242 depart area={} stay={} fight={}",ctx.character().area(),self.trip.residence as u32,self.trip.battle as u32);
        }
        self.hop(ctx,Leg::Lift,10);
        true
    }
    fn finish_trip(&mut self,ctx:&mut MonsterContext<'_>,interrupted:bool){
        let field=Passage::field(ctx.character().area());
        let mut p=self.trip.pose;
        if interrupted && self.trip.leg!=Leg::Lift && self.trip.leg!=Leg::Settle {
            if let Some(y)=ctx.in_active_area().then(||ctx.character().floor_at(p)).flatten(){p[1]=y;}
            else {p=field.ground;}
        } else if self.trip.leg==Leg::Lift {
            p[1]=self.trip.start_y;
        }
        Passage::mode(ctx,false);
        Passage::level(ctx,0); self.trip.roll=0;
        ctx.set_simulation_position(p);
        self.trip.leg=Leg::Ground;
        self.previous_pose=None;
    }
    fn fly(&mut self,ctx:&mut MonsterContext<'_>,dt:f32) {
        let field=Passage::field(ctx.character().area());
        let clip=self.clip;
        let end=MOT[clip as usize].0 as f32;
        let old=self.trip.phase;
        let t=old+dt;
        self.trip.phase=t;
        let local=(self.last.max(0.)+dt).min(end);
        if ctx.in_active_area() {
            self.parts(ctx,clip,self.last,local,dt);
            self.cues(ctx,clip,local,1.);
        }
        self.last=local;
        let leg=self.trip.leg;
        let mut next=None;
        let mut ground=false;
        match leg {
            Leg::Ground=>return,
            Leg::Lift=>{
                // 2:2, 81B067BC tests frame 48 before switching from ground.
                if old<48. && t>=48. && !Passage::mode(ctx,true) {
                    self.finish_trip(ctx,true);
                    self.run(ctx,&[1]);return;
                }
                self.trip.curve(LIFT,t);
                if t>=end {next=Some((Leg::Climb,11));}
            }
            Leg::Climb=>{
                // 2:3. Accelerate only above ground+500. Wait for the wing beat.
                let base=self.trip.origin[1];
                let rise=if base>self.trip.start_y+500. {Passage::rise(t*0.5)} else {5.*t};
                self.trip.pose[1]=(base+rise).min(field.edge[1]);
                if self.trip.pose[1]>=field.edge[1] && local>=end {
                    next=Some((Leg::Depart,13));
                }
            }
            Leg::Depart=>{
                self.trip.curve(BREAKAWAY,t);
                if t>=end {next=Some((Leg::Outbound,12));}
            }
            Leg::Outbound=>{
                if self.trip.cruise(field,false) {
                    Passage::level(ctx,0);
                    self.combat.clear(ctx);
                    self.parents.clear();
                    self.aura.marks.clear();
                    self.previous_pose=None;
                    let dest=Passage::field(5-field.area);
                    if !self.trip.transfer(ctx,dest){
                        self.finish_trip(ctx,true);self.run(ctx,&[1]);return;
                    }
                    next=Some((Leg::Inbound,12));
                }
            }
            Leg::Inbound=>{
                if self.trip.cruise(field,true) {
                    next=Some((Leg::Brake,14));
                }
            }
            Leg::Brake=>{
                // 81B069B8 phase 2 returns both axes by 256 units per tick.
                let bank=self.trip.air.bank;
                self.trip.roll=bank.signum()*(bank.abs()-(128.*t) as i32).max(0);
                self.trip.curve(BRAKE,t);
                if t>=end {
                    self.trip.start_y=if ctx.in_active_area(){
                        ctx.character().floor_at(self.trip.pose).unwrap_or(field.ground[1])
                    }else{field.ground[1]};
                    self.trip.descent_speed=Passage::fall_speed(self.trip.pose[1]-self.trip.start_y);
                    self.trip.roll=0;
                    next=Some((Leg::Descend,11));
                }
            }
            Leg::Descend=>{
                // 2:6 -> 11 then 17. Recover -10/tick above the last 1000.
                let y=self.trip.origin[1];
                let height=y-Passage::fall(t*0.5,self.trip.descent_speed);
                if ctx.in_active_area() && height<=self.trip.start_y {
                    // A player can follow after braking. Query only this room's SBC.
                    if let Some(floor)=ctx.character().floor_at(self.trip.pose) {self.trip.start_y=floor;}
                }
                self.trip.pose[1]=height.max(self.trip.start_y);
                if self.trip.pose[1]<=self.trip.start_y && local>=end {
                    ground=true;next=Some((Leg::Settle,17));
                }
            }
            Leg::Settle=>{
                if t>=end {
                    self.finish_trip(ctx,false);
                    self.run(ctx,&[1]);
                    return;
                }
            }
        }
        if ground {Passage::mode(ctx,false);}
        if leg!=Leg::Lift || t>=48. {
            Passage::level(ctx,if leg==Leg::Outbound && next.is_some(){0}else{self.trip.roll});
        }
        ctx.set_yaw(Angle::from_units(self.trip.heading));
        ctx.set_simulation_position(self.trip.pose);
        if let Some((step,id))=next {
            self.hop(ctx,step,id);
        }else if local>=end && matches!(leg,Leg::Inbound|Leg::Outbound) {
            // Advance held wing beats even while GU is not drawing this area.
            ctx.play_clip_blended(clip,0,0.);
            self.last=-1.;
        }
    }
}
