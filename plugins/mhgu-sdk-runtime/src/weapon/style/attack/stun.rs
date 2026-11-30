//! Target-specific KO on confirmed hunter contacts that GU would leave at zero.
use crate::weapon::{gu, read, set};
use alloc::vec::Vec;
use core::sync::atomic::{AtomicBool, Ordering};
use mhgu_sdk::{
    combat::collision::hurt::{self, HitStun, HitStunService, MonsterSpawn},
    sync::Shared,
};

static ACTIVE: AtomicBool = AtomicBool::new(false);
static EFFECTS: Shared<Vec<HitStun>> = Shared::new(Vec::new());

extern "C" fn grant(effect: &HitStun) {
    if effect.frames <= 0.
        || !effect.frames.is_finite()
        || effect.amount == 0
        || super::super::registered_entry(effect.style).is_none()
    {
        return;
    }
    EFFECTS.with(|effects| {
        if let Some(old) = effects
            .iter_mut()
            .find(|e| e.target == effect.target && e.style == effect.style)
        {
            *old = *effect;
        } else {
            effects.push(*effect);
        }
        ACTIVE.store(true, Ordering::Release);
    });
}

pub(super) fn reset() {
    EFFECTS.with(Vec::clear);
    ACTIVE.store(false, Ordering::Release);
}

pub(in crate::weapon::style) fn tick() {
    if ACTIVE.load(Ordering::Acquire) {
        let dt = mhgu_sdk::combat::collision::scene_frames();
        EFFECTS.with(|effects| {
            effects.retain_mut(|e| {
                e.frames -= dt;
                e.frames > 0.
            });
            ACTIVE.store(!effects.is_empty(), Ordering::Release);
        });
    }
}

pub(super) unsafe fn contact(actor: u32, hit: u32, target: u32, part: u32) {
    if !ACTIVE.load(Ordering::Acquire) || actor == 0 || part == 0 {
        return;
    }
    unsafe {
        let Some(spawn) = MonsterSpawn::from_owned_damage_target(actor, target) else {
            return;
        };
        let amount = EFFECTS.with(|effects| {
            effects
                .iter()
                .filter(|e| e.target == target && e.spawn == spawn)
                .map(|e| e.amount)
                .max()
                .unwrap_or(0)
        });
        if amount == 0 {
            return;
        }
        // 176AD0 calls 9DB54 on nonzero KO. A positive hitzone guarantees
        // at least one point there. Only supply the missing contribution.
        if read::<u8>(hit, 86) != 0 {
            let zone = gu!(0xbab60, target, u32::from(read::<u8>(part, 6)));
            if zone != 0 && read::<u8>(zone, 8) != 0 {
                return;
            }
        }
        let status = read::<u32>(target, 5160);
        set(
            status,
            1234,
            read::<u16>(status, 1234).saturating_add(u16::from(amount)),
        );
    }
}

pub(super) fn install() {
    static SERVICE: HitStunService = HitStunService(grant);
    unsafe {
        hurt::publish_hit_stun(&SERVICE);
    }
}
