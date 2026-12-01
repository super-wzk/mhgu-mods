//! Declarative monster behavior rules, const builders, and host-portable validation.

use super::{ActionDecision, ActionId, MonsterSelector, TransitionMode};
use core::{ffi::CStr, fmt};

/// Stable FNV-1a 32-bit identifier for a third-party registered condition predicate.
#[derive(Clone, Copy, Debug, PartialEq, Eq, Hash)]
#[repr(transparent)]
pub struct PredicateId(pub u32);

impl PredicateId {
    /// Compute a stable ID from a namespaced C string (e.g. `c"frenzy::is_apex"`).
    pub const fn from_name(name: &CStr) -> Self {
        Self(fnv1a_32(name.to_bytes()))
    }
}

/// Stable FNV-1a 32-bit identifier for a third-party registered rule effect.
#[derive(Clone, Copy, Debug, PartialEq, Eq, Hash)]
#[repr(transparent)]
pub struct EffectId(pub u32);

impl EffectId {
    /// Compute a stable ID from a namespaced C string (e.g. `c"fx::spawn_nova"`).
    pub const fn from_name(name: &CStr) -> Self {
        Self(fnv1a_32(name.to_bytes()))
    }
}

const fn fnv1a_32(bytes: &[u8]) -> u32 {
    let mut hash = 0x811c_9dc5u32;
    let mut i = 0;
    while i < bytes.len() {
        hash ^= bytes[i] as u32;
        hash = hash.wrapping_mul(0x0100_0193);
        i += 1;
    }
    hash
}

/// Pure or extension-backed predicate evaluated against a live monster snapshot.
#[derive(Clone, Copy, Debug, PartialEq)]
#[repr(C)]
pub enum Condition {
    Always,
    HealthBelowRatio(f32),
    HealthAtLeastRatio(f32),
    DistanceRange { min: f32, max: f32 },
    PreviousAction(ActionId),
    Area(u8),
    SubKind(u8),
    QuestRankAtLeast(u8),
    PartBroken(u8),
    Enraged(bool),
    Fatigued(bool),
    Ferocious(bool),
    /// Third-party registered predicate; evaluates to `false` if unregistered.
    Custom { id: PredicateId, arg: u32 },
}

/// Outcome produced when an [`ActionRule`] matches.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(C)]
pub enum RuleOutcome {
    Native,
    Replace {
        action: ActionId,
        mode: TransitionMode,
    },
    Block,
    /// Third-party registered effect; falls back to `Native` if unregistered.
    Custom { id: EffectId, arg: u32 },
}

/// One declarative action rule with `const` builders for pure-Rust authoring.
#[derive(Clone, Copy, Debug, PartialEq)]
#[repr(C)]
pub struct ActionRule {
    pub trigger: ActionId,
    /// When true, only `trigger.group` is matched and `trigger.slot` is ignored.
    pub wildcard_slot: bool,
    pub condition: Condition,
    pub outcome: RuleOutcome,
    /// Higher priority rules are evaluated first; ties keep slice order.
    pub priority: u8,
}

impl ActionRule {
    /// Replace a specific `(group, slot)` action with `replacement`.
    pub const fn replace(trigger: ActionId, replacement: ActionId) -> Self {
        Self {
            trigger,
            wildcard_slot: false,
            condition: Condition::Always,
            outcome: RuleOutcome::Replace {
                action: replacement,
                mode: TransitionMode::Normal,
            },
            priority: 0,
        }
    }

    /// Replace any action in `group` with `replacement`.
    pub const fn replace_group(group: u8, replacement: ActionId) -> Self {
        Self {
            trigger: ActionId::new(group, 0),
            wildcard_slot: true,
            condition: Condition::Always,
            outcome: RuleOutcome::Replace {
                action: replacement,
                mode: TransitionMode::Normal,
            },
            priority: 0,
        }
    }

    /// Block a specific `(group, slot)` action request.
    pub const fn block(trigger: ActionId) -> Self {
        Self {
            trigger,
            wildcard_slot: false,
            condition: Condition::Always,
            outcome: RuleOutcome::Block,
            priority: 0,
        }
    }

    /// Invoke a third-party registered effect when `trigger` matches.
    pub const fn custom(trigger: ActionId, id: EffectId, arg: u32) -> Self {
        Self {
            trigger,
            wildcard_slot: false,
            condition: Condition::Always,
            outcome: RuleOutcome::Custom { id, arg },
            priority: 0,
        }
    }

