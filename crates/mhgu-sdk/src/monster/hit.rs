//! Monster-to-hunter confirmed hit callback and pending reaction/ailment accessors.

use super::{MonsterKind, context::MonsterContext};
use crate::{
    service,
    weapon::style::{action, movement},
};
use core::marker::PhantomData;

/// Confirmed monster-to-hunter contact record populated by GU `0x178b00`.
pub struct HunterHit<'a> {
    hunter: u32,
    hit: u32,
    _marker: PhantomData<&'a mut ()>,
}

impl<'a> HunterHit<'a> {
    /// # Safety
    /// `hunter` and `hit` must be live GU hunter/contact pointers during `0x178b00`.
    #[doc(hidden)]
    pub unsafe fn new(hunter: u32, hit: u32) -> Self {
        Self {
            hunter,
            hit,
            _marker: PhantomData,
        }
    }

    pub fn hunter_action(&self) -> (u16, u16) {
        unsafe { action::current(self.hunter) }
    }

    pub fn is_hunter_airborne(&self) -> bool {
        unsafe { *((self.hunter + 9477) as *const u8) == 2 }
    }

    pub fn evade_invulnerability_remaining(&self) -> f32 {
        unsafe { movement::evade_invulnerability_remaining(self.hunter) }
    }

    /// Active thunderblight tier on the hunter (`0` = none).
    pub fn thunderblight_tier(&self) -> u8 {
        unsafe { ((*((self.hunter + 10320) as *const u32) >> 4) & 3) as u8 }
    }

    /// Hunter's current thunder resistance from equipped armor/skills.
    pub fn thunder_resist(&self) -> i16 {
        unsafe {
            let equipment = *((self.hunter + 5060) as *const u32);
            *((equipment + 848) as *const i16)
        }
    }

    pub fn reaction(&self) -> u8 {
        unsafe { *((self.hunter + 12822) as *const u8) }
    }

    pub fn set_reaction(&mut self, value: u8) {
        unsafe {
            *((self.hunter + 12822) as *mut u8) = value;
        }
    }

    pub fn stun(&self) -> i16 {
        unsafe { *((self.hunter + 12838) as *const i16) }
    }

    pub fn set_stun(&mut self, value: i16) {
        unsafe {
            *((self.hunter + 12838) as *mut i16) = value;
        }
    }

    pub fn thunder(&self) -> i16 {
        unsafe { *((self.hunter + 12860) as *const i16) }
    }

    pub fn set_thunder(&mut self, value: i16) {
        unsafe {
            *((self.hunter + 12860) as *mut i16) = value;
        }
    }

    pub fn hit_serial(&self) -> u16 {
        unsafe { *((self.hit + 52) as *const u16) }
    }

    pub fn hit_power(&self) -> u16 {
        unsafe { *((self.hit + 56) as *const u16) }
    }

    pub fn hit_reaction(&self) -> u8 {
        unsafe { *((self.hit + 58) as *const u8) }
    }

    pub fn incoming_yaw(&self) -> u16 {
        unsafe { *((self.hunter + 12824) as *const u16) }
    }

    pub fn hunter_yaw(&self) -> u16 {
        unsafe { *((self.hunter + 5280) as *const u16) }
    }

    pub fn hunter_position(&self) -> [f32; 3] {
        unsafe { *((self.hunter + 64) as *const [f32; 3]) }
    }
}

/// Callback invoked after GU confirms a monster-to-hunter hit (`0x178b00`).
pub type HunterHitFn = extern "C" fn(ctx: &MonsterContext<'_>, hit: &mut HunterHit<'_>);

const SERVICE: service::Endpoint<Service> =
    service::Endpoint::new(c"mhgu::MonsterHunterHit", *b"MHH1");

#[repr(C)]
#[doc(hidden)]
pub struct Service {
    pub register: unsafe extern "C" fn(MonsterKind, HunterHitFn) -> bool,
}

/// Register a confirmed-hit callback for one monster species on GU's game thread.
///
/// Re-registering the same `(kind, callback)` pair is idempotent.
pub fn register(kind: MonsterKind, callback: HunterHitFn) -> bool {
    unsafe { SERVICE.find_on_game_thread() }
        .is_some_and(|s| unsafe { (s.register)(kind, callback) })
}

/// # Safety
/// Call once during provider initialization with a process-lifetime service.
#[doc(hidden)]
pub unsafe fn publish(api: &'static Service) -> bool {
    unsafe { SERVICE.publish(api) }
}
