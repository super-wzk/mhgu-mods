use mhgu_sdk::monster::{
    ActionId, BehaviorEvent, MonsterSelector,
    behavior::{self, BehaviorHooks, BehaviorRegistry},
    context::MonsterContext,
    world::{WorldCapsuleSweep, WorldShellAttack},
};

const _: () = assert!(core::mem::size_of::<WorldCapsuleSweep>() == 40);
static SELECTOR: MonsterSelector = MonsterSelector::for_species(super::ABYSSAL);
static HOOKS: BehaviorHooks = BehaviorHooks {
    on_spawn: Some(spawned),
    on_event: Some(event),
    on_action_tick: Some(tick),
    ..BehaviorHooks::EMPTY
};

unsafe extern "C" {
    fn abyssal_shell_preload(actor: u32);
    fn abyssal_shell_retire(actor: u32);
    fn abyssal_shell_tick(actor: u32, authority: bool);
}

unsafe extern "C" fn spawned(ctx: &mut MonsterContext<'_>) {
    unsafe { abyssal_shell_preload(ctx.actor_address()) };
}

unsafe extern "C" fn event(ctx: &mut MonsterContext<'_>, event: BehaviorEvent) {
    if let BehaviorEvent::AreaChanged { .. } = event {
        unsafe { abyssal_shell_retire(ctx.actor_address()) };
    }
}

unsafe extern "C" fn tick(ctx: &mut MonsterContext<'_>, _: ActionId) {
    let actor = ctx.actor_address();
    if ctx.health().0 == 0 {
        unsafe { abyssal_shell_retire(actor) };
    } else {
        unsafe { abyssal_shell_tick(actor, ctx.locally_owned()) };
    }
}

use core::sync::atomic::{AtomicBool, Ordering};

static BOUND: AtomicBool = AtomicBool::new(false);

extern "C" fn bind() {
    if BOUND.swap(true, Ordering::AcqRel) {
        return;
    }
    let Some(registry) = BehaviorRegistry::current() else {
        BOUND.store(false, Ordering::Release);
        return;
    };
    if let Err(error) = registry.register_hooks(&SELECTOR, &HOOKS) {
        forge::log::prelude::error!("abyssal-water behavior registration: {error:?}");
    } else if super::query::bind(super::ABYSSAL) {
        super::native::ready(1);
    }
}

pub(super) fn register() {
    behavior::when_ready(bind);
}

#[unsafe(no_mangle)]
unsafe extern "C" fn abyssal_attack_spawn(
    owner: u32, hts: u32, row: &[u8; 56], count: u32, serial: u16, targets: u8,
) -> u32 {
    let Some(ctx) = (unsafe { MonsterContext::from_raw(owner) }) else { return 0 };
    let attack = WorldShellAttack { row: *row, hts, group: row[25], targets, monster_reaction: 255 };
    let id = if count == 1 && serial == u16::MAX {
        unsafe { ctx.spawn_world_shell_attack(&attack) }
    } else {
        unsafe { ctx.spawn_world_shell_group(&attack, count, serial) }
    };
    id.unwrap_or(0)
}

#[unsafe(no_mangle)]
unsafe extern "C" fn abyssal_attack_sweep(
    owner: u32, id: u32, sweeps: *const WorldCapsuleSweep, count: u32,
) -> bool {
    let Some(ctx) = (unsafe { MonsterContext::from_raw(owner) }) else { return false };
    match count {
        1 => ctx.sweep_world_attack(id, unsafe { &*sweeps }),
        2 => ctx.sweep_world_group(id, unsafe { core::slice::from_raw_parts(sweeps, 2) }),
        _ => false,
    }
}

#[unsafe(no_mangle)]
unsafe extern "C" fn abyssal_attack_contact(owner: u32, id: u32) -> i32 {
    unsafe { MonsterContext::from_raw(owner) }
        .and_then(|ctx| ctx.world_attack_contact(id))
        .map_or(-1, i32::from)
}

#[unsafe(no_mangle)]
unsafe extern "C" fn abyssal_attack_cancel(owner: u32, id: u32) {
    if let Some(ctx) = unsafe { MonsterContext::from_raw(owner) } {
        ctx.cancel_world_attack(id);
    }
}
