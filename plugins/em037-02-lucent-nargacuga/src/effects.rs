use alloc::vec::Vec;
use core::{ffi::c_void, sync::atomic::{AtomicBool, Ordering}};
use mhgu_sdk::{scene::Scene, sync::Shared, particle::{self, Anchor, Bank}};

// The sole LB024 flight record keeps its selector in the bank's world list.
static FLIGHT: Bank = Bank::new(c"effect\\pel\\lucent\\lb024_flight", &[20, 0, 1, 0]);
static LIVE: Shared<Vec<(u32, u32)>> = Shared::new(Vec::new());
static HAS_LIVE: AtomicBool = AtomicBool::new(false);
static OBSERVING: AtomicBool = AtomicBool::new(false);

unsafe extern "C" {
    fn cl_unit_released(unit: u32);
}

#[unsafe(no_mangle)]
extern "C" fn lc_observing() -> i32 {
    i32::from(OBSERVING.load(Ordering::Acquire))
}

pub(super) fn observe() -> bool {
    if OBSERVING.load(Ordering::Acquire) { return true; }
    if !particle::observe_release(released) { return false; }
    OBSERVING.store(true, Ordering::Release);
    true
}

extern "C" fn released(unit: u32) {
    // The head effect and the world spike handles have separate owners.
    unsafe { cl_unit_released(unit) };
    if !HAS_LIVE.load(Ordering::Acquire) {
        return;
    }
    LIVE.with(|live| {
        if let Some(index) = live.iter().position(|&(_, tracked)| tracked == unit) {
            live.swap_remove(index);
            HAS_LIVE.store(!live.is_empty(), Ordering::Release);
        }
    });
}

#[unsafe(no_mangle)]
extern "C" fn lc_effect_active_area() -> i32 {
    Scene::active_area().map_or(-1, i32::from)
}

#[unsafe(no_mangle)]
unsafe extern "C" fn lc_effect_update(
    spike: *const c_void,
    position: &[f32; 3],
    angles: &[u32; 3],
    visible: i32,
) {
    if visible == 0 {
        lc_effect_stop(spike);
        return;
    }
    if !observe() { return; }

    let key = spike as u32;
    let unit = LIVE.with(|live| live.iter().find(|&&(spike, _)| spike == key).map(|&(_, unit)| unit));
    unsafe {
        if let Some(unit) = unit {
            // The flight direction is constant. The spawn anchor already
            // carries its rotation, including while the emitter is pending.
            particle::move_world_unit(unit, *position);
        } else {
            let angles = angles.map(|angle| angle as u16);
            FLIGHT.emit_tracked(0, Anchor::RotatedWorld(*position, angles), |unit| {
                LIVE.with(|live| {
                    live.push((key, unit));
                    HAS_LIVE.store(true, Ordering::Release);
                });
            });
        }
    }
}

#[unsafe(no_mangle)]
extern "C" fn lc_effect_stop(spike: *const c_void) {
    if !HAS_LIVE.load(Ordering::Acquire) {
        return;
    }
    let unit = LIVE.with(|live| {
        let index = live.iter().position(|&(key, _)| key == spike as u32)?;
        let unit = live.swap_remove(index).1;
        HAS_LIVE.store(!live.is_empty(), Ordering::Release);
        Some(unit)
    });
    if let Some(unit) = unit {
        unsafe { particle::stop_unit(unit) };
    }
}

#[unsafe(no_mangle)]
extern "C" fn lc_spike_fault(fault: u32) {
    forge::log::prelude::error!("[Lucent ARM] spike fault {fault}, native AI continues");
}
