#![no_std]
extern crate alloc;
mod lightning;
use core::sync::atomic::{AtomicBool, Ordering};
use mhfz_sdk::monster::{self, MonsterPort};
use mhgu_sdk::monster::{
    ActionId, BehaviorEvent, MonsterSelector, behavior, context::MonsterContext, species,
};

mod breaks;
mod combat;
mod hunter_status;
mod reaction;
mod sound;
mod tail;
mod turn;
#[path = "../target/assets/bindings.rs"]
mod port;

static SPECIES: species::SpeciesDefinition = species::SpeciesDefinition {
    alerts_hunters: Some(true),
    on_create: Some(created),
    ..species::SpeciesDefinition::custom(
        port::SPECIES,
        port::RESOURCES,
        species::SpeciesName::Single(c"极吼雷狼龙"),
        species::SpeciesIcon::Texture {
            code: 10146,
            path: c"GUI\\frontier\\species\\em057_11",
        },
    )
};
static SELECTOR: MonsterSelector = MonsterSelector::for_species(port::SPECIES);
static HOOKS: behavior::BehaviorHooks = behavior::BehaviorHooks {
    on_spawn: Some(spawned),
    on_action_tick: Some(tick),
    on_event: Some(event),
    ..behavior::BehaviorHooks::EMPTY
};
static PORT: MonsterPort = MonsterPort {
    hooks: Some((&SELECTOR, &HOOKS)),
    directions: Some(&port::ATTACK_DIRECTIONS),
    on_hunter_hit: Some(hunter_status::on_hunter_hit),
    ..MonsterPort::new(&SPECIES)
};
unsafe extern "C" fn event(ctx: &mut MonsterContext<'_>, ev: BehaviorEvent) {
    if let BehaviorEvent::PartThresholdCrossed { part } = ev {
        reaction::on_part_threshold(ctx, part);
    }
}
unsafe extern "C" fn spawned(ctx: &mut MonsterContext<'_>) {
    forge::log::prelude::info!(
        "em108 active: area={} pos={:?} model={} scale={:?} hp={:?}",
        ctx.area(),
        ctx.position().map(|v| v as i32),
        ctx.has_model(),
        ctx.scale(),
        ctx.health()
    );
}
fn resume(ctx: &mut MonsterContext<'_>) {
    ctx.resume_into_next_action(|next| port::motion(next).is_some());
}

unsafe extern "C" fn tick(ctx: &mut MonsterContext<'_>, action: ActionId) {
    turn::refresh_engagement(ctx);
    lightning::thunderbugs::update(ctx);
    tail::update(ctx);
    breaks::update(ctx);
    turn::advance_bug_bursts(ctx);
    if port::source_action(action) == Some((0, 18)) {
        turn::opening(ctx);
        breaks::set_hidden(ctx, turn::opening_hidden(ctx));
        return;
    }
    let bound = port::motion(action);
    if bound.is_some() && turn::recover_target(ctx, bound.is_some_and(|m| m.0 == 1)) {
        breaks::set_hidden(ctx, false);
        lightning::update(ctx, None);
        return;
    }
    let turn_request = port::source_action(action) == Some((1, 0));
    let motion = if turn_request {
        turn::choose(ctx).map(|(clip, blend)| (clip, 0, blend, blend))
    } else {
        bound
    };
    let clip = motion.map(|(clip, ..)| clip);
    let hold = turn::update(ctx, clip);
    breaks::set_hidden(ctx, clip == Some(182));
    lightning::update(ctx, clip);
    if reaction::tick(ctx, action) {
        return;
    }
    if action.group == 10
        && (114..=117).contains(&action.slot)
        && ctx.break_reaction_part() == port::TAIL_PART
        && ctx.tail_detached()
    {
        // Vita 816A0CDA selects body motion 111 for the species 146 sever.
        ctx.tick_motion_action(111, 0);
        return;
    }
    if hold {
        return;
    }
    if turn_request && motion.is_none() {
        resume(ctx);
    } else if let Some((clip, start, incoming, outgoing)) = motion {
        if clip == 177 {
            if ctx.entering_action() {
                if ctx.locally_owned() && !lightning::phase(ctx) {
                    resume(ctx);
                    return;
                }
                turn::begin_phase_turn(ctx);
            }
            let phase_turn = turn::active_phase_turn(ctx);
            if !ctx.entering_action()
                && phase_turn.is_some()
                && sound::active_clip(ctx) == phase_turn
            {
                turn::steer_phase_turn(ctx);
            }
            combat::tick(ctx, clip, start, incoming, outgoing, false, phase_turn);
        } else {
            combat::tick(ctx, clip, start, incoming, outgoing, false, None);
        }
    }
}

static READY: AtomicBool = AtomicBool::new(false);

extern "C" fn created(ctx: &mut MonsterContext<'_>) {
    lightning::created(ctx);
    unsafe { port::EFFECTS.preload() };
    breaks::update(ctx);
}

extern "C" fn bind() {
    if READY.load(Ordering::Acquire) {
        return;
    }
    match monster::register(&PORT) {
        Ok(()) => READY.store(true, Ordering::Release),
        Err(error) => forge::log::prelude::error!("em108-howling-zinogre: {error:?}"),
    }
}

extern "C" fn bind_stage() {
    let Some(mgr) = mhgu_sdk::stage::StageManager::current() else {
        return;
    };
    let names = [
        Some(c"古跡"),
        Some(c"Historical Site"),
        Some(c"Site historique"),
        Some(c"Sitio histórico"),
        Some(c"Historische Stätte"),
        Some(c"Sito storico"),
        Some(c"고적"),
        Some(c"古跡"),
        Some(c"古迹"),
    ];
    if let Err(error) = mgr.register(mhgu_sdk::stage::MapId(70), 2, names) {
        forge::log::prelude::error!("em108-howling-zinogre stage register: {error:?}");
    }
}

#[allow(clippy::not_unsafe_ptr_arg_deref)]
#[forge::entry]
fn start() {
    mhgu_sdk::stage::when_ready(bind_stage);
    monster::when_ready(bind);
}
