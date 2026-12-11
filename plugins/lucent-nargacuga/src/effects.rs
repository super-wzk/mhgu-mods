use alloc::vec::Vec;
use core::{ffi::c_void, sync::atomic::{AtomicBool, Ordering}};
use mhgu_sdk::{stage, sync::Shared, weapon::style::particle::{self, Anchor, Bank}};

// The sole LB024 flight record keeps its selector in the bank's world list.
static FLIGHT: Bank = Bank::new(c"effect\\pel\\lucent\\lb024_flight", &[20, 0, 1, 0]);
static LIVE: Shared<Vec<(u32, u32)>> = Shared::new(Vec::new());
static OBSERVING: AtomicBool = AtomicBool::new(false);

extern "C" fn released(unit: u32) {
    LIVE.with(|live| live.retain(|&(_, tracked)| tracked != unit));
}

#[unsafe(no_mangle)]
unsafe extern "C" fn lc_effect_update(
    spike: *const c_void,
    position: &[f32; 3],
    angles: &[u32; 3],
    area: u32,
) {
    if stage::active_area().map(u32::from) != Some(area) {
        lc_effect_stop(spike);
        return;
    }
    if !OBSERVING.load(Ordering::Acquire) {
        if !particle::observe_release(released) {
            return;
        }
        OBSERVING.store(true, Ordering::Release);
    }

    let key = spike as u32;
    let unit = LIVE.with(|live| live.iter().find(|&&(spike, _)| spike == key).map(|&(_, unit)| unit));
    let angles = angles.map(|angle| angle as u16);
    unsafe {
        if let Some(unit) = unit {
            // Also refreshes the pending anchor, which GU reads at first emission.
            particle::pose_world_unit(unit, *position, angles);
        } else {
            FLIGHT.emit_tracked(0, Anchor::RotatedWorld(*position, angles), |unit| {
                LIVE.with(|live| live.push((key, unit)));
            });
        }
    }
}

#[unsafe(no_mangle)]
extern "C" fn lc_effect_stop(spike: *const c_void) {
    let unit = LIVE.with(|live| {
        let index = live.iter().position(|&(key, _)| key == spike as u32)?;
        Some(live.swap_remove(index).1)
    });
    if let Some(unit) = unit {
        unsafe { particle::stop_unit(unit) };
    }
}
