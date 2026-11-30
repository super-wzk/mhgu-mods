//! FZ 816F96BA accumulates dragon energy on the monster simulation owner.
//! 816B1A7C arms every full group; a second fist must not arm it twice.
use crate::{fx, gauge};
use mhgu_sdk::{
    combat::collision::hurt::{HurtScene, Monster, MonsterSpawn, QuestRank},
    sync::Shared,
    weapon::style::{action::melee::PartContact, hunter, movement, remote},
};

const DATA: &[u8] = include_bytes!("../target/assets/dragon.bin");
const TABLE: usize = 117 * 2 + 5 + 2;
fn arm_frames() -> f32 {
    2. * f32::from(u16::from_le_bytes([DATA[TABLE - 2], DATA[TABLE - 1]]))
}
const PROFILE: usize = 9 + 36 + 3 * 9 * 5;
const REBOUND_FLAGS: usize = TABLE + 177 * PROFILE;
const _: () = assert!(DATA.len() == REBOUND_FLAGS + 177);

pub fn can_rebound(kind: u16) -> bool {
    DATA[REBOUND_FLAGS + species(kind)] & 2 != 0
}
pub fn contact_class(row: u16) -> u8 {
    DATA[2 * usize::from(row) + 1]
}

pub fn detonator(tag: u16) -> bool {
    matches!(tag as u8, 12 | 14 | 27 | 28)
}

#[derive(Clone, Copy, Default)]
struct Part {
    charge: u16,
    bursts: u8,
    joint: u16,
    received: Option<(u8, u16)>,
    remaining: f32,
}
#[derive(Clone, Copy, Default)]
struct Fist {
    hits: u8,
    consumed: bool,
    received: Option<(u8, u16)>,
    burst: Option<FistBurst>,
}
#[derive(Clone, Copy)]
struct FistBurst {
    hits: u8,
    joint: u16,
    part: u8,
    remaining: f32,
}
#[derive(Clone, Copy)]
struct Target {
    spawn: MonsterSpawn,
    parts: [Part; 9],
    fists: [Fist; 4],
    bursting: u8,
    full: u16,
    halo_frame: f32,
    armed: u16,
    active: u16,
    sharpened: bool,
    delay: f32,
    serial: u16,
}
impl Target {
    fn new(spawn: MonsterSpawn) -> Self {
        Self {
            spawn,
            parts: [Part::default(); 9],
            fists: [Fist::default(); 4],
            bursting: 0,
            full: 0,
            halo_frame: 0.,
            armed: 0,
            active: 0,
            sharpened: false,
            delay: 0.,
            serial: 0,
        }
    }
}
static TARGETS: Shared<[Option<Target>; 10]> = Shared::new([None; 10]);