    pub const fn when(mut self, condition: Condition) -> Self {
        self.condition = condition;
        self
    }

    pub const fn with_mode(mut self, new_mode: TransitionMode) -> Self {
        if let RuleOutcome::Replace { action, .. } = self.outcome {
            self.outcome = RuleOutcome::Replace {
                action,
                mode: new_mode,
            };
        }
        self
    }

    pub const fn with_priority(mut self, priority: u8) -> Self {
        self.priority = priority;
        self
    }
}

/// FFI-safe slice of rules attached to a [`MonsterSelector`].
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct BehaviorProfile {
    pub selector: MonsterSelector,
    pub rules: *const ActionRule,
    pub rule_count: usize,
}

unsafe impl Sync for BehaviorProfile {}

impl BehaviorProfile {
    pub const fn new(selector: MonsterSelector, rules: &'static [ActionRule]) -> Self {
        Self {
            selector,
            rules: rules.as_ptr(),
            rule_count: rules.len(),
        }
    }

    /// # Safety
    /// Valid for profiles constructed from `'static` slices or verified runtime storage.
    pub unsafe fn rules(&self) -> &[ActionRule] {
        if self.rules.is_null() || self.rule_count == 0 {
            &[]
        } else if self
            .rule_count
            .checked_mul(core::mem::size_of::<ActionRule>())
            .is_none_or(|bytes| bytes > isize::MAX as usize)
        {
            &[]
        } else {
            unsafe { core::slice::from_raw_parts(self.rules, self.rule_count) }
        }
    }
}

/// Snapshot of monster state used to evaluate built-in [`Condition`] predicates.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct RuleEvalState {
    pub area: u8,
    pub sub_kind: u8,
    pub quest_rank: u8,
    pub part_broken_mask: u8,
    pub target_valid_mask: u8,
    pub target_kind: u8,
    pub combat_mode: u8,
    pub emc_mode: u8,
    pub emc_table: u8,
    pub emc_state: u8,
    pub quest_map: u8,
    pub previous_action: ActionId,
    pub health_ratio: f32,
    pub target_distance: Option<f32>,
    pub target_angle: f32,
    pub target_dy: f32,
    pub self_ground_h: f32,
    pub actor_flags: u32,
    pub status_flags: u32,
    pub enraged: bool,
    pub fatigued: bool,
    pub ferocious: bool,
}

impl Default for RuleEvalState {
    fn default() -> Self {
        Self {
            area: 0,
            sub_kind: 0,
            quest_rank: 0,
            part_broken_mask: 0,
            target_valid_mask: 0,
            target_kind: 0,
            combat_mode: 0,
            emc_mode: 0,
            emc_table: 0,
            emc_state: 0xFF,
            quest_map: 0,
            previous_action: ActionId::new(0, 0),
            health_ratio: 1.0,
            target_distance: None,
            target_angle: 0.0,
            target_dy: 0.0,
            self_ground_h: 0.0,
            actor_flags: 0,
            status_flags: 0,
            enraged: false,
            fatigued: false,
            ferocious: false,
        }
    }
}

/// Validation failure for a declarative [`BehaviorProfile`].
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum ProfileError {
    NullRulesPointer,
    InvalidSliceSize,
    InvalidHealthRatio { index: usize },
    InvalidDistanceRange { index: usize },
}

impl fmt::Display for ProfileError {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        match self {
            Self::NullRulesPointer => write!(f, "profile has non-zero count with null rules pointer"),
            Self::InvalidSliceSize => write!(f, "profile byte size overflows isize::MAX"),
            Self::InvalidHealthRatio { index } => {
                write!(f, "rule {index} has health ratio outside 0.0..=1.0")
            }
            Self::InvalidDistanceRange { index } => {
                write!(f, "rule {index} has invalid distance range")
            }
        }
    }
}

