//! Test-004, m72d area 1. Never retain a pointer to a native filter.
//! Publish a single scene sample. Rendering cannot advance the event clock.
use super::data::FOG;
use core::sync::atomic::{AtomicU32, Ordering};
static EVENT: AtomicU32 = AtomicU32::new(0);
const BASE: [u8; 3] = [26, 10, 42];

pub fn publish(event: u8, age: f32) {
    // 81F77D80 steps by two and the scene catch-up includes step zero.
    let stamp = if event == 0 {
        0
    } else {
        (u32::from(event) << 16) | (((age.min(800.) as u32) & !1) + 2)
    };
    EVENT.store(stamp, Ordering::Release)
}
fn sample(event: usize, t: u16) -> ([f32; 3], f32) {
    let track = FOG[2 * (event - 1)];
    let index = track.partition_point(|k| k.0 <= t);
    let (rgb, far) = if index == track.len() {
        let hold = FOG[2 * event - 1][0];
        (hold.2, hold.1)
    } else {
        let (at, d, a, _) = track[index - 1];
        let (end, e, b, _) = track[index];
        let u = f32::from(t - at) / f32::from(end - at);
        // 81F77BA4 truncates the first term, then the sum.
        (
            core::array::from_fn(|i| {
                let start = (a[i] as f32 * (1. - u)) as u8;
                (start as f32 + b[i] as f32 * u) as u8
            }),
            d * (1. - u) + e * u,
        )
    };
    let fade = track[0].3;
    let w = if fade == 0 {
        1.
    } else {
        (t as f32 / fade as f32).min(1.)
    };
    if w < 0.01 {
        return (BASE.map(|v| v as f32 / 255.), 40000.);
    }
    let color = core::array::from_fn(|i| {
        let byte = (BASE[i] as f32 * (1. - w) + rgb[i] as f32 * w) as u8;
        byte as f32 / 255.
    });
    (color, 40000. * (1. - w) + far * w)
}

// GU uColorFog vtable 178AA0C + 40. The original populates RGB at +80,
// density at +92 and linear distance at +104/+108. Only change outputs,
// leaving SDL properties, range mode, density and shader selection intact.
#[forge::hook(offset = 0x8eded4)]
unsafe fn stage_color_fog(object: u32) -> u32 {
    let result = original!(object);
    let stamp = EVENT.load(Ordering::Acquire);
    if stamp != 0 {
        unsafe {
            if *((object + 384) as *const u32) == 1
                && *((object + 392) as *const [f32; 2]) == [0., 40000.]
                && *((object + 416) as *const [f32; 3]) == BASE.map(|v| v as f32 / 255.)
            {
                let (color, far) = sample((stamp >> 16) as usize, stamp as u16);
                ((object + 80) as *mut [f32; 3]).write(color);
                ((object + 108) as *mut f32).write(1. / far);
            }
        }
    }
    result
}
pub(super) fn install() {
    forge::install_hook!(forge::mem::text_addr(), stage_color_fog);
}
