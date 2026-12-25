//! Elden Ring Hemorrhage (出血) status accumulation, burst settlement, and multiplayer sync.
//!
//! Kept strictly inside `plugins/tarnished` per SDK boundaries:
//! - Deterministic buildup per hit from `floor(level.attack / 10) * bleed_mv / 100`.
//! - Respects MHGU Status Atk (+2/+1/-1), Felyne Specialist (combined cap 1.25x),
//!   and Critical Status (independent 1.20x on positive crits).
//! - Unified thresholds: Large 300 / +150 / cap 1200; Small 150 / +75 / cap 600.
//! - 4.5s grace window then 10/s decay; 0.5s post-proc lockout prevents double-proc.
//! - Burst damage: `floor(attack_power * 0.55) + min(floor(max_hp * 0.025), 350)` via
//!   `DirectHit::mark_hit().apply()` on the monster simulation owner only.
use crate::{STYLE_ID, rivers};
use mhgu_sdk::{
    combat::{
        collision::hurt::{HurtScene, Monster, MonsterSpawn},
        damage::DamageSource,
        hit::DirectHit,
        melee::PartContact,
    },
    equipment::{EquipmentManager, EquipmentSlot, EquipmentView},
    hunter::{
        self, Hunter,
        party::{self, Member, Role},
    },
    particle::Anchor,
    sync::Shared,
    weapon::{EquipmentId, style::remote},
};
use mhgu_utilities_api::damage_numbers::{self, DamageStyle};

/// `mhgu::HunterDamageV2` & `mhgu::DamageNumbersV1` source for Hemorrhage bursts.
pub const HEMORRHAGE_SOURCE: DamageSource =
    DamageSource::new(u32::from_le_bytes(*b"ELDR"), 1);

const HEMORRHAGE_FX_ROUTE: usize = 2;
const HEMORRHAGE_SE_CUE: u8 = 15;

// Unified thresholds across quest ranks (small monsters halve all three values).
const LARGE_BASE: u32 = 300;
const LARGE_STEP: u32 = 150;
const LARGE_CAP: u32 = 1200;
const SMALL_BASE: u32 = 150;
const SMALL_STEP: u32 = 75;
const SMALL_CAP: u32 = 600;

// 60 Hz GU scene frames.
const GRACE_FRAMES: f32 = 270.0; // 4.5s
const LOCKOUT_FRAMES: f32 = 30.0; // 0.5s
const DECAY_PER_FRAME: f32 = 10.0 / 60.0; // 10 buildup/sec

// SMST packet tag in `MonsterState::value` upper byte.
const PROC_PACKET: u32 = 1 << 24;

// MHGU skill IDs verified from `0xe690c` (Status Atk) & `0x176ad0` (Critical Status).
const SKILL_STATUS_PLUS_2: u32 = 78;
const SKILL_STATUS_PLUS_1: u32 = 79;
const SKILL_STATUS_DOWN: u32 = 80;
const SKILL_CRIT_STATUS: u32 = 148;
const SKILL_GRAND_STATUS_A: u32 = 270;
const SKILL_GRAND_STATUS_B: u32 = 288;
const FOOD_SPECIALIST: u32 = 6;

const TARGET_SLOTS: usize = 10;

#[derive(Clone, Copy)]
struct PendingBurst {
    issuer: Option<Member>,
    hunter_slot: u8,
    part: u8,
    joint: u16,
    position: [f32; 3],
    attack_power: u16,
    procs: u8,
}

#[derive(Clone, Copy)]
struct BleedTarget {
    spawn: MonsterSpawn,
    charge: u32,
    procs: u8,
    grace: f32,
    lockout: f32,
    decay_frac: f32,
    serial: u16,
    received: Option<(u8, u16)>,
    pending: Option<PendingBurst>,
}

impl BleedTarget {
    fn new(spawn: MonsterSpawn) -> Self {
        Self {
            spawn,
            charge: 0,
            procs: 0,
            grace: 0.,
            lockout: 0.,
            decay_frac: 0.,
            serial: 0,
            received: None,
            pending: None,
        }
    }
}

static TARGETS: Shared<[Option<BleedTarget>; TARGET_SLOTS]> = Shared::new([None; TARGET_SLOTS]);

pub fn reset() {
    TARGETS.with(|slots| slots.fill(None));
}

pub extern "C" fn register_damage_style() {
    let style = DamageStyle::new(HEMORRHAGE_SOURCE)
        .color([220, 32, 52])
        .scale_pct(120)
        .hide_crit_mark()
        .label(c"出血");
    damage_numbers::register_style(&style);
}

pub fn threshold(procs: u8, small: bool) -> u32 {
    let (base, step, cap) = if small {
        (SMALL_BASE, SMALL_STEP, SMALL_CAP)
    } else {
        (LARGE_BASE, LARGE_STEP, LARGE_CAP)
    };
    (base + u32::from(procs).saturating_mul(step)).min(cap)
}

pub fn burst_amount(attack_power: u16, max_health: u32) -> u16 {
    let raw_part = (u32::from(attack_power) * 55) / 100;
    let hp_part = ((max_health.saturating_mul(25)) / 1000).min(350);
    (raw_part + hp_part).clamp(1, i16::MAX as u32) as u16
}

