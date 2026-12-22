//! World-space `LCM\0` v5 (`0x39C52040`) event camera player for Guanzorumu (`em240_00`).
//!
//! Adapted directly from `em107-disufiroa/src/camera.rs` (`1D4A0` submit, `1D728` cancel,
//! `uEnemy + 0x75F8` `ResourceSlot::CameraMotion`):
//! - `slot 70`: `evcam0026.bin` `member[0]` (`348` 30Hz keys = `694` GU frames, `6:1` Throne Stone intro)
//! - `slot 71`: `evcam0026.bin` `member[1]` (`296` 30Hz keys = `590` GU frames, `6:2` Phase 2 awakening)

use mhgu_sdk::{
    hunter::Hunter,
    monster::context::MonsterContext,
    scene::Scene,
    sync::Shared,
    weapon::style::movement,
};

#[unsafe(naked)]
unsafe extern "C" fn submit(
    _cam: u32,
    _monster: u32,
    _mode: u32,
    _follow: u32,
    _resource: u32,
    _slot: u32,
    _flags: u32,
    _option: u32,
    _origin: u32,
    _entry: u32,
) -> u32 {
    core::arch::naked_asm!("vmov s0, r3", "ldr r12, [sp, #20]", "bx r12");
}

fn quest_camera() -> u32 {
    unsafe {
        let base = forge::mem::text_addr();
        let manager = *((base + 0x184D750) as *const u32);
        if manager == 0 {
            return 0;
        }
        let cam = *((manager + 84) as *const u32);
        if cam != 0 && *(cam as *const u32) == base + 0x1730D0C {
            cam
        } else {
            0
        }
    }
}

fn participant(cam:u32)->Option<u32>{ viewer(cam,false) }
fn viewer(cam:u32,cart:bool)->Option<u32> {
    unsafe {
        let world = *((forge::mem::text_addr() + 0x188CA48) as *const u32);
        if cam == 0
            || world == 0
            || *((world + 0x4A) as *const u16) != 0xFFFF
            || Scene::active_area() != Some(1)
        {
            return None;
        }
        let h = Hunter::local()?;
        let player = h.actor_address();
        (h.area() == 1 && *((cam + 2140) as *const u32) == player && h.is_quest() && (h.is_alive() || (cart && h.current_action().0==256)))
            .then_some(player)
    }
}

/// True once GU's area-entry camera reset (`6A067C`) has retired transition fields in Area 1.
pub(crate) fn ready() -> bool {
    let cam = quest_camera();
    cam != 0 && participant(cam).is_some() && unsafe { *((cam + 0x230) as *const u8) == 0 }
}

fn track_meta(slot: u8) -> (f32, f32, &'static [f32]) {
    match slot {
        // member[0]: n = 348 -> last_key = 346.0, end = 348.0
        // 60 -> 61 cuts across the arena. 194..198 are a continuous
        // pullback and return, not four successive one-key holds.
        70 => (346.0, 348.0, &[61.0]),
        // Private drop tracks in 32 launch directions. One key per Frontier tick.
        72..=103 => (450.0, 452.0, &[]),
        // member[1]: n = 296 -> last_key = 294.0, end = 296.0
        // Fast continuous pans. Both eye and aim continue in the same direction.
        _ => (294.0, 296.0, &[]),
    }
}

#[derive(Default)]
pub(crate) struct Film {
    cam: u32,
    actor: u32,
    player: u32,
    slot: u8,
    pending: f32,
    declined: bool,
}

static DROP_FILM: Shared<Film> = Shared::new(Film::new());

impl Film {
    pub(crate) const fn new() -> Self {
        Self {
            cam: 0,
            actor: 0,
            player: 0,
            slot: 0,
            pending: 0.0,
            declined: false,
        }
    }
    fn owns(&self) -> bool {
        let c = self.cam;
        unsafe {
            c != 0
                && quest_camera() == c
                && *((c + 0x230) as *const u8) != 0
                && *((c + 0x23C) as *const u32) == 4
                && *((c + 0x248) as *const u8) == self.slot
                && *((c + 0x24C) as *const u32) == self.actor
        }
    }

    pub(crate) fn running(&self) -> bool {
        self.cam != 0
    }

    pub(crate) fn stop(&mut self) {
        if self.owns() {
            unsafe {
                let cancel: unsafe extern "C" fn(u32, u32, u32, u32) -> u32 =
                    core::mem::transmute(forge::mem::text_addr() + 0x1D728);
                cancel(self.cam, self.actor, 4, 1);
            }
        }
        *self = Self::default();
    }

