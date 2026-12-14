//! SDK MWS1 monster shell attack bridge for Jhen Mohran (replaces hooks #65/#66/#67/#69).
use core::sync::atomic::{AtomicBool, Ordering};
use mhgu_sdk::{
    combat::collision::HitShape,
    monster::{
        context::MonsterContext,
        world::{WorldCapsuleSweep, WorldShellAttack},
    },
};

const JHEN_SHELL_HTS_PATH: &core::ffi::CStr = c"jhen\\shell\\shl_hitsize";

static ERROR_LOGGED: AtomicBool = AtomicBool::new(false);

fn report(msg: &str) {
    if !ERROR_LOGGED.swap(true, Ordering::Relaxed) {
        forge::log::prelude::error!("jhen mws1: {msg}");
    }
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn jhen_mws_preload() -> u8 {
    u8::from(unsafe { HitShape::load(JHEN_SHELL_HTS_PATH) }.is_some())
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn jhen_mws_spawn_one(
    actor: u32,
    hds_row: *const u8,
    hts_grp: u8,
    serial: u16,
) -> u32 {
    if hds_row.is_null() {
        return 0;
    }
    let Some(ctx) = (unsafe { MonsterContext::from_raw(actor) }) else {
        return 0;
    };
    if !ctx.locally_owned() || ctx.health().0 == 0 {
        return 0;
    }
    let Some(shape) = (unsafe { HitShape::load(JHEN_SHELL_HTS_PATH) }) else {
        report("jhen\\shell\\shl_hitsize unavailable");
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
    match unsafe { ctx.spawn_world_shell_group(&attack, 1, serial) } {
        Some(id) => id,
        None => {
            report("MWS1 spawn_world_shell_group rejected");
            0
        }
    }
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn jhen_mws_sweep_one(
    actor: u32,
    id: u32,
    shape: *const WorldCapsuleSweep,
) -> u8 {
    if id == 0 || shape.is_null() {
        return 0;
    }
    let Some(ctx) = (unsafe { MonsterContext::from_raw(actor) }) else {
        return 0;
    };
    if !ctx.locally_owned() || ctx.health().0 == 0 {
        ctx.cancel_world_attack(id);
        return 0;
    }
    let sweep = unsafe { &*shape };
    u8::from(ctx.sweep_world_attack(id, sweep))
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn jhen_mws_cancel(actor: u32, id: u32) {
    if id == 0 {
        return;
    }
    if let Some(ctx) = unsafe { MonsterContext::from_raw(actor) } {
        ctx.cancel_world_attack(id);
    }
}
