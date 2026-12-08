//! Declarative registration helper for ported Frontier monsters.

use mhgu_sdk::{
    monster::{
        MonsterSelector,
        behavior::{BehaviorHooks, BehaviorRegistry, RegisterError as BehaviorError},
        direction::{self, AttackDirection},
        emc::EmcOverlay,
        hit::{self, HunterHitFn},
        policy::BehaviorProfile,
        species::{self, Error as SpeciesError, SpeciesDefinition, SpeciesManager},
    },
};

/// Complete Frontier monster definition registered during [`when_ready`].
pub struct MonsterPort {
    pub species: &'static SpeciesDefinition,
    pub hooks: Option<(&'static MonsterSelector, &'static BehaviorHooks)>,
    pub profile: Option<&'static BehaviorProfile>,
    pub emc: Option<&'static EmcOverlay>,
    pub directions: Option<&'static [AttackDirection]>,
    pub on_hunter_hit: Option<HunterHitFn>,
}

impl MonsterPort {
    /// Minimum configuration for a ported monster; optional fields default to `None`.
    pub const fn new(species: &'static SpeciesDefinition) -> Self {
        Self {
            species,
            hooks: None,
            profile: None,
            emc: None,
            directions: None,
            on_hunter_hit: None,
        }
    }
}

/// Error returned when [`register`] fails at a sub-service step.
#[derive(Debug, PartialEq, Eq)]
pub enum RegisterError {
    Species(SpeciesError),
    BehaviorUnavailable,
    Behavior(BehaviorError),
    DirectionUnavailable,
    HitUnavailable,
}

/// Defer monster registration until `mhgu-sdk-runtime` is ready.
pub fn when_ready(init: extern "C" fn()) {
    species::when_ready(init);
}

/// Register a ported monster's species, behavior, directions, hit hook,
/// and Frontier particle model renderer on GU's game thread.
pub fn register(port: &MonsterPort) -> Result<(), RegisterError> {
    let id = port.species.id;
    SpeciesManager::current()
        .ok_or(RegisterError::Species(SpeciesError::ServiceUnavailable))?
        .register(port.species)
        .map_err(RegisterError::Species)?;

    if port.hooks.is_some() || port.profile.is_some() || port.emc.is_some() {
        let registry = BehaviorRegistry::current().ok_or(RegisterError::BehaviorUnavailable)?;
        if let Some((selector, hooks)) = port.hooks {
            registry
                .register_hooks(selector, hooks)
                .map_err(RegisterError::Behavior)?;
        }
        if let Some(profile) = port.profile {
            registry
                .register_profile(profile)
                .map_err(RegisterError::Behavior)?;
        }
        if let Some(emc) = port.emc {
            registry
                .register_emc_overlay(emc)
                .map_err(RegisterError::Behavior)?;
        }
    }

    if let Some(directions) = port.directions
        && !direction::register(id, directions)
    {
        return Err(RegisterError::DirectionUnavailable);
    }

    if let Some(on_hunter_hit) = port.on_hunter_hit
        && !hit::register(id, on_hunter_hit)
    {
        return Err(RegisterError::HitUnavailable);
    }

    crate::effects::model::install();
    Ok(())
}