    fn sample(&mut self, t: f32) {
        let (last_key, _, cuts) = track_meta(self.slot);
        let mut frame = t.min(last_key);
        for &cut in cuts {
            if frame < cut {
                frame = frame.min(cut - 1.0);
                break;
            }
        }
        unsafe {
            *((self.cam + 0x254) as *mut f32) = frame;
            *((self.cam + 0x25C) as *mut f32) = 0.5;
        }
        self.pending = frame;
    }

    pub(crate) fn start(&mut self, ctx: &mut MonsterContext<'_>, slot: u8, initial_t: f32) -> bool {
        self.stop();
        let cam = quest_camera();
        let actor = ctx.actor_address();
        let Some(player) = participant(cam) else {
            return false;
        };
        if !ctx.in_active_area() || !ctx.locally_owned() {
            return false;
        }
        unsafe {
            let res = *((actor + 0x75F8) as *const u32);
            if res == 0 {
                self.declined = true;
                return false;
            }
            if *((cam + 0x230) as *const u8) != 0
                || submit(
                    cam,
                    actor,
                    4,
                    0,
                    res,
                    slot.into(),
                    0,
                    0,
                    0,
                    forge::mem::text_addr() + 0x1D4A0,
                ) == 0
            {
                return false;
            }
            *self = Self {
                cam,
                actor,
                player,
                slot,
                pending: 0.0,
                declined: false,
            };
            if !self.owns() {
                self.stop();
                return false;
            }
            if slot == 70 {
                // Mode 4 starts with 0x11e (GU 15952E8 + 4*20). 1DF60 samples
                // world-space keys, then virtual +88 can push the eye through
                // 26934 against the throne's invisible wall. Only this owned
                // event needs the authored shot. 1D4A0 initializes each new slot.
                *((cam + 0x244) as *mut u32) &= !0x10;
            }
            self.sample(initial_t);
            self.hunter(2.0);
            true
        }
    }

    pub(crate) fn try_late_start(
        &mut self,
        ctx: &mut MonsterContext<'_>,
        slot: u8,
        t: f32,
    ) {
        if !self.running() && !self.declined && t < 30.0 {
            let _ = self.start(ctx, slot, t);
        }
    }

    fn hunter(&self, dt: f32) {
        unsafe {
            let actor = self.player;
            let Some(h) = Hunter::from_raw(actor) else {
                return;
            };
            movement::grant_evade_invulnerability(actor, dt.max(2.0));
            if *((actor + 9493) as *const u8) & 4 != 0
                || *((actor + 9477) as *const u8) == 2
                || movement::ground_idle(h.current_action())
                || h.is_restrained()
            {
                return;
            }
            let change: unsafe extern "C" fn(u32, u32, u32, u32) -> u32 =
                core::mem::transmute(forge::mem::text_addr() + 0x2AB670);
            change(actor, 1, 0, 2);
        }
    }

    pub(crate) fn advance(&mut self, t: f32, dt: f32) {
        if !self.running() {
            return;
        }
        if !self.owns() || participant(self.cam) != Some(self.player) {
            self.stop();
            return;
        }
        let (last_key, end_t, _) = track_meta(self.slot);
        let consumed = unsafe { *((self.cam + 0x250) as *const f32) };
        if consumed >= last_key || self.pending - consumed > 2.0 || t >= end_t {
            self.stop();
            return;
        }
        self.sample(t);
        if !matches!(self.slot, 72..=103) {
            self.hunter(dt);
        }
    }

    fn start_drop(&mut self, actor: u32, slot: u8, origin: [f32; 3]) -> bool {
        self.stop();
        let cam = quest_camera();
        if actor == 0 {
            return false;
        }
        let Some(player) = participant(cam) else {
            return false;
        };
        unsafe {
            let res = *((actor + 0x75F8) as *const u32);
            if res == 0 || *((cam + 0x230) as *const u8) != 0 {
                return false;
            }
            if submit(
                cam,
                actor,
                4,
                0,
                res,
                slot.into(),
                0,
                0,
                origin.as_ptr() as u32,
                forge::mem::text_addr() + 0x1D4A0,
            ) == 0
            {
                return false;
            }
            *self = Self {
                cam,
                actor,
                player,
                slot,
                pending: 0.0,
                declined: false,
            };
            if !self.owns() {
                self.stop();
                return false;
            }
            // This camera looks across the virtual rim. Apply the same
            // event-local collision policy as 70, only after GU accepts it.
            *((cam + 0x244) as *mut u32) &= !0x10;
            self.sample(0.0);
            true
        }
    }
}