/// Validate a rule slice before accepting or exporting a profile.
pub fn validate_rules(rules: &[ActionRule]) -> Result<(), ProfileError> {
    if rules
        .len()
        .checked_mul(core::mem::size_of::<ActionRule>())
        .is_none_or(|bytes| bytes > isize::MAX as usize)
    {
        return Err(ProfileError::InvalidSliceSize);
    }
    for (index, rule) in rules.iter().enumerate() {
        match rule.condition {
            Condition::HealthBelowRatio(ratio) | Condition::HealthAtLeastRatio(ratio) => {
                if !ratio.is_finite() || !(0.0..=1.0).contains(&ratio) {
                    return Err(ProfileError::InvalidHealthRatio { index });
                }
            }
            Condition::DistanceRange { min, max } => {
                if !min.is_finite() || !max.is_finite() || min < 0.0 || min > max {
                    return Err(ProfileError::InvalidDistanceRange { index });
                }
            }
            Condition::Always
            | Condition::PreviousAction(_)
            | Condition::Area(_)
            | Condition::SubKind(_)
            | Condition::QuestRankAtLeast(_)
            | Condition::PartBroken(_)
            | Condition::Enraged(_)
            | Condition::Fatigued(_)
            | Condition::Ferocious(_)
            | Condition::Custom { .. } => {}
        }
    }
    Ok(())
}

/// Evaluate rules without custom extension resolvers (custom predicates return `false`,
/// custom outcomes return `Native`).
pub fn evaluate_rules(
    rules: &[ActionRule],
    requested: ActionId,
    state: &RuleEvalState,
) -> ActionDecision {
    match evaluate_rules_outcome(rules, requested, state, |_, _| false) {
        RuleOutcome::Native | RuleOutcome::Custom { .. } => ActionDecision::Native,
        RuleOutcome::Replace { action, mode } => ActionDecision::Replace { action, mode },
        RuleOutcome::Block => ActionDecision::Block,
    }
}

/// Evaluate only the rule indices in `indices` (e.g. a per-group index bucket)
/// with a caller-supplied resolver for [`Condition::Custom`].
pub fn evaluate_indexed_outcome(
    rules: &[ActionRule],
    indices: &[usize],
    requested: ActionId,
    state: &RuleEvalState,
    mut custom_predicate: impl FnMut(PredicateId, u32) -> bool,
) -> RuleOutcome {
    let mut best: Option<&ActionRule> = None;
    for &idx in indices {
        let Some(rule) = rules.get(idx) else {
            continue;
        };
        let group_match = rule.trigger.group == requested.group;
        let slot_match = rule.wildcard_slot || rule.trigger.slot == requested.slot;
        if !(group_match && slot_match) {
            continue;
        }
        if !condition_matches(rule.condition, state, &mut custom_predicate) {
            continue;
        }
        if best.is_none_or(|current| rule.priority > current.priority) {
            best = Some(rule);
        }
    }
    best.map_or(RuleOutcome::Native, |rule| rule.outcome)
}

/// Evaluate rules with a caller-supplied resolver for [`Condition::Custom`], returning the
/// winning [`RuleOutcome`].
pub fn evaluate_rules_outcome(
    rules: &[ActionRule],
    requested: ActionId,
    state: &RuleEvalState,
    mut custom_predicate: impl FnMut(PredicateId, u32) -> bool,
) -> RuleOutcome {
    let mut best: Option<&ActionRule> = None;
    for rule in rules {
        let group_match = rule.trigger.group == requested.group;
        let slot_match = rule.wildcard_slot || rule.trigger.slot == requested.slot;
        if !(group_match && slot_match) {
            continue;
        }
        if !condition_matches(rule.condition, state, &mut custom_predicate) {
            continue;
        }
        if best.is_none_or(|current| rule.priority > current.priority) {
            best = Some(rule);
        }
    }
    best.map_or(RuleOutcome::Native, |rule| rule.outcome)
}

