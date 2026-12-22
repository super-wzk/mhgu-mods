//! Cloud Viewing Fortress (`m75d` / MHF-Z `st438` + `st439`) stage registration,
//! arena floor boundary geometry, Guanzorumu waypoints (`0x824AE258`), and
//! Egyurasu grab-swoop routes (`entries 131..138`).
//!
//! All coordinates are shifted by `(-8000.0, 0.0, -9000.0)` matching `mhfz-stage-port`.

use mhgu_sdk::stage::{self, LANGUAGE_SLOTS, MapId, StageManager};

pub const MAP_ID: MapId = MapId(75);
pub const SHIFT_X: f32 = -8000.0;
pub const SHIFT_Z: f32 = -9000.0;

pub const MAP_NAMES: [Option<&'static core::ffi::CStr>; LANGUAGE_SLOTS] = [
    Some(c"雲見砦"),
    Some(c"Cloud Viewing Fortress"),
    None,
    None,
    None,
    None,
    None,
    Some(c"雲見砦"),
    Some(c"云见砦"),
];

/// Verified MHF-Z `0x824AE258` Cloud Viewing Fortress (`st439`) 12-byte `[f32; 3]` waypoints
/// shifted by `(-8000.0, 0.0, -9000.0)` to GU `m75d` Area 1 coordinates:
/// - `WAYPOINTS[0]`: `pt[0] = (  14.0,    0.0,    42.0)` (Center / `6:1` Egyurasu intro anchor)
/// - `WAYPOINTS[1]`: `pt[1] = (-4223.0,   0.0, -3980.0)` (`3:4` NW sky descent anchor, `yaw = 0x2000` -> lands inside center!)
/// - `WAYPOINTS[2]`: `pt[2] = (   0.0, -185.0, -7988.0)` (Far North sky anchor)
/// - `WAYPOINTS[3]`: `pt[3] = ( 4328.0, -41.0, -4098.0)` (`3:4` NE sky descent anchor, `yaw = 0xE000` -> lands inside center!)
/// - `WAYPOINTS[4]`: `pt[4] = (   0.0,    0.0,  -800.0)` (`6:2` Phase 2 Awakening center-north anchor)
/// - `WAYPOINTS[5]`: `pt[5] = ( -16.0,    0.0,  3155.0)` (`6:1` South Throne Stone perch)
pub const WAYPOINTS: [[f32; 3]; 8] = [
    [14.0, 0.0, 42.0],
    [-4223.0, 0.0, -3980.0],
    [0.0, -185.0, -7988.0],
    [4328.0, -41.0, -4098.0],
    [0.0, 0.0, -800.0],
    [-16.0, 0.0, 3155.0],
    [0.0, 0.0, 2200.0],
    [-2100.0, 0.0, 1800.0],
];

/// 8108B8BE reads the assigned slot's EMD[131+slot]. st439 origin is (8000,9000).
pub fn swoop_start(slot: usize) -> ([f32; 3], u16) {
    let row = &crate::port::EMD[131 + slot];
    let yaw = (f32::from(row.shorts[1]) * 65536.0 / 360.0 + 0.5) as u16;
    ([row.floats[0] - 8000.0, WAYPOINTS[0][1], row.floats[1] - 9000.0], yaw)
}

/// Point in st439 ground mesh (mask 1), excluding the 0x8000 chutes.
pub fn inside_arena_floor(x: f32, z: f32) -> bool {
    const EDGES: &[[f32;4]] = include!("floor439.rs");
    if !x.is_finite() || !z.is_finite() {return true;}
    let mut winding=0;
    for &[ax,az,bx,bz] in EDGES {
        if (az>z)!=(bz>z) {
            let cross=(bx-ax)*(z-az)-(bz-az)*(x-ax);
            if cross==0. {return true;}
            if (cross>0.)==(bz>az) { winding+=if bz>az {1} else {-1}; }
        }
    }
    winding!=0
}

include!("wall439.rs");

fn distance_limit(x: f32, z: f32) -> (f32, f32) {
    let ray = mhgu_sdk::geometry::Bearing::between_xz((0.0, 0.0), (x, z));
    (ray.distance, f32::from(WALL_LIMIT[usize::from(ray.yaw.units() >> 6)]))
}

/// Apply only to the boss. Resolve movement against the first WALL contact,
/// including during GU terrain skip. Preserve height and per-action speed.
pub fn resolve_boss_step(from: [f32; 3], mut end: [f32; 3]) -> [f32; 3] {
    let (r, cap) = distance_limit(end[0], end[2]);
    if r <= cap { return end; }
    let dx = end[0] - from[0];
    let dz = end[2] - from[2];
    // At a reentrant corner two adjacent directions can have very different
    // clearance. Clip the proposed segment instead of snapping to the inner ray.
    if (r-cap)*(r-cap) > dx*dx + dz*dz {
        let (prev, prev_cap) = distance_limit(from[0], from[2]);
        if prev <= prev_cap {
            let mut lo = 0.0;
            let mut hi = 1.0;
            for _ in 0..8 {
                let t = (lo + hi) * 0.5;
                let (d, limit) = distance_limit(from[0]+dx*t, from[2]+dz*t);
                if d <= limit { lo = t; } else { hi = t; }
            }
            return [from[0]+dx*lo, end[1], from[2]+dz*lo];
        }
    }
    end[0] *= cap/r;
    end[2] *= cap/r;
    end
}

/// Keep the original targeting footprint of phase-two black energy spheres.
pub fn clamp_sphere_landing(mut x: f32, mut z: f32) -> (f32, f32) {
    if !x.is_finite() || !z.is_finite() {
        return (0.0, 0.0);
    }
    z = z.clamp(-3350.0, 2780.0);
    let r = mhgu_sdk::geometry::Bearing::between_xz((0.0, 0.0), (x, z)).distance;
    const MAX_R: f32 = 3320.0;
    if r > MAX_R {
        let scale = MAX_R / r;
        x *= scale;
        z *= scale;
    }
    (x, z)
}

/// Register Cloud Viewing Fortress (`m75`) with `StageManager` and bind the stage tick.
pub fn register(on_tick: extern "C" fn(u8)) {
    let Some(stage) = StageManager::current() else {
        return;
    };
    if let Err(err) = stage.register(MAP_ID, 2, MAP_NAMES) {
        forge::log::prelude::error!("em240 register m75: {err:?}");
        return;
    }
    if let Err(err) = stage.set_tick(MAP_ID, Some(on_tick)) {
        forge::log::prelude::error!("em240 m75 tick: {err:?}");
    }
}

/// Defer stage registration until `mhgu-sdk-runtime` stage service is ready.
pub fn install(on_ready: extern "C" fn()) {
    stage::when_ready(on_ready);
}