// GU 50B64 identifies the species from the packed kind. Deviants inherit
// their base profile. Unshared skeletons use the retail wyvern/small-monster
// profile until an individual GU part correspondence is established.
fn species(kind: u16) -> usize {
    match kind {
        0x1 | 0x401 => 1,    // Rathian
        0x2 | 0x402 => 11,   // Rathalos
        0x3 => 15,           // Khezu
        0x4 => 22,           // Basarios
        0x5 => 17,           // Gravios
        0x7 | 0x407 => 14,   // Diablos
        0x8 => 6,            // Yian Kut-Ku
        0x9 => 20,           // Gypceros
        0xa => 21,           // Plesioth
        0xb => 33,           // Kirin
        0xc => 7,            // Lao-Shan Lung
        0xd => 2,            // Fatalis
        0xe => 27,           // Velocidrome
        0xf => 28,           // Gendrome
        0x10 => 31,          // Iodrome
        0x11 => 8,           // Cephadrome
        0x12 | 0x412 => 40,  // Yian Garuga
        0x13 | 0x413 => 48,  // Daimyo Hermitaur
        0x14 | 0x414 => 67,  // Shogun Ceanataur
        0x15 => 52,          // Congalala
        0x16 => 51,          // Blangonga
        0x17 | 0x517 => 53,  // Rajang
        0x18 => 54,          // Kushala Daora
        0x19 => 59,          // Chameleos
        0x1b => 65,          // Teostra
        0x1e => 68,          // Bulldrome
        0x20 | 0x420 => 76,  // Tigrex
        0x21 => 77,          // Akantor
        0x24 => 75,          // Lavasioth
        0x25 | 0x425 => 159, // Nargacuga
        0x2a => 151,         // Barioth
        0x2b => 147,         // Deviljho
        0x2d | 0x42d => 152, // Uragaan
        0x39 | 0x439 => 146, // Zinogre
        0x3a => 165,         // Amatsu
        0x3f | 0x53f => 148, // Brachydios
        0x47 | 0x547 => 162, // Gore Magala
        0x48 => 164,         // Shagaru Magala
        0x4d => 169,         // Seregios
        0x10d => 36,         // Fatalis
        0x201 => 42,         // Gold Rathian
        0x202 => 41,         // Silver Rathalos
        0x20d => 71,         // Fatalis
        0x52b => 155,        // Deviljho
        0x1001 => 12,        // Aptonoth
        0x1002 => 25,        // Apceros
        0x1003 => 3,         // Kelbi
        0x1004 => 4,         // Mosswine
        0x1005 => 24,        // Hornetaur
        0x1006 => 19,        // Vespoid
        0x1007 => 9,         // Felyne
        0x1008 => 23,        // Melynx
        0x1009 => 16,        // Velociprey
        0x100a => 13,        // Genprey
        0x100b => 30,        // Ioprey
        0x100c => 34,        // Cephalos
        0x100d => 5,         // Bullfango
        0x100e => 70,        // Popo
        0x100f => 35,        // Giaprey
        0x1010 => 69,        // Anteka
        0x1011 => 56,        // Great Thunderbug
        0x1013 => 63,        // Remobra
        0x1014 => 66,        // Hermitaur
        0x1015 => 73,        // Ceanataur
        0x1016 => 62,        // Conga
        0x1017 => 61,        // Blango
        _ if kind & 0x1000 != 0 => 3,
        _ => 1,
    }
}