// Only retire the native local faint shot if our accepted cloud track
// was active before dispatch and mode 8 acquired the free channel in it.
// 2C3220 still owns accounting, animation end and camp transfer.
pub(crate) fn cart_view(player:u32)->Option<u32> {
    DROP_FILM.with(|f| {
        (f.pending>=150. && f.player==player && f.owns()
            && viewer(f.cam,true)==Some(player)
            && unsafe{*((f.cam+752) as *const u8)==0}).then_some(f.cam)
    })
}

pub(crate) fn finish_cart_view(cam:u32,player:u32) {
    DROP_FILM.with(|f| unsafe {
        if f.cam!=cam || f.player!=player || !f.owns() || viewer(cam,true)!=Some(player) {return;}
        let busy=*((cam+752) as *const u8);
        let requested=*((player+6) as *const u8);
        let acquired=busy!=0 && requested!=0 && *((cam+764) as *const u32)==8
            && *((cam+776) as *const u8)==3 && *((cam+780) as *const u32)==player
            && *((cam+756) as *const u32)==*((player+9964) as *const u32);
        if acquired {
            let cancel:unsafe extern "C" fn(u32,u32,u32,u32)->u32=
                core::mem::transmute(forge::mem::text_addr()+0x1D728);
            cancel(cam,player,8,1);
        }
        forge::log::prelude::info!("em240 abyss channel slot={} requested={} active={} matched={} after={} cloud={}",
            f.slot,requested,busy,acquired,*((cam+752) as *const u8),f.owns());
    })
}

// GU 1D4A0 copies argument 9 as a stable world origin. The LCM eye
// follows from the side and slows at the cloud deck as the hunter drops.
pub(crate) fn follow_drop(player:u32,origin:[f32;3],yaw:u16,tick:f32)->(u8,i32) {
    let master=crate::coop::master_snapshot().0;
    let slot=72+((yaw.wrapping_add(1024)>>11) as u8);
    let key=tick.min(150.);
    let offset=origin;
    DROP_FILM.with(|f| {
        if f.running() && (!f.owns() || f.player!=player || f.actor!=master
            || participant(f.cam)!=Some(player)) {f.stop();}
        // A busy channel may be retried at the current key, never commandeered.
        if !f.running() && (participant(quest_camera())!=Some(player)
            || !f.start_drop(master,slot,offset)) {return (0,-1);}
        let used=unsafe{*((f.cam+0x250) as *const f32)};
        f.sample(key);
        unsafe {
            *((f.cam+688) as *mut [f32;3])=offset;
            *((f.cam+0x25C) as *mut f32)=0.5;
        }
        (f.slot,used as i32)
    })
}

// Only the accepted local camera may drive the m75d fog. Use the same
// world-space origin and integrated acceleration as the carried actor.
pub(crate) fn cloud_weight()->f32 {
    DROP_FILM.with(|f|{
        if !f.owns() || viewer(f.cam,f.pending>=150.)!=Some(f.player) {return 0.;}
        let y=unsafe{*((f.cam+692) as *const f32)};
        let t=f.pending.min(150.);
        let n=t as u32 as f32;
        let height=y-f32::from_bits(0x3f3a2e8c)*(n+1.)*(0.5*n+t-n);
        let a=((y-height)/3400.).clamp(0.,1.);
        a*a*(3.-2.*a)
    })
}
// Finite cloud tail, native quest accounting and transfer. Never resubmit
// after surrendering ownership. A fainted player fails participant().
pub(crate) fn service_cart(dt:f32) {
    let ended=DROP_FILM.with(|f|{
        if !f.running() || f.pending<150. {return false;}
        let key=f.pending+dt*0.5;
        if key>=450. || !f.owns() || viewer(f.cam,true)!=Some(f.player)
            || !unsafe{Hunter::local()}.is_some_and(|h|h.current_action().0==256) {
            forge::log::prelude::info!("em240 abyss end key={} owned={} area={:?}",key as i32,f.owns(),Scene::active_area());
            f.stop();return true;
        }
        f.sample(key);
        false
    });
    if ended {crate::light439::tick(1,0.);}
}
pub(crate) fn stop_drop_for(player: u32) {
    let ended=DROP_FILM.with(|f| {
        if f.player!=player || !f.running() {return false;}
        f.stop(); true
    });
    if ended {crate::light439::tick(1,0.);}
}

pub(crate) fn stop_drop_camera() {
    if DROP_FILM.with(|f| {let was=f.running();f.stop();was}) {
        crate::light439::tick(1,0.);
    }
}
