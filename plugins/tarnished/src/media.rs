use crate::{
    STYLE_ID,
    equipment::Set,
    moveset::{Cue, Damage, Hit},
};
use mhgu_sdk::{
    combat::{
        collision::{CachedHitShape, Contact, FixedDamage, HitShape},
        hit::HitPolicy,
        melee::{BLADE_CONTACT_OFFSETS, DamageKind, MonsterReaction, Strike, StrikePower},
    },
    hunter::{Hunter, party::PLAYER_COUNT},
    particle::{self, Anchor, TrackedUnits},
    sound,
    sync::Shared,
    weapon::Element,
};

pub struct Media {
    pub shapes: CachedHitShape,
    /// Indexed by HTS group. GU may allocate either contact slot to either hand.
    pub blades: &'static [crate::sweep::Blade],
    pub effects: particle::Bank,
    pub sounds: sound::Bank,
    /// Blade-attached effect offsets in wrist local space (1 for single sword, 2 for paired).
    pub edges: &'static [[f32; 3]],
}

#[derive(Default)]
pub struct Blades {
    serials: [Option<u16>; 2],
    pub sweeps: [Option<crate::sweep::Sweep>; 2],
}

impl Blades {
    // The opening pull follows the hunter's root for its full window.
    unsafe fn fixed(
        &mut self,
        actor: u32,
        shape: &HitShape,
        group: u8,
        damage: FixedDamage,
        art_gain: u16,
    ) {
        for (index, offset) in BLADE_CONTACT_OFFSETS.into_iter().enumerate() {
            let Some(contact) = (unsafe { Contact::from_raw(actor + offset) }) else {
                continue;
            };
            if contact.enabled() && contact.duration() > 0. {
                continue;
            }
            let policy = HitPolicy::DEFAULT.group(group, 0);
            if unsafe { policy.fixed(actor, contact, damage, shape) } {
                contact.set_art_gain(art_gain);
                self.serials[index] = Some(contact.hit_serial());
                self.sweeps[index] = None;
            }
            return;
        }
    }

    /// Only the contact constructed by this action may be closed on interruption.
    pub unsafe fn cancel(&self, actor: u32) {
        for (offset, blade) in BLADE_CONTACT_OFFSETS.into_iter().zip(self.serials) {
            if let Some(blade) = blade
                && let Some(hit) = unsafe { Contact::from_raw(actor + offset) }
                && hit.owner_address() == actor
                && hit.hit_serial() == blade
            {
                hit.disable();
            }
        }
    }
}

// Keep every layer of both hands, the gather + pull, and one full seven-node wave.
const BLADE_SLOTS: usize = 2 * 3;
const ACTION_WORLD_SLOTS: usize = 3 + 6;
const ACTION_SLOTS: usize = BLADE_SLOTS + ACTION_WORLD_SLOTS;
const STEP_SLOTS: usize = 10;
const DETACHED_SLOTS: usize = 7 * STEP_SLOTS;
const PER_HUNTER: usize = ACTION_SLOTS + DETACHED_SLOTS;
static UNITS: TrackedUnits<{ PER_HUNTER * PLAYER_COUNT }> = TrackedUnits::new();
static ACTION_CURSOR: Shared<[usize; PLAYER_COUNT]> = Shared::new([0; PLAYER_COUNT]);
static DETACHED_CURSOR: Shared<[usize; PLAYER_COUNT]> = Shared::new([0; PLAYER_COUNT]);

pub fn bind() -> bool {
    extern "C" fn released(unit: u32) {
        UNITS.forget(unit);
    }
    // Restore GU stage bindings after drawing our retail FXR model particles.
    unsafe extern "C" fn matches(params: u32) -> bool {
        unsafe {
            particle::model_path_starts_with(params, b"er\\tarnished")
                || particle::model_path_starts_with(params, b"effect\\tarnished\\")
        }
    }
    unsafe extern "C" fn draw(
        native: particle::DrawModel,
        generator: u32,
        _: u32,
        context: u32,
        gain: u32,
    ) -> u32 {
        unsafe { native(generator, context, gain) }
    }
    static RENDERER: particle::ModelRenderer = particle::ModelRenderer { matches, draw };
    UNITS.bind(STYLE_ID, released) && particle::bind_model(&RENDERER)
}

