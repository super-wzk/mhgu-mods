//! 81677B1C writes a single request. Keep call order for simultaneous events.
use super::*;
use mhgu_sdk::{geometry::Bearing, weapon::style::feedback::camera_vertical};
use mhgu_sdk::{hunter::Hunter, weapon::style::movement};

// 1D4A0 reads r0-r3, five words on the caller's stack and the initial
// cursor from s0. As in fort_intro_submit, r3 and the initial cursor are zero.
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
        let manager = *((base + 0x184d750) as *const u32);
        if manager == 0 {
            return 0;
        }
        let cam = *((manager + 84) as *const u32);
        if cam != 0 && *(cam as *const u32) == base + 0x1730d0c {
            cam
        } else {
            0
        }
    }
}

// Only the local quest hunter attached to the actual quest view. 6A067C
// retires the transition fields after the camera reset, not at area entry.
fn participant(cam: u32) -> Option<u32> {
    unsafe {
        let world = *((forge::mem::text_addr() + 0x188ca48) as *const u32);
        if cam == 0
            || world == 0
            || *((world + 0x4a) as *const u16) != 0xffff
            || hunt_view() != HuntView::Here(1)
        {
            return None;
        }
        let h = Hunter::local()?;
        let player = h.actor_address();
        (h.area() == 1 && *((cam + 2140) as *const u32) == player && h.is_quest() && h.is_alive())
            .then_some(player)
    }
}

#[derive(Default)]
pub(super) struct Film {
    cam: u32,
    actor: u32,
    player: u32,
    slot: u8,
    last: f32,
    pending: f32,
}
impl Film {
    fn owns(&self) -> bool {
        let c = self.cam;
        unsafe {
            c != 0
                && quest_camera() == c
                && *((c + 0x230) as *const u8) != 0
                && *((c + 0x23c) as *const u32) == 4
                && *((c + 0x248) as *const u8) == self.slot
                && *((c + 0x24c) as *const u32) == self.actor
        }
    }
    pub(super) fn running(&self) -> bool {
        self.cam != 0
    }
    pub(super) fn stop(&mut self) {
        if self.running() && hunt_view() != HuntView::Away && self.owns() {
            unsafe {
                let cancel: unsafe extern "C" fn(u32, u32, u32, u32) -> u32 =
                    core::mem::transmute(forge::mem::text_addr() + 0x1d728);
                cancel(self.cam, self.actor, 4, 1);
            }
        }
        if self.running() {
            forge::log::prelude::info!(
                "em107 camera {} release sampled={}",
                self.slot,
                self.last as i32
            );
        }
        *self = Self::default();
    }
    fn sample(&mut self, t: f32) {
        // GU interpolates fractional vector keys. Do not fly between the
        // last key of one shot and the first key of the next.
        let cuts = if self.slot == 70 {
            [63., 290.]
        } else {
            [70., 138.]
        };
        let mut frame = t.min(399.);
        for cut in cuts {
            if frame < cut {
                frame = frame.min(cut - 1.);
                break;
            }
        }
        unsafe {
            *((self.cam + 0x254) as *mut f32) = frame;
            // 1DF60 samples first, then computes the next cursor. While
            // active we replace that next value on every actor update.
            // A retired actor cannot leave a paused camera in the scene.
            *((self.cam + 0x25c) as *mut f32) = 0.5;
        }
        self.pending = frame;
    }
    pub(super) fn start(&mut self, ctx: &mut MonsterContext<'_>, slot: u8) {
        self.stop();
        let cam = quest_camera();
        let actor = ctx.actor_address();
        let Some(player) = participant(cam) else {
            return;
        };
        if !ctx.in_active_area() || !ctx.locally_owned() {
            return;
        }
        unsafe {
            // FILES[11] -> 7091C -> uEnemy+75F8. Leave other demos alone.
            let res = *((actor + 0x75f8) as *const u32);
            if res == 0
                || *((cam + 0x230) as *const u8) != 0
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
                    forge::mem::text_addr() + 0x1d4a0,
                ) == 0
            {
                forge::log::prelude::info!("em107 camera {} declined bound={}", slot, res != 0);
                return;
            }
            *self = Self {
                cam,
                actor,
                player,
                slot,
                ..Self::default()
            };
            if !self.owns() {
                self.stop();
                return;
            }
            self.sample(0.);
            // 819F8174 / 819F8380: (10000,0,12000) relative to st360.
            // Move both published copies and the previous simulation point
            // with this cut so no wall sweep starts from the old attack.
            let point = [-2000., 0., 2000.];
            ctx.set_simulation_position(point);
            *(status(ctx) as *mut [f32; 3]) = point;
            *((actor + 4976) as *mut [f32; 3]) = point;
            *((actor + 64) as *mut [f32; 3]) = point;
            self.hunter(2.);
        }
        forge::log::prelude::info!("em107 camera {} accepted", slot);
    }
    fn hunter(&self, dt: f32) {
        unsafe {
            let actor = self.player;
            let Some(h) = Hunter::from_raw(actor) else {
                return;
            };
            // 8182BA5C(0,4,0) returns the hunter to neutral. Use the SDK
            // controller's GU idle transition, never restore a stale attack
            // or rewrite the pad. Respect GU's forced, restrained and air states.
            movement::grant_evade_invulnerability(actor, dt.max(2.));
            if *((actor + 9493) as *const u8) & 4 != 0
                || *((actor + 9477) as *const u8) == 2
                || movement::ground_idle(h.current_action())
                || h.is_restrained()
            {
                return;
            }
            let change: unsafe extern "C" fn(u32, u32, u32, u32) -> u32 =
                core::mem::transmute(forge::mem::text_addr() + 0x2ab670);
            change(actor, 1, 0, 2);
        }
    }
    pub(super) fn advance(&mut self, t: f32, dt: f32) {
        if !self.running() {
            return;
        }
        if !self.owns() || participant(self.cam) != Some(self.player) {
            self.stop();
            return;
        }
        // 1DF60 publishes +250 after consuming +254. The source cancels at
        // key count - 2. Never wait on a camera that stopped consuming keys.
        let consumed = unsafe { *((self.cam + 0x250) as *const f32) };
        self.last = consumed;
        if consumed >= 399. || self.pending - consumed > 2. || t >= 401. {
            self.stop();
            return;
        }
        self.sample(t);
        self.hunter(dt);
    }
}

pub(super) fn feedback(
    ctx: &MonsterContext<'_>,
    clip: u16,
    from: f32,
    to: f32,
    wrap: bool,
    rate: f32,
) {
    let Some(&(_, frames, peak, range)) = data::shakes(clip)
        .iter()
        .rev()
        .find(|&&(point, ..)| cross(clip, from, to, wrap, marker(point, rate)))
    else {
        return;
    };
    if hunt_view() != HuntView::Here(1) {
        return;
    }
    // SDK camera_vertical performs GU's player-to-eye compensation itself.
    // Compute the source attenuation from the monster and the same active eye.
    unsafe {
        let Some(hunter) = mhgu_sdk::hunter::local() else {
            return;
        };
        let camera = quest_camera();
        if camera == 0 {
            return;
        }
        let [x, y, z] = ((camera + 64) as *const [f32; 3]).read();
        let [a, b, c] = ctx.simulation_position();
        let flat = Bearing::between_xz((x, z), (a, c)).distance;
        let d = Bearing::between_xz((0., y), (flat, b)).distance;
        if d < range as f32 {
            camera_vertical(hunter, frames as f32, |_| {
                peak as f32 * (1. - d / range as f32)
            });
        }
    }
}