fn condition_matches(
    condition: Condition,
    state: &RuleEvalState,
    custom_predicate: &mut impl FnMut(PredicateId, u32) -> bool,
) -> bool {
    match condition {
        Condition::Always => true,
        Condition::HealthBelowRatio(limit) => state.health_ratio <= limit,
        Condition::HealthAtLeastRatio(limit) => state.health_ratio >= limit,
        Condition::DistanceRange { min, max } => state
            .target_distance
            .is_some_and(|d| d >= min && d <= max),
        Condition::PreviousAction(prev) => state.previous_action == prev,
        Condition::Area(area) => state.area == area,
        Condition::SubKind(sub) => state.sub_kind == sub,
        Condition::QuestRankAtLeast(rank) => state.quest_rank >= rank,
        Condition::PartBroken(part) => part < 8 && (state.part_broken_mask & (1 << part)) != 0,
        Condition::Enraged(expected) => state.enraged == expected,
        Condition::Fatigued(expected) => state.fatigued == expected,
        Condition::Ferocious(expected) => state.ferocious == expected,
        Condition::Custom { id, arg } => custom_predicate(id, arg),
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn const_builders_and_priority_evaluation() {
        const ROAR: ActionId = ActionId::new(1, 2);
        const BACKFLIP: ActionId = ActionId::new(2, 4);
        const TAIL: ActionId = ActionId::new(1, 9);

        const RULES: &[ActionRule] = &[
            ActionRule::replace(ROAR, TAIL).with_priority(1),
            ActionRule::replace_group(1, BACKFLIP)
                .when(Condition::HealthBelowRatio(0.35))
                .with_mode(TransitionMode::Force)
                .with_priority(10),
        ];
        validate_rules(RULES).unwrap();

        let high_hp = RuleEvalState {
            area: 5,
            health_ratio: 0.8,
            target_distance: Some(500.0),
            ..RuleEvalState::default()
        };
        assert_eq!(
            evaluate_rules(RULES, ROAR, &high_hp),
            ActionDecision::Replace {
                action: TAIL,
                mode: TransitionMode::Normal,
            }
        );

        let low_hp = RuleEvalState {
            health_ratio: 0.25,
            ..high_hp
        };
        assert_eq!(
            evaluate_rules(RULES, ROAR, &low_hp),
            ActionDecision::Replace {
                action: BACKFLIP,
                mode: TransitionMode::Force,
            }
        );
        assert_eq!(
            evaluate_rules(RULES, ActionId::new(3, 1), &low_hp),
            ActionDecision::Native
        );
    }

    #[test]
    fn custom_predicate_and_effect_outcomes() {
        const FRENZY: PredicateId = PredicateId::from_name(c"frenzy::is_apex");
        const NOVA: EffectId = EffectId::from_name(c"fx::spawn_nova");
        const ROAR: ActionId = ActionId::new(0, 3);

        assert_ne!(FRENZY.0, NOVA.0);

        const RULES: &[ActionRule] = &[ActionRule::custom(ROAR, NOVA, 42)
            .when(Condition::Custom { id: FRENZY, arg: 1 })];
        validate_rules(RULES).unwrap();

        let state = RuleEvalState {
            area: 1,
            ..RuleEvalState::default()
        };

        // Unregistered custom predicate falls back to Native.
        assert_eq!(evaluate_rules(RULES, ROAR, &state), ActionDecision::Native);

        // Registered predicate triggers Custom outcome.
        let outcome = evaluate_rules_outcome(RULES, ROAR, &state, |id, arg| {
            id == FRENZY && arg == 1
        });
        assert_eq!(outcome, RuleOutcome::Custom { id: NOVA, arg: 42 });
    }

    #[test]
    fn rejects_invalid_conditions() {
        let bad_ratio = [
            ActionRule::block(ActionId::new(0, 0)).when(Condition::HealthBelowRatio(1.5)),
        ];
        assert_eq!(
            validate_rules(&bad_ratio),
            Err(ProfileError::InvalidHealthRatio { index: 0 })
        );

        let bad_dist = [ActionRule::block(ActionId::new(0, 0)).when(Condition::DistanceRange {
            min: 300.0,
            max: 100.0,
        })];
        assert_eq!(
            validate_rules(&bad_dist),
            Err(ProfileError::InvalidDistanceRange { index: 0 })
        );
    }

    #[test]
    fn supports_unbounded_rules_and_indexed_evaluation() {
        let mut rules = alloc::vec::Vec::new();
        for slot in 0..300u16 {
            rules.push(ActionRule::replace(
                ActionId::new((slot / 100) as u8, (slot % 100) as u8),
                ActionId::new(9, (slot % 100) as u8),
            ));
        }
        validate_rules(&rules).unwrap();
        let group2: alloc::vec::Vec<usize> = (200..300).collect();
        let state = RuleEvalState {
            area: 1,
            ..RuleEvalState::default()
        };
        assert_eq!(
            evaluate_indexed_outcome(&rules, &group2, ActionId::new(2, 42), &state, |_, _| false),
            RuleOutcome::Replace {
                action: ActionId::new(9, 42),
                mode: TransitionMode::Normal,
            }
        );
    }
}
