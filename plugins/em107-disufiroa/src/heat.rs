//! Frontier 3:44. The fireball, screen flash and hunter heat use different
//! clocks. Never advance a clock or touch a hunter from the draw callback.
use core::sync::atomic::{AtomicU32, Ordering};
use mhgu_sdk::{
    geometry::{Angle, world_offset},
    hunter::Hunter,
    monster::context::MonsterContext,
};

type Point = [f32; 3];
static SCREEN: AtomicU32 = AtomicU32::new(0);

fn distance2(a: Point, b: Point) -> f32 {
    let [x, y, z] = [a[0] - b[0], a[1] - b[1], a[2] - b[2]];
    x * x + y * y + z * z
}

// 81A0415E -> 819FF0B6 saves +AC at +510+3C. 81847AC8 uses that
// fixed origin and current yaw. 8100612E measures XYZ, including height.
// 817D1F84 gates damage at 850. The 800 test at 8181FC62 is separate.
enum Exposure {
    Outside,
    Sheltered,
    BurnEvery(u32),
}
fn exposure(origin: Point, yaw: Angle, hunter: Point) -> Exposure {
    let front = world_offset(origin, yaw, [0., 0., 2000.]);
    if distance2(hunter, front) > 4000. * 4000. {
        return Exposure::Outside;
    }
    let back = world_offset(origin, yaw, [0., 0., -350.]);
    let d = distance2(hunter, origin).min(distance2(hunter, back));
    if d <= 850. * 850. {
        Exposure::Sheltered
    } else if d <= 1400. * 1400. {
        Exposure::BurnEvery(3)
    } else if d <= 2000. * 2000. {
        Exposure::BurnEvery(2)
    } else {
        Exposure::BurnEvery(1)
    }
}

#[derive(Default)]
pub(super) struct Wave {
    pub origin: Option<Point>,
    flash_age: Option<f32>,
    pulses: u32,
    sheltered: u32,
    outside: u32,
    immune: u32,
    landed: bool,
}

impl Wave {
    pub fn reset(&mut self) {
        if self.origin.is_some() {
            forge::log::prelude::info!(
                "em107 heat impact={} pulses={} sheltered_ticks={} outside_ticks={} invulnerable_ticks={}",
                self.landed,
                self.pulses,
                self.sheltered,
                self.outside,
                self.immune
            );
            clear_screen();
            *self = Self::default();
        }
    }
    pub fn impact(&mut self) {
        if self.origin.is_some() && !self.landed {
            self.landed = true;
            self.flash_age = Some(0.);
            publish(0.);
        }
    }
    pub fn advance(&mut self, ctx: &MonsterContext<'_>, from: f32, to: f32, clock: f32, dt: f32) {
        let Some(origin) = self.origin else { return };
        if let Some(age) = self.flash_age {
            let age = age + dt;
            publish(age);
            self.flash_age = (age < 120.).then_some(age);
        }
        // 819FB0DC / 817333AA sets +CB1 while sample is in [540,660).
        // 816B461A consumes one tick. Use scene time for the global modulo
        // rather than replaying hits per render, or restarting it on entry.
        if to < 540. || from >= 660. || dt <= 0. || to < from {
            return;
        }
        let Some(h) = (unsafe { Hunter::local() }) else {
            return;
        };
        if !h.is_quest()
            || !h.in_displayed_area()
            || h.area() != ctx.character().area()
            || !unsafe { h.is_alive() }
        {
            return;
        }
        let before = clock - dt;
        let first = (before * 0.5) as u32 + 1;
        let last = (clock * 0.5) as u32;
        if first > last {
            return;
        }
        let zone = exposure(
            origin,
            Angle::from_units(ctx.yaw()),
            h.character().position(),
        );
        // GU's own environmental damage gate, 2F5780, tests +10058 bit 0
        // in addition to the evade timer. Use only the live quest hunter.
        let immune = unsafe {
            h.evade_invulnerability_remaining() > 0.
                || *((h.actor_address() + 10058) as *const u8) & 1 != 0
        };
        for tick in first..=last {
            let sample = from + (to - from) * ((tick as f32 * 2. - before) / dt).min(1.);
            if !(540.0..660.0).contains(&sample) {
                continue;
            }
            let n = match zone {
                Exposure::Outside => {
                    self.outside += 1;
                    continue;
                }
                Exposure::Sheltered => {
                    self.sheltered += 1;
                    continue;
                }
                Exposure::BurnEvery(n) => n,
            };
            if immune {
                self.immune += 1;
                continue;
            }
            // 817D223C..22D4 -> 8183F288(4,0), no knockback or
            // temperature/armor scaling. Never write or restore HP directly.
            if tick % n == 0 && unsafe { h.is_alive() } {
                unsafe { h.deal_environment_damage(4) };
                self.pulses += 1;
            }
        }
    }
}

pub(super) fn clear_screen() {
    SCREEN.store(0, Ordering::Release);
}

// Project the existing 1078:14 white flash (m32848) and orange wide
// emission (m32845) onto GU's main scene filter. The white layer uses
// the arena's 32/255 screen opacity instead of an opaque white frame.
fn publish(t: f32) {
    if t >= 120. {
        clear_screen();
        return;
    }
    let flash = if t < 6. {
        255. - 127. * t / 6.
    } else {
        128. * (60. - t).max(0.) / 54.
    };
    let glow = if t < 30. {
        t / 30.
    } else {
        ((120. - t) / 60.).min(1.)
    };
    let white = (flash * 32. / 255. + 0.5) as u32;
    let amber = (glow * 32. + 0.5) as u32;
    SCREEN.store(white | (amber << 8), Ordering::Release);
}

fn over(base: [u8; 4], rgb: [u8; 3], a: u32) -> [u8; 4] {
    if a == 0 {
        return base;
    }
    let under = (255 - a) * u32::from(base[3]);
    let total = under + a * 255;
    let mut out = base;
    for i in 0..3 {
        out[i] =
            ((u32::from(base[i]) * under + u32::from(rgb[i]) * a * 255 + total / 2) / total) as u8;
    }
    out[3] = ((total + 127) / 255) as u8;
    out
}

// uMhFilter vtable 177B164+48. 697478 interpolates the eight packed
// RGBA inputs at +100 into the four draw colors at +48. Keep the
// unmodified viewport, pass, lights and native return on both paths.
#[forge::hook(offset = 0x697f88)]
unsafe fn draw_heat(object: u32, renderer: u32) -> u32 {
    let sample = SCREEN.load(Ordering::Acquire);
    if sample == 0
        || unsafe {
            *((object + 64) as *const u32) != 1
                || *((object + 68) as *const [u16; 2]) != [0, 256]
                || *((object + 80) as *const [f32; 3]) != [10050.5, 2712.8, -30892.6]
        }
    {
        return original!(object, renderer);
    }
    let inputs = (object + 100) as *mut [[u8; 4]; 8];
    let old = unsafe { inputs.read() };
    let tinted = old.map(|c| over(over(c, [255, 128, 64], sample >> 8), [255; 3], sample & 255));
    unsafe { inputs.write(tinted) };
    let ret = original!(object, renderer);
    unsafe { inputs.write(old) };
    ret
}
pub(super) fn install() {
    forge::install_hook!(forge::mem::text_addr(), draw_heat);
}
