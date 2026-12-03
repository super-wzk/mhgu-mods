use crate::port;
use alloc::vec::Vec;
use mhgu_sdk::{
    sync::Shared,
    weapon::style::particle::{self, Anchor},
};
static UNITS: Shared<Vec<(u32, u32)>> = Shared::new(Vec::new());
extern "C" fn released(unit: u32) {
    UNITS.with(|v| v.retain(|&(_, u)| u != unit));
}
#[derive(Default)]
pub(crate) struct OwnedEffect(u32);
impl OwnedEffect {
    pub(crate) fn emit(route: usize, anchor: Anchor) -> (Self, usize) {
        use core::sync::atomic::{AtomicBool, AtomicU32, Ordering};
        static READY: AtomicBool = AtomicBool::new(false);
        static NEXT: AtomicU32 = AtomicU32::new(1);
        if !READY.load(Ordering::Acquire) {
            if !particle::observe_release(released) {
                return (Self(0), 0);
            }
            READY.store(true, Ordering::Release);
        }
        let id = NEXT.fetch_add(1, Ordering::Relaxed);
        let mut accepted = 0;
        unsafe {
            port::EFFECTS.emit_tracked(route, anchor, |unit| {
                UNITS.with(|v| v.push((id, unit)));
                accepted += 1;
            });
        }
        (Self(id), accepted)
    }
    pub(super) fn move_to(&self, position: [f32; 3], heading: Option<u16>) {
        UNITS.with(|v| {
            for &(id, unit) in v.iter() {
                if id == self.0 {
                    unsafe {
                        match heading {
                            Some(yaw) => particle::pose_world_unit(unit, position, [0, yaw, 0]),
                            None => particle::move_world_unit(unit, position),
                        }
                    };
                }
            }
        });
    }
}
impl Drop for OwnedEffect {
    fn drop(&mut self) {
        while let Some(unit) = UNITS.with(|v| {
            v.iter()
                .position(|&(id, _)| id == self.0)
                .map(|i| v.swap_remove(i).1)
        }) {
            unsafe { particle::stop_unit(unit) }
        }
    }
}
