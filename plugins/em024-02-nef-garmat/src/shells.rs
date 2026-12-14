//! SDK MWS1 shell attack bridge for Nef-Garmat (zero uShellEmBase00 / shell hooks).
use core::sync::atomic::{AtomicBool, Ordering};
use mhgu_sdk::{
    combat::collision::HitShape,
    monster::{
        context::MonsterContext,
        world::{WorldCapsuleSweep, WorldShellAttack},
    },
};

static ERROR_LOGGED: AtomicBool = AtomicBool::new(false);

fn report(msg: &str) {
    if !ERROR_LOGGED.swap(true, Ordering::Relaxed) {
        forge::log::prelude::error!("nef mws1: {msg}");
    }
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn nef_mws_spawn_group(
    actor: u32,
    hds_row: *const u8,
    hts_grp: u8,
    count: u32,
    serial: u16,
) -> u32 {
    if hds_row.is_null() || !(1..=4).contains(&count) {
        return 0;
    }
    let Some(ctx) = (unsafe { MonsterContext::from_raw(actor) }) else {
        return 0;
    };
    if !ctx.locally_owned() || ctx.health().0 == 0 {
        return 0;
    }
    let Some(shape) = (unsafe { HitShape::load(c"shell\\em\\em024_02_shell00\\em024_02_00_hitsize") })
    else {
        report("em024_02_00_hitsize unavailable");
        return 0;
    };
    let mut row = [0u8; 56];
    unsafe { core::ptr::copy_nonoverlapping(hds_row, row.as_mut_ptr(), 56) };
    let attack = WorldShellAttack {
        row,
        hts: shape.as_raw(),
        group: hts_grp,
        targets: 31,
        monster_reaction: 255,
    };
    match unsafe { ctx.spawn_world_shell_group(&attack, count, serial) } {
        Some(id) => id,
        None => {
            report("MWS1 spawn_world_shell_group rejected");
            0
        }
    }
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn nef_mws_sweep_group(
    actor: u32,
    id: u32,
    shapes: *const WorldCapsuleSweep,
    count: u32,
) -> u8 {
    if id == 0 || shapes.is_null() || !(1..=4).contains(&count) {
        return 0;
    }
    let Some(ctx) = (unsafe { MonsterContext::from_raw(actor) }) else {
        return 0;
    };
    if !ctx.locally_owned() || ctx.health().0 == 0 {
        ctx.cancel_world_attack(id);
        return 0;
    }
    let slice = unsafe { core::slice::from_raw_parts(shapes, count as usize) };
    u8::from(ctx.sweep_world_group(id, slice))
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn nef_mws_cancel(actor: u32, id: u32) {
    if id == 0 {
        return;
    }
    if let Some(ctx) = unsafe { MonsterContext::from_raw(actor) } {
        ctx.cancel_world_attack(id);
    }
}