pub fn reset() {
    TARGETS.with(|slots| slots.fill(None));
    crate::media::flush_pierce(0);
}
struct Profile(&'static [u8], usize, Option<u32>);
impl Profile {
    fn new(kind: u16, rank: Option<QuestRank>) -> Self {
        let base = TABLE + species(kind) * PROFILE;
        let rank = match rank {
            Some(QuestRank::G) => 2,
            Some(QuestRank::High) => 1,
            _ => 0,
        };
        Self(
            &DATA[base..base + PROFILE],
            45 + 45 * rank,
            crate::anatomy::large_groups(kind),
        )
    }
    fn group(&self, part: u8) -> Option<usize> {
        let group = match self.2 {
            Some(map) => (map.checked_shr(4 * u32::from(part))? & 15) as u8,
            None => *self.0[..9].get(usize::from(part))?,
        };
        (group < 9).then_some(usize::from(group))
    }
    fn damage_fraction(&self, group: usize) -> f32 {
        let i = 9 + 4 * group;
        f32::from_le_bytes(self.0[i..i + 4].try_into().unwrap())
    }
    fn effect(&self, group: usize) -> u8 {
        self.0[self.1 + 5 * group + 4]
    }
    fn limit(&self, group: usize, count: u8) -> u16 {
        let at = self.1 + 5 * group;
        let word = |i| u16::from_le_bytes([self.0[i], self.0[i + 1]]);
        let step = if count == 0 {
            0
        } else {
            (u32::from(word(at + 2)) << (count - 1).min(16)).min(9999) as u16
        };
        word(at).saturating_add(step)
    }
}

// 816B1DA4 selects three hurt rows of this particular group with replacement.
// The material drop has just one flash. 816B1D3C chooses the tail blood family.
fn burst_visual(monster: &Monster<'_>, profile: &Profile, group: usize, effect: u8) {
    let route = match effect {
        1 => 11,
        3 => 9,
        4 => 10,
        5 => match species(monster.spawn().kind) {
            19 | 24 | 56 => 44,
            48 | 66 | 67 | 73 => 45,
            _ => 43,
        },
        6 => 47,
        7 => 12,
        8 => 46,
        _ => return,
    };
    scatter(
        monster,
        profile,
        group,
        route,
        if effect == 8 { 1 } else { 3 },
        |position| {
            if effect == 8 {
                monster.drop_material(position);
            }
        },
    );
}

// 816B278E and 816B1DA4 both sample joints with replacement.
fn scatter(
    monster: &Monster<'_>,
    profile: &Profile,
    group: usize,
    route: usize,
    flashes: u8,
    mut on_flash: impl FnMut([f32; 3]),
) {
    let mut joints = [0u16; 255];
    let mut count = 0;
    for (part, joint) in monster.hurt_part_joints() {
        if profile.group(part) == Some(group) {
            joints[count] = joint;
            count += 1;
        }
    }
    if count == 0 {
        return;
    }
    for _ in 0..flashes {
        let i = if count == 1 {
            0
        } else {
            (unsafe { mhgu_sdk::weapon::style::sound::random_u32() as usize }) % count
        };
        if let Some(position) = monster.joint_position(joints[i]) {
            unsafe {
                fx::FX.emit(
                    route,
                    mhgu_sdk::weapon::style::particle::Anchor::World(position, 0),
                );
            }
            on_flash(position);
        }
    }
}

// 816F96BA emits the buildup and piercing flashes at the world contact point.
fn hit_flash(
    monster: &Monster<'_>,
    profile: &Profile,
    group: usize,
    joint: u16,
    route: usize,
) -> Option<[f32; 3]> {
    let position = monster.joint_position(joint).or_else(|| {
        monster
            .hurt_part_joints()
            .filter(|&(part, _)| profile.group(part) == Some(group))
            .find_map(|(_, j)| monster.joint_position(j))
    });
    if let Some(point) = position {
        unsafe {
            fx::FX.emit(
                route,
                mhgu_sdk::weapon::style::particle::Anchor::World(point, 0),
            )
        };
    }
    position
}

fn target<'a>(slot: &'a mut Option<Target>, monster: &Monster<'_>) -> &'a mut Target {
    let spawn = monster.spawn();
    if slot.as_ref().is_none_or(|t| t.spawn != spawn) {
        *slot = Some(Target::new(spawn));
    }
    slot.as_mut().unwrap()
}

// A progress packet carries the absolute group total and burst count so
// that a new monster controller can continue from the last confirmed hit.
const ARM: u32 = 1 << 16;
const FIST: u32 = 1 << 17;
const GROUPS: u16 = (1 << 9) - 1;

fn hit_route(charge: u16, limit: u16) -> usize {
    if charge == limit {
        6
    } else if u32::from(charge) * 2 >= u32::from(limit) {
        7
    } else {
        8
    }
}
fn newer(last: &mut Option<(u8, u16)>, owner: u8, serial: u16) -> bool {
    if last.is_some_and(|(old, n)| old == owner && !(1..0x8000).contains(&serial.wrapping_sub(n))) {
        return false;
    }
    *last = Some((owner, serial));
    true
}
fn resonance(monster: &Monster<'_>, mask: u16) {
    if monster.spawn().kind & 0x1000 == 0
        && mhgu_sdk::weapon::registry::WeaponRegistry::current().and_then(|r| r.equipped())
            == Some(mhgu_sdk::weapon::EquippedWeapon::Custom(crate::TYPE))
    {
        gauge::resonate(mask.count_ones() as u8);
    }
}

pub fn start_dance(actor: u32) {
    let player = usize::from(unsafe { *((actor + 4177) as *const u8) });
    TARGETS.with(|targets| {
        for state in targets.iter_mut().flatten() {
            if let Some(fist) = state.fists.get_mut(player) {
                fist.hits = 0;
                fist.consumed = false;
            }
        }
    });
}

// 81DE19B4 counts family 100 rows 79..90 separately on each monster.
// The two finisher contacts (91 and 114) arm a single family-101:8 object.
fn fist_contact(actor: u32, hit: &PartContact, monster: &Monster<'_>, row: u8) {
    if hit.monster.kind & 0x1000 != 0 {
        return;
    }
    let player = usize::from(unsafe { *((actor + 4177) as *const u8) });
    let packet = TARGETS.with(|targets| {
        let state = target(&mut targets[usize::from(monster.local_slot())], monster);
        let fist = state.fists.get_mut(player)?;
        if fist.consumed {
            return None;
        }
        if row <= 90 {
            fist.hits = fist.hits.saturating_add(1);
        } else {
            if u16::from(fist.hits) < crate::program::param(1466) {
                return None;
            }
            fist.consumed = true;
            fist.burst = Some(FistBurst {
                hits: fist.hits,
                joint: hit.joint,
                part: hit.part,
                remaining: 72.,
            });
            state.bursting |= 1 << player;
        }
        state.serial = state.serial.wrapping_add(1);
        Some((
            state.serial,
            [
                u32::from(fist.hits) | u32::from(fist.consumed) << 8,
                u32::from(hit.joint) | (u32::from(hit.part) << 16),
            ],
        ))
    });
    if let Some((serial, detail)) = packet
        && monster.network_controller().is_some()
    {
        remote::send_monster_state(
            crate::STYLE.id,
            &hit.monster,
            serial,
            FIST | player as u32,
            &detail,
        );
    }
}

pub fn contact(actor: u32, hit: &PartContact) {
    let Some(scene) = (unsafe { hunter::local().and_then(|a| HurtScene::from_raw(a)) }) else {
        return;
    };
    let Some(monster) = scene.find_spawn(hit.monster) else {
        return;
    };
    let row = hit.tag as u8;
    if hit.owned && matches!(row, 79..=91 | 114) {
        fist_contact(actor, hit, &monster, row);
    }
    let profile = Profile::new(hit.monster.kind, scene.quest_rank());
    let Some(group) = profile.group(hit.part) else {
        return;
    };
    if detonator(hit.tag) {
        let point = hit_flash(&monster, &profile, group, hit.joint, 4)
            .or_else(|| monster.joint_position(0))
            .unwrap_or_else(|| unsafe { movement::position(actor) });
        crate::media::pierce_sound(false, point);
    }
    if !hit.owned {
        return;
    }
    let tag = usize::from(hit.tag as u8);
    let packet = TARGETS.with(|targets| {
        let state = target(&mut targets[usize::from(monster.local_slot())], &monster);
        let (value, detail) = if detonator(hit.tag) {
            // 816B1A7C only adds groups during an existing countdown if
            // this particular fist struck another group that is already full.
            if state.armed != 0
                && state.parts[group].charge < profile.limit(group, state.parts[group].bursts)
            {
                return None;
            }
            let mut fresh = 0;
            for (i, part) in state.parts.iter().enumerate() {
                if state.armed & (1 << i) == 0
                    && part.charge != 0
                    && part.charge >= profile.limit(i, part.bursts)
                {
                    fresh |= 1 << i;
                    monster.emit_joint_particle(&fx::FX, 3, part.joint, |_| {});
                }
            }
            if fresh == 0 {
                return None;
            }
            if state.armed == 0 {
                state.delay = arm_frames();
            }
            state.armed |= fresh;
            resonance(&monster, fresh);
            (
                ARM | u32::from(fresh),
                [u32::from(hit.joint), state.delay.to_bits()],
            )
        } else {
            let part = &mut state.parts[group];
            let mut gain = u16::from(DATA[2 * tag]);
            let tier = (hit.tag >> 8).min(5);
            if tier != 0 && DATA[2 * tag + 1] != 0 {
                gain = gain * u16::from(DATA[234 + usize::from(tier - 1)]) / 100;
            }
            if gain == 0 {
                return None;
            }
            let limit = profile.limit(group, part.bursts);
            if limit == 0 {
                return None;
            }
            let charge = part.charge.saturating_add(gain).min(limit);
            hit_flash(
                &monster,
                &profile,
                group,
                hit.joint,
                hit_route(charge, limit),
            );
            if charge == limit {
                state.full |= 1 << group;
            }
            // Armed groups keep the joint and total that were sent with the countdown.
            if state.armed & (1 << group) != 0 || part.charge == charge && part.joint == hit.joint {
                return None;
            }
            part.charge = charge;
            part.joint = hit.joint;
            (
                group as u32,
                [
                    u32::from(charge) | (u32::from(part.bursts) << 16),
                    u32::from(part.joint),
                ],
            )
        };
        state.serial = state.serial.wrapping_add(1);
        Some((state.serial, value, detail))
    });
    if let Some((serial, value, detail)) = packet
        && monster.network_controller().is_some()
    {
        remote::send_monster_state(crate::STYLE.id, &hit.monster, serial, value, &detail);
    }
}

pub extern "C" fn receive(event: &remote::MonsterState) {
    let Some(scene) = (unsafe { hunter::local().and_then(|a| HurtScene::from_raw(a)) }) else {
        return;
    };
    let Some(monster) = scene.find_spawn(event.spawn) else {
        return;
    };
    TARGETS.with(|targets| {
        let state = target(&mut targets[usize::from(monster.local_slot())], &monster);
        if let Some(part) = state.parts.get_mut(event.value as usize) {
            if !newer(&mut part.received, event.controller, event.serial) {
                return;
            }
            part.bursts = (event.detail[0] >> 16) as u8;
            let profile = Profile::new(event.spawn.kind, scene.quest_rank());
            let limit = profile.limit(event.value as usize, part.bursts);
            let bit = 1 << event.value;
            part.charge = (event.detail[0] as u16).min(limit);
            part.joint = event.detail[1] as u16;
            if limit > 0 && part.charge == limit {
                state.full |= bit;
            } else {
                state.full &= !bit;
            }
            hit_flash(
                &monster,
                &profile,
                event.value as usize,
                part.joint,
                hit_route(part.charge, limit),
            );
        } else if event.value & !3 == FIST {
            let player = (event.value & 3) as usize;
            let fist = &mut state.fists[player];
            if !newer(&mut fist.received, event.controller, event.serial) {
                return;
            }
            fist.hits = event.detail[0] as u8;
            fist.consumed = event.detail[0] & 256 != 0;
            if fist.consumed {
                fist.burst = Some(FistBurst {
                    hits: fist.hits,
                    joint: event.detail[1] as u16,
                    part: (event.detail[1] >> 16) as u8,
                    remaining: 72.,
                });
                state.bursting |= 1 << player;
            }
        } else if event.value & !u32::from(GROUPS) == ARM {
            let mask = event.value as u16;
            let delay = f32::from_bits(event.detail[1]);
            if !(0.0..=arm_frames()).contains(&delay) {
                return;
            }
            let mut fresh = 0;
            for (i, part) in state.parts.iter_mut().enumerate() {
                let bit = 1 << i;
                if mask & bit != 0
                    && newer(&mut part.received, event.controller, event.serial)
                    && state.armed & bit == 0
                {
                    fresh |= bit;
                    if part.charge == 0 {
                        part.joint = event.detail[0] as u16;
                    }
                    monster.emit_joint_particle(&fx::FX, 3, part.joint, |_| {});
                }
            }
            if fresh != 0 {
                state.delay = if state.armed == 0 {
                    delay
                } else {
                    state.delay.min(delay)
                };
                state.armed |= fresh;
                resonance(&monster, fresh);
            }
        }
    });
}

impl Target {
    fn tick_fists(&mut self, monster: Option<&Monster<'_>>, local: u32, elapsed: f32) {
        let mut mask = self.bursting;
        while mask != 0 {
            let player = mask.trailing_zeros() as usize;
            mask &= mask - 1;
            let slot = &mut self.fists[player].burst;
            let burst = slot.as_mut().unwrap();
            let before = burst.remaining;
            burst.remaining -= elapsed;
            let heavy = u16::from(burst.hits) >= crate::program::param(1474);
            if before > 0.
                && burst.remaining <= 0.
                && let Some(monster) = monster
            {
                let tier = if heavy {
                    2
                } else {
                    usize::from(u16::from(burst.hits) >= crate::program::param(1472))
                };
                monster.emit_joint_particle(&fx::FX, 29 + tier, burst.joint, |_| {});
                let caster = if usize::from(unsafe { *((local + 4177) as *const u8) }) == player {
                    Some(local)
                } else {
                    unsafe { remote::Roster::current() }
                        .and_then(|r| r.peer(player))
                        .filter(|&peer| unsafe { hunter::area(peer) == hunter::area(local) })
                };
                if let Some(caster) = caster {
                    unsafe {
                        crate::media::finishing_burst(
                            caster,
                            tier,
                            monster.joint_position(burst.joint),
                        )
                    };
                }
                monster.queue_part_damage(burst.part, crate::program::finishing_damage(burst.hits));
            }
            if heavy
                && before > -60.
                && burst.remaining <= -60.
                && let Some(monster) = monster
            {
                monster.emit_joint_particle(&fx::FX, 32, burst.joint, |_| {});
            }
            if burst.remaining <= if heavy { -60. } else { 0. } {
                *slot = None;
                self.bursting &= !(1 << player);
            }
        }
    }
    fn tick_effects(
        &mut self,
        monster: Option<&Monster<'_>>,
        profile: &Profile,
        actor: u32,
        frames: f32,
    ) {
        let mut groups = self.active;
        while groups != 0 {
            let group = groups.trailing_zeros() as usize;
            groups &= groups - 1;
            let part = &mut self.parts[group];
            let before = part.remaining;
            part.remaining = (before - frames).max(0.);
            match (profile.effect(group), monster) {
                (4, Some(monster)) => {
                    let radius = match species(self.spawn.kind) {
                        106 | 160 | 144 | 131 | 77 => 1050.,
                        149 | 93 => 1750.,
                        55 => 2100.,
                        _ => 350.,
                    };
                    let position = unsafe { movement::position(actor) };
                    let in_range = monster
                        .hurt_joints()
                        .filter_map(|id| monster.joint_position(id))
                        .any(|joint| {
                            (0..3)
                                .map(|i| (joint[i] - position[i]) * (joint[i] - position[i]))
                                .sum::<f32>()
                                < radius * radius
                        });
                    if in_range && unsafe { hunter::is_alive(actor) } {
                        unsafe { hunter::apply_attack_bonus(actor, 25, 1800.) };
                        if !self.sharpened {
                            unsafe { hunter::restore_sharpness(actor, 15) };
                            self.sharpened = true;
                        }
                    }
                }
                (5, Some(monster)) if monster.locally_owned() => {
                    let ticks =
                        libm::ceilf(before / 60.) as u16 - libm::ceilf(part.remaining / 60.) as u16;
                    if ticks != 0 {
                        for native in (0..8).filter(|&n| profile.group(n) == Some(group)) {
                            let damage = monster.stagger_limit(native) / 25;
                            for _ in 0..ticks {
                                monster.queue_part_damage(native, damage);
                                monster.queue_cut_buildup(native, damage);
                            }
                        }
                    }
                }
                _ => {}
            }
            if part.remaining == 0. {
                self.active &= !(1 << group);
            }
        }
    }
}

pub extern "C" fn update(scene: &HurtScene<'_>, _: bool) {
    let elapsed = scene.frames();
    if elapsed <= 0. {
        return;
    }
    TARGETS.with(|targets| {
        for (slot, state) in targets.iter_mut().enumerate() {
            let Some(state) = state.as_mut() else {
                continue;
            };
            if state.full | state.armed | state.active == 0 && state.bursting == 0 {
                continue;
            }
            let monster = scene
                .monster_at(slot as u8)
                .filter(|m| m.spawn() == state.spawn);
            let monster = monster.as_ref();
            let profile = Profile::new(state.spawn.kind, scene.quest_rank());
            // 816B3D4E offsets each group by its index in the 30 Hz scene clock.
            let previous = state.halo_frame;
            state.halo_frame = (previous + elapsed) % 120.;
            if let Some(monster) = monster {
                let mut mask = state.full | state.armed;
                while mask != 0 {
                    let i = mask.trailing_zeros() as usize;
                    mask &= mask - 1;
                    let shift = 2. * i as f32;
                    for (groups, period, route) in [
                        (state.full, 120., fx::FULL_HALO),
                        (state.armed, 30., fx::ARMED_HALO),
                    ] {
                        if groups & (1 << i) != 0 && (previous + shift) % period + elapsed >= period
                        {
                            let mut joint = state.parts[i].joint;
                            let mut count = 0;
                            for (part, j) in monster.hurt_part_joints() {
                                if profile.group(part) == Some(i) {
                                    count += 1;
                                    if count == 1
                                        || unsafe { mhgu_sdk::weapon::style::sound::random_u32() }
                                            % count
                                            == 0
                                    {
                                        joint = j;
                                    }
                                }
                            }
                            monster.emit_joint_particle(&fx::FX, route, joint, |_| {});
                        }
                    }
                }
            }
            if state.bursting != 0 {
                state.tick_fists(monster, scene.owner(), elapsed);
            }
            let before = if state.armed == 0 {
                elapsed
            } else {
                elapsed.min(state.delay)
            };
            if state.active != 0 {
                state.tick_effects(monster, &profile, scene.owner(), before);
            }
            if state.armed == 0 {
                continue;
            }
            state.delay -= before;
            if state.delay > 0. {
                continue;
            }
            let armed = core::mem::take(&mut state.armed);
            for (i, part) in state.parts.iter_mut().enumerate() {
                if armed & (1 << i) != 0 {
                    state.full &= !(1 << i);
                    part.charge = 0;
                    part.bursts = part.bursts.saturating_add(1);
                    let effect = profile.effect(i);
                    if let Some(monster) = monster {
                        let point = monster
                            .joint_position(part.joint)
                            .or_else(|| monster.joint_position(0))
                            .unwrap_or_else(|| unsafe { movement::position(scene.owner()) });
                        crate::media::pierce_sound(true, point);
                        scatter(monster, &profile, i, 5, 3, |_| {});
                        if monster.locally_owned() {
                            let amount =
                                (monster.max_health() as f32 * profile.damage_fraction(i)) as u16;
                            for native_part in (0..8).filter(|&p| profile.group(p) == Some(i)) {
                                monster.queue_part_damage(native_part, amount);
                            }
                        }
                        if effect == 1 {
                            monster.grant_hit_stun(crate::STYLE.id, 1, 1200.);
                        }
                        burst_visual(monster, &profile, i, effect);
                    }
                    if effect == 4 || effect == 5 {
                        state.active |= 1 << i;
                        part.remaining = if effect == 4 { 300. } else { 900. };
                        if effect == 4 {
                            state.sharpened = false;
                        }
                    }
                }
            }
            if state.active != 0 && before < elapsed {
                state.tick_effects(monster, &profile, scene.owner(), elapsed - before);
            }
        }
    });
    crate::media::flush_pierce(scene.owner());
}