pub fn level_bleed_base(equipment_id: u16, upgrade: u16) -> Option<u16> {
    let manager = EquipmentManager::current()?;
    let id = EquipmentId::new(equipment_id)?;
    let level = manager.weapons().level(id, upgrade)?;
    Some((level.attack.max(0) as u16) / 10)
}

fn equipped_bleed_base(actor: u32) -> Option<u32> {
    let manager = EquipmentManager::current()?;
    let EquipmentView::Weapon { id, level, .. } =
        (unsafe { manager.equipped(actor, EquipmentSlot::Weapon)? })
    else {
        return None;
    };
    let upgrade = level.saturating_sub(1);
    let attack = manager.weapons().level(EquipmentId::new(id)?, upgrade)?.attack;
    Some((attack.max(0) as u32) / 10)
}

fn slot_for<'a>(
    targets: &'a mut [Option<BleedTarget>; TARGET_SLOTS],
    spawn: MonsterSpawn,
) -> Option<&'a mut BleedTarget> {
    if let Some(i) = targets
        .iter()
        .position(|slot| slot.is_some_and(|t| t.spawn == spawn))
    {
        return targets[i].as_mut();
    }
    if let Some(i) = targets.iter().position(Option::is_none) {
        targets[i] = Some(BleedTarget::new(spawn));
        return targets[i].as_mut();
    }
    // Fallback: recycle an idle slot with no active charge or pending burst.
    let i = targets
        .iter()
        .position(|slot| slot.is_some_and(|t| t.charge == 0 && t.pending.is_none()))?;
    targets[i] = Some(BleedTarget::new(spawn));
    targets[i].as_mut()
}

fn newer(last: &mut Option<(u8, u16)>, owner: u8, serial: u16) -> bool {
    if last.is_some_and(|(old, n)| old == owner && !(1..0x8000).contains(&serial.wrapping_sub(n))) {
        return false;
    }
    *last = Some((owner, serial));
    true
}

fn resolve_position(monster: &Monster<'_>, point: Option<[f32; 3]>, joint: u16) -> [f32; 3] {
    point
        .filter(|p| p.iter().all(|axis| axis.is_finite()) && *p != [0., 0., 0.])
        .or_else(|| monster.joint_position(joint))
        .unwrap_or_else(|| monster.character().position())
}

fn emit_proc_media(scene: &HurtScene<'_>, monster: &Monster<'_>, position: [f32; 3]) {
    if !monster.in_displayed_area() {
        return;
    }
    unsafe {
        rivers::SET
            .media
            .effects
            .emit(HEMORRHAGE_FX_ROUTE, Anchor::World(position, 0));
    }
    rivers::SET
        .media
        .sounds
        .play_hunter_at(scene.hunter(), HEMORRHAGE_SE_CUE, position);
}

/// Accumulate Hemorrhage buildup on the monster simulation owner when a bleed-tagged
/// Tarnished hit connects (`contact.tag` = bleed MV in percent, `0` = no bleed).
pub extern "C" fn on_part(actor: u32, contact: &PartContact) {
    if contact.tag == 0 || !contact.owned {
        return;
    }
    let Some(hunter) = (unsafe { Hunter::from_raw(actor) }) else {
        return;
    };
    let Some(base) = equipped_bleed_base(actor) else {
        return;
    };
    if base == 0 {
        return;
    }
    // MHGU Status Atk multipliers (`0xe690c`) + Felyne Specialist (`has_food_skill(6)`), capped at 1.25.
    let mut status = if unsafe {
        hunter.has_skill(SKILL_STATUS_PLUS_2)
            || hunter.has_skill(SKILL_GRAND_STATUS_A)
            || hunter.has_skill(SKILL_GRAND_STATUS_B)
    } {
        1.20f32
    } else if unsafe { hunter.has_skill(SKILL_STATUS_PLUS_1) } {
        1.10
    } else if unsafe { hunter.has_skill(SKILL_STATUS_DOWN) } {
        0.90
    } else {
        1.0
    };
    if unsafe { hunter.has_food_skill(FOOD_SPECIALIST) } {
        status *= 1.125;
    }
    status = status.min(1.25);

    // Critical Status (`0x176ad0`): independent 1.20x on positive critical hits.
    let crit = if contact.affinity > 1.0 && unsafe { hunter.has_skill(SKILL_CRIT_STATUS) } {
        1.20f32
    } else {
        1.0
    };

    let buildup =
        (base as f32 * f32::from(contact.tag) / 100.0 * status * crit + 1e-4) as u32;
    if buildup == 0 {
        return;
    }

    let small = contact.monster.kind & 0x1000 != 0;
    let member = party::member(actor);
    let hunter_slot = member.map_or(0, |m| m.slot);
    let attack_power = hunter.attack_power().unwrap_or(0).max(0) as u16;

    TARGETS.with(|targets| {
        let Some(target) = slot_for(targets, contact.monster) else {
            return;
        };
        if target.lockout > 0.0 {
            return;
        }
        target.charge = target.charge.saturating_add(buildup);
        target.grace = GRACE_FRAMES;
        target.decay_frac = 0.0;
        let limit = threshold(target.procs, small);
        if target.charge >= limit {
            target.charge = 0;
            target.procs = target.procs.saturating_add(1);
            target.lockout = LOCKOUT_FRAMES;
            target.grace = 0.0;
            target.pending = Some(PendingBurst {
                issuer: member,
                hunter_slot,
                part: contact.part,
                joint: contact.joint,
                position: contact.position,
                attack_power,
                procs: target.procs,
            });
        }
    });
}