pub unsafe fn stop(index: usize) {
    // Stop blade-attached and action-owned world layers when an attack stops/cancels.
    // Detached shockwaves and propagating ground waves finish naturally.
    let base = index * PER_HUNTER;
    unsafe { UNITS.stop_slots(base..base + ACTION_SLOTS) };
    ACTION_CURSOR.with(|cursors| cursors[index] = 0);
}

pub unsafe fn stop_all(index: usize) {
    let base = index * PER_HUNTER;
    unsafe { UNITS.stop_slots(base..base + PER_HUNTER) };
    ACTION_CURSOR.with(|cursors| cursors[index] = 0);
    DETACHED_CURSOR.with(|cursors| cursors[index] = 0);
}

pub unsafe fn emit_ground(
    fx: &particle::Bank,
    index: usize,
    route: usize,
    mut position: [f32; 3],
    yaw: u16,
    detached: bool,
    rings: Option<(u32, [u16; 3])>,
) {
    let (cursors, offset, capacity) = if detached {
        (&DETACHED_CURSOR, ACTION_SLOTS, DETACHED_SLOTS)
    } else {
        (&ACTION_CURSOR, BLADE_SLOTS, ACTION_WORLD_SLOTS)
    };
    let layers = usize::from(fx.layer_count(route).unwrap_or(0));
    if layers == 0 || layers > capacity {
        return;
    }
    // Keep detached slots aligned even after a seven-layer charged burst.
    // Otherwise the last step can wrap over the first step of the same wave.
    let stride = if detached { STEP_SLOTS } else { layers };
    if layers > stride {
        return;
    }
    let slot = cursors.with(|state| {
        let cur = &mut state[index];
        if *cur + stride > capacity {
            *cur = 0;
        }
        let start = *cur;
        *cur += stride;
        index * PER_HUNTER + offset + start
    });
    // A small bias keeps coplanar sheets above the floor's depth buffer.
    position[1] += 1.;
    let mut upright = u32::MAX;
    if let Some((mask, angles)) = rings {
        let tilted = Anchor::ScaledWorld {
            position,
            angles,
            scale: 1.,
        };
        unsafe { UNITS.emit_layers(fx, route, tilted, mask, slot) };
        upright &= !mask;
    }
    unsafe { UNITS.emit_layers(fx, route, Anchor::World(position, yaw), upright, slot) };
}

impl Set {
    pub unsafe fn cue(&self, hunter: Hunter<'_>, index: usize, cue: Cue, take: &mut u8) {
        let base = index * PER_HUNTER;
        let fx = &self.media.effects;
        match cue {
            Cue::Sound { first, takes } => {
                self.media.sounds.play_hunter(hunter, first + *take % takes);
                if takes > 1 {
                    *take = take.wrapping_add(1);
                }
            }
            Cue::Blades => {
                // GU owns a separate particle parent embedded in the hunter.
                let Some(parent) = hunter.character().particle_parent() else {
                    return;
                };
                let stride = usize::from(fx.layer_count(0).unwrap_or(0));
                for (i, &edge) in self.media.edges.iter().enumerate() {
                    let offset = i * stride;
                    if stride == 0 || offset + stride > BLADE_SLOTS {
                        break;
                    }
                    let anchor = Anchor::JointPose {
                        parent,
                        joint: self.hands[i].joint as i16,
                        offset: Some(edge),
                    };
                    unsafe { UNITS.emit_layers(fx, 0, anchor, u32::MAX, base + offset) };
                }
            }
            Cue::Spray(route) => {
                let Some(parent) = hunter.character().particle_parent() else {
                    return;
                };
                let anchor = Anchor::JointPose {
                    parent,
                    joint: self.hands[0].joint as i16,
                    offset: Some(self.media.edges[0]),
                };
                // Two spray layers and a separate end-of-combo splash.
                let slot = base + 2 * route;
                unsafe {
                    UNITS.stop_slots(slot..slot + 2);
                    UNITS.emit_layers(fx, route, anchor, u32::MAX, slot);
                }
            }
            Cue::Trail(route) => {
                let actor = hunter.character();
                let anchor = Anchor::World(actor.position(), actor.model_yaw());
                let slot = base + BLADE_SLOTS;
                unsafe {
                    UNITS.stop_slots(slot..slot + ACTION_WORLD_SLOTS);
                    UNITS.emit_layers(fx, route, anchor, u32::MAX, slot);
                }
            }
            Cue::Ground {
                route,
                detached,
                rings,
            } => {
                let actor = hunter.character();
                let mut position = actor.position();
                let yaw = actor.model_yaw();
                let tilt = actor
                    .floor_at(position)
                    .filter(|floor| (position[1] - floor).abs() <= 80.)
                    .and_then(|floor| {
                        position[1] = floor;
                        crate::terrain::ring_angles(actor, position, yaw)
                    });
                unsafe {
                    emit_ground(
                        fx,
                        index,
                        route,
                        position,
                        yaw,
                        detached,
                        tilt.map(|a| (rings, a)),
                    )
                };
            }
        }
    }

