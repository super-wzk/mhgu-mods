//! Release-tracked GU particle handles (`observe_release` + `stop_unit` on `Drop`).
//! Adapted directly from `em107-disufiroa/src/particle.rs` so persistent/looping
//! emitters (`life = 6464`) and moving projectile shells never leak or linger.

use alloc::{collections::BTreeMap, vec::Vec};
use core::sync::atomic::{AtomicU32, Ordering};
use mhgu_sdk::{
    particle::{self, Anchor},
    sync::Shared,
};

use crate::port::EFFECTS;

static LIVE: Shared<BTreeMap<u32, u32>> = Shared::new(BTreeMap::new());
static NEXT: AtomicU32 = AtomicU32::new(1);

extern "C" fn release(unit: u32) {
    LIVE.with(|live| {
        live.remove(&unit);
    });
}

pub struct Effect {
    units: Vec<u32>,
    id: u32,
}

impl Effect {
    pub fn new(route: usize, anchor: Anchor) -> Option<Self> {
        Self::from_bank(&EFFECTS,route,anchor)
    }

    pub fn from_bank(bank:&'static particle::Bank,route:usize,anchor:Anchor)->Option<Self> {
        if !particle::observe_release(release) {
            return None;
        }
        let id = NEXT.fetch_add(1, Ordering::Relaxed);
        let mut units = Vec::new();
        unsafe {
            bank.emit_tracked(route, anchor, |unit| {
                LIVE.with(|live| {
                    live.insert(unit, id);
                });
                units.push(unit);
            });
        }
        (!units.is_empty()).then_some(Self { units, id })
    }

    // Only finite world emitters. Release tracking without killing
    // authored smoke/embers when the damaging sphere has expired.
    pub fn finish_naturally(mut self) {
        LIVE.with(|live| {
            for u in self.units.drain(..) {
                if live.get(&u)==Some(&self.id) {live.remove(&u);}
            }
        });
    }

    pub fn accepted_units(&self)->usize {self.units.len()}

    pub fn alive(&self) -> bool {
        LIVE.with(|live| self.units.iter().any(|u| live.get(u) == Some(&self.id)))
    }

    pub fn move_to(&self, position: [f32; 3], angles: [u16; 3]) {
        for &unit in &self.units {
            if LIVE.with(|live| live.get(&unit).copied()) == Some(self.id) {
                unsafe { particle::pose_world_unit(unit, position, angles) };
            }
        }
    }
}

impl Drop for Effect {
    fn drop(&mut self) {
        for &unit in &self.units {
            let owned = LIVE.with(|live| {
                if live.get(&unit) != Some(&self.id) {
                    return false;
                }
                live.remove(&unit);
                true
            });
            if owned {
                unsafe { particle::stop_unit(unit) };
            }
        }
    }
}