/// Advance lockout/decay timers and settle any triggered Hemorrhage bursts after GU's pass.
pub extern "C" fn finish_pass(scene: &HurtScene<'_>, _active: bool) {
    let dt = scene.frames();
    let mut bursts: [Option<(MonsterSpawn, PendingBurst, u16)>; TARGET_SLOTS] = [None; TARGET_SLOTS];
    let mut count = 0usize;

    TARGETS.with(|targets| {
        for slot in targets.iter_mut() {
            let Some(target) = slot else { continue };
            if let Some(burst) = target.pending.take() {
                target.serial = target.serial.wrapping_add(1);
                bursts[count] = Some((target.spawn, burst, target.serial));
                count += 1;
            }
            if dt <= 0.0 {
                continue;
            }
            if target.lockout > 0.0 {
                target.lockout = (target.lockout - dt).max(0.0);
                continue;
            }
            if target.charge > 0 {
                if target.grace > 0.0 {
                    let rem = target.grace - dt;
                    if rem >= 0.0 {
                        target.grace = rem;
                    } else {
                        target.grace = 0.0;
                        target.decay_frac += (-rem) * DECAY_PER_FRAME;
                    }
                } else {
                    target.decay_frac += dt * DECAY_PER_FRAME;
                }
                let drop = target.decay_frac as u32;
                if drop > 0 {
                    target.decay_frac -= drop as f32;
                    target.charge = target.charge.saturating_sub(drop);
                    if target.charge == 0 {
                        target.decay_frac = 0.0;
                    }
                }
            }
        }
    });

    for (spawn, burst, serial) in bursts.into_iter().take(count).flatten() {
        let Some(monster) = scene.find_spawn(spawn) else {
            continue;
        };
        if !monster.locally_owned() {
            continue;
        }
        let amount = burst_amount(burst.attack_power, monster.max_health());
        let position = resolve_position(&monster, Some(burst.position), burst.joint);
        let mut hit = DirectHit::new(burst.hunter_slot, burst.part, amount, position).mark_hit();
        hit.source = HEMORRHAGE_SOURCE;
        let issuer = burst.issuer.filter(|m| m.current());
        hit.apply(&monster, issuer.as_ref());
        emit_proc_media(scene, &monster, position);

        if monster.network_controller().is_some()
            && burst.issuer.is_none_or(|m| m.role != Role::Simulated)
        {
            let value = PROC_PACKET
                | (u32::from(burst.procs) << 16)
                | (u32::from(burst.hunter_slot) << 8)
                | u32::from(burst.part);
            let detail = [u32::from(amount) | (u32::from(burst.joint) << 16), 0];
            remote::send_monster_state(STYLE_ID, &spawn, serial, value, &detail);
        }
    }
}

/// Receive a Hemorrhage proc broadcast from the monster's network controller.
pub extern "C" fn receive(event: &remote::MonsterState) {
    if event.value & 0xff00_0000 != PROC_PACKET {
        return;
    }
    let Some(scene) = (unsafe { hunter::local().and_then(|a| HurtScene::from_raw(a)) }) else {
        return;
    };
    let Some(monster) = scene.find_spawn(event.spawn) else {
        return;
    };
    if monster.locally_owned() {
        return;
    }

    let procs = ((event.value >> 16) & 0xff) as u8;
    let hunter_slot = ((event.value >> 8) & 0xff) as u8;
    let part = (event.value & 0xff) as u8;
    let amount = (event.detail[0] & 0xffff) as u16;
    let joint = (event.detail[0] >> 16) as u16;

    let accepted = TARGETS.with(|targets| {
        let Some(target) = slot_for(targets, event.spawn) else {
            return false;
        };
        if !newer(&mut target.received, event.controller, event.serial) {
            return false;
        }
        target.charge = 0;
        target.procs = target.procs.max(procs);
        target.lockout = LOCKOUT_FRAMES;
        target.grace = 0.0;
        target.decay_frac = 0.0;
        true
    });
    if !accepted {
        return;
    }

    let position = resolve_position(&monster, None, joint);
    emit_proc_media(&scene, &monster, position);
    if amount > 0 && part < 8 && monster.max_health() > 0 {
        let mut hit = DirectHit::new(hunter_slot, part, amount, position).mark_hit();
        hit.source = HEMORRHAGE_SOURCE;
        let estimate =
            ((f32::from(amount.min(i16::MAX as u16)) * monster.defense_rate()) as u32).max(1);
        hit.preview(&monster, estimate);
    }
}
