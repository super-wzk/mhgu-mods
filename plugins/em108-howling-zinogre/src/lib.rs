#![no_std]
extern crate alloc;
mod lightning;
use core::sync::atomic::{AtomicBool, Ordering};
use mhgu_sdk::monster::{ActionId, MonsterSelector, behavior, context::MonsterContext, species};

mod breaks;
mod combat;
mod hunter_status;
mod reaction;
mod sound;
mod tail;
mod turn;
mod port {
    include!(concat!(env!("OUT_DIR"), "/bindings.rs"));
}

static DATA: species::CustomSpecies = species::CustomSpecies {
    name: c"极吼雷狼龙",
    icon: species::QuestIcon::Texture {
        code: 197,
        path: c"GUI\\frontier_em108\\quest_icon",
    },
    hunter_rank_points: 0,
    alerts_hunters: true,
    resources: port::RESOURCES,
};
static SELECTOR: MonsterSelector = MonsterSelector::for_kind(port::SPECIES);
static HOOKS: behavior::BehaviorHooks = behavior::BehaviorHooks {
    on_spawn: Some(spawned),
    on_action_tick: Some(tick),
    ..behavior::BehaviorHooks::EMPTY
};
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
        return;
    }
    let bound = port::motion(action);
    if bound.is_some() && turn::recover_target(ctx, bound.is_some_and(|m| m.0 == 1)) {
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
        if clip == 177 && ctx.entering_action() && !lightning::phase(ctx) {
            resume(ctx);
        } else {
            combat::tick(ctx, clip, start, incoming, outgoing, false);
        }
    }
}

static READY: AtomicBool = AtomicBool::new(false);

// The GU counter asks its unlock script about the quest ID. Use the same
// availability as the original Hub quest whose rank and unlock conditions this trial retains.
#[forge::hook(offset = 0x3d7e90)]
unsafe fn quest_open(script: u32, answer: u32, number: u32) -> u32 {
    let template = match number {
        10337 => 10334,
        10775 => 10701,
        11491 => 11408,
        _ => return original!(script, answer, number),
    };
    if READY.load(Ordering::Acquire) {
        return original!(script, answer, template);
    }
    unsafe {
        *(answer as *mut u8) = 0;
    }
    0
}

extern "C" fn created(ctx: &mut MonsterContext<'_>) {
    lightning::created(ctx);
    unsafe { port::EFFECTS.preload() };
    breaks::update(ctx);
}

extern "C" fn bind() {
    if READY.load(Ordering::Acquire) {
        return;
    }
    let howling = species::Species {
        id: port::SPECIES,
        on_create: Some(created),
    };
    match species::register_custom(howling, &DATA) {
        Ok(()) => {
            if let Some(registry) = behavior::BehaviorRegistry::current() {
                match registry.register_hooks(&SELECTOR, &HOOKS) {
                    Ok(()) => {
                        if !mhgu_sdk::monster::direction::register(
                            port::SPECIES,
                            &port::ATTACK_DIRECTIONS,
                        ) {
                            forge::log::prelude::error!("em108 attack directions unavailable");
                        }
                        mhfz_sdk::effects::model::install();
                        reaction::install();
                        hunter_status::install();
                        READY.store(true, Ordering::Release);
                    }
                    Err(error) => forge::log::prelude::error!("em108 action hooks: {error:?}"),
                }
            }
        }
        Err(error) => forge::log::prelude::error!("em108-howling-zinogre: {error:?}"),
    }
}

#[allow(clippy::not_unsafe_ptr_arg_deref)]
#[forge::entry]
fn start() {
    forge::install_hook!(forge::mem::text_addr(), quest_open);
    behavior::when_ready(bind);
}
