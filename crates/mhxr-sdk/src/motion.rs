//! Explore player motion banks and drawn rolls. Clip numbers are the port's
//! logical IDs, independent of the slots GU reserves for each hunter model.
use core::sync::atomic::{AtomicU32, Ordering::Relaxed};
#[cfg(all(target_arch = "arm", target_endian = "little"))]
use mhgu_sdk::weapon::style::action;

pub const PRIVATE: u32 = 0x10000;
const BASES: [u16; 3] = [1000, 1200, 1400];

/// Split a converted XR motion ID into the bank number and local slot.
pub fn split(clip: u16) -> Option<(usize, u8)> {
    let bank = BASES.iter().position(|base| clip / 100 == base / 100)?;
    Some((bank, (clip % 100) as u8))
}

#[cfg(all(target_arch = "arm", target_endian = "little"))]
pub struct MotionBanks(action::MotionBanks<3>);

#[cfg(all(target_arch = "arm", target_endian = "little"))]
impl MotionBanks {
    pub const fn new(paths: [&'static core::ffi::CStr; 3]) -> Self {
        Self(action::MotionBanks::new(paths))
    }

    /// # Safety
    /// Use the live quest hunter during GU motion encoding.
    pub unsafe fn encode(&self, actor: u32, clip: u16) -> Option<u16> {
        let (bank, slot) = split(clip)?;
        unsafe { self.0.encode(actor, bank, slot) }
    }

    /// # Safety
    /// The hunter must still own the packed motion.
    pub unsafe fn decode(&self, actor: u32, packed: u16) -> Option<u16> {
        let bank = unsafe { self.0.group(actor, packed)? };
        let slot = packed as u8 & !action::MotionBanks::<3>::VARIANT_BIT;
        (slot < 100).then(|| BASES[bank] + u16::from(slot))
    }

    /// # Safety
    /// Bind on the game thread after the hunter's equipment has loaded.
    pub unsafe fn bind_for_hunt(&self, actor: u32, clips: [u16; 3]) {
        for clip in clips {
            unsafe { self.encode(actor, clip) };
        }
    }
}

/// Keep the selected roll across GU's synchronous request for motion 28.
pub struct DrawnRoll {
    clips: [u16; 3],
    saved: AtomicU32,
}

impl DrawnRoll {
    pub const fn new(forward: u16, left: u16, right: u16) -> Self {
        Self {
            clips: [forward, left, right],
            saved: AtomicU32::new(0),
        }
    }

    #[cfg(any(test, all(target_arch = "arm", target_endian = "little")))]
    fn remember(&self, actor: u32, relative_yaw: u16) {
        let angle = i32::from(relative_yaw as i16) * 360 / 65536;
        let side = match angle {
            45..=135 | -180..=-136 => 2,
            -135..=-45 | 136..=179 => 1,
            _ => 0,
        };
        // GU hunter addresses are word aligned.
        self.saved.store(actor | side, Relaxed);
    }

    #[cfg(all(target_arch = "arm", target_endian = "little"))]
    /// # Safety
    /// Use the live local hunter in an eligible ground action.
    pub unsafe fn enter(&self, actor: u32, relative_yaw: u16) -> bool {
        self.remember(actor, relative_yaw);
        let accepted = unsafe { action::transition_to(actor, 1, 6) };
        if !accepted {
            self.clear_for(actor);
        }
        accepted
    }

    pub fn clip(&self, actor: u32) -> u16 {
        let saved = self.saved.load(Relaxed);
        let side = if saved & !3 == actor { saved & 3 } else { 0 };
        self.clips[side as usize]
    }

    pub fn clear_for(&self, actor: u32) {
        let saved = self.saved.load(Relaxed);
        if saved & !3 == actor {
            let _ = self.saved.compare_exchange(saved, 0, Relaxed, Relaxed);
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn bank_boundaries() {
        assert_eq!(split(1001), Some((0, 1)));
        assert_eq!(split(1203), Some((1, 3)));
        assert_eq!(split(1452), Some((2, 52)));
        assert_eq!(split(1100), None);
        assert_eq!(split(5003), None);
    }

    #[test]
    fn roll_is_scoped_to_one_hunter() {
        let roll = DrawnRoll::new(1011, 1012, 1013);
        for (yaw, clip) in [(0, 1011), (0x4000, 1013), (0xc000, 1012), (0x8000, 1013)] {
            roll.remember(4, yaw);
            roll.clear_for(8);
            assert_eq!(roll.clip(4), clip);
            assert_eq!(roll.clip(8), 1011);
            roll.clear_for(4);
            assert_eq!(roll.clip(4), 1011);
        }
    }
}
