//! Declarative registration helper for ported Frontier monsters.

use mhgu_sdk::{
    monster::{
        MonsterKind, MonsterSelector,
        behavior::{BehaviorHooks, BehaviorRegistry, RegisterError as BehaviorError},
        direction::{self, AttackDirection},
        emc::EmcOverlay,
        hit::{self, HunterHitFn},
        policy::BehaviorProfile,
        species::{self, CustomSpecies, Error as SpeciesError, OnCreate, Species, SpeciesManager},
    },
    quest::{Error as QuestError, QuestManager, UnlockCallback},
};

/// Complete Frontier monster definition registered during [`when_ready`].
pub struct MonsterPort {
    pub id: MonsterKind,
    pub data: &'static CustomSpecies,
    pub on_create: Option<OnCreate>,
    pub hooks: Option<(&'static MonsterSelector, &'static BehaviorHooks)>,
    pub profile: Option<&'static BehaviorProfile>,
    pub emc: Option<&'static EmcOverlay>,
    pub directions: Option<&'static [AttackDirection]>,
    pub on_hunter_hit: Option<HunterHitFn>,
    pub quest_unlock: Option<UnlockCallback>,
}

impl MonsterPort {
    /// Minimum configuration for a custom-resource species; optional fields default to `None`.
    pub const fn new(id: MonsterKind, data: &'static CustomSpecies) -> Self {
        Self {
            id,
            data,
            on_create: None,
            hooks: None,
            profile: None,
            emc: None,
            directions: None,
            on_hunter_hit: None,
            quest_unlock: None,
        }
    }
}

/// Error returned when [`register`] fails at a sub-service step.
#[derive(Debug, PartialEq, Eq)]
pub enum RegisterError {
    Quest(QuestError),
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

/// Register a ported monster's quest unlock, species, behavior, directions, hit hook,
/// and Frontier particle model renderer on GU's game thread.
pub fn register(port: &MonsterPort) -> Result<(), RegisterError> {
    if let Some(unlock) = port.quest_unlock {
        QuestManager::current()
            .ok_or(RegisterError::Quest(QuestError::ServiceUnavailable))?
            .register_unlock(unlock)
            .map_err(RegisterError::Quest)?;
    }

    SpeciesManager::current()
        .ok_or(RegisterError::Species(SpeciesError::ServiceUnavailable))?
        .register(
            Species {
                id: port.id,
                on_create: port.on_create,
            },
            port.data,
        )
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
        && !direction::register(port.id, directions)
    {
        return Err(RegisterError::DirectionUnavailable);
    }

    if let Some(on_hunter_hit) = port.on_hunter_hit
        && !hit::register(port.id, on_hunter_hit)
    {
        return Err(RegisterError::HitUnavailable);
    }

    crate::effects::model::install();
    Ok(())
}