    pub unsafe fn strike(
        &'static self,
        hunter: Hunter<'_>,
        hit: Hit,
        duration: f32,
        blades: &mut Blades,
    ) {
        let actor = hunter.actor_address();
        let Some(shape) = (unsafe { self.media.shapes.load() }) else {
            return;
        };
        let (motion, stop, near) = match hit.damage {
            Damage::Cut { motion, stop } => (motion, stop, None),
            Damage::CloseCut { motion, stop, near } => (motion, stop, Some(near)),
            Damage::BloodArc {
                motion,
                stop,
                radius,
                forward,
            } => {
                let strike = Strike {
                    delay: 0.,
                    duration,
                    power: StrikePower { motion, bonus: 0 },
                    damage: DamageKind::Slash,
                    stun: 0,
                    hitstop: stop,
                    deflectable: false,
                    reaction: MonsterReaction::Native,
                };
                unsafe {
                    crate::shock::spawn_strike(
                        hunter, hit.group, hit.bleed, &strike, radius, forward, &shape,
                    );
                }
                return;
            }
            Damage::Fixed {
                percent,
                stun,
                art_gain,
                world,
            } => {
                let Some(attack) = hunter.attack_power() else {
                    return;
                };
                let damage = FixedDamage {
                    physical: (i32::from(attack.max(0)) * i32::from(percent) / 100) as u16,
                    element: 0,
                    attribute: Element::NONE,
                    stun,
                    duration,
                };
                if let Some(area) = world {
                    unsafe {
                        crate::shock::spawn(self, hunter, area, hit.group, damage, art_gain, &shape)
                    };
                } else {
                    unsafe { blades.fixed(actor, &shape, hit.group, damage, art_gain) };
                }
                return;
            }
        };
        let serials = || {
            BLADE_CONTACT_OFFSETS
                .map(|offset| unsafe { Contact::from_raw(actor + offset) }.map(Contact::hit_serial))
        };
        let before = serials();
        let strike = Strike {
            delay: 0.,
            duration,
            power: StrikePower { motion, bonus: 0 },
            damage: DamageKind::Slash,
            stun: 0,
            hitstop: stop,
            deflectable: false,
            reaction: MonsterReaction::Native,
        };
        if HitPolicy::DEFAULT
            .group(hit.group, hit.bleed)
            .strike(actor, &strike, &shape)
        {
            for (i, serial) in serials().into_iter().enumerate() {
                if serial != before[i] {
                    blades.serials[i] = serial;
                    blades.sweeps[i] = serial.and_then(|serial| {
                        let blade = self.media.blades.get(usize::from(hit.group))?;
                        shape.rows_in_first_group(crate::sweep::COUNT as u32)?;
                        Some(crate::sweep::Sweep::new(
                            blade,
                            actor + BLADE_CONTACT_OFFSETS[i],
                            serial,
                            near,
                        ))
                    });
                }
            }
        }
    }
}
