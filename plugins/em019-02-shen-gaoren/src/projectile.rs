use mhgu_sdk::monster::{
    context::MonsterContext,
    world::{WorldCapsuleSweep, WorldShellAttack},
};

const _: () = assert!(core::mem::size_of::<WorldCapsuleSweep>() == 40);

#[unsafe(no_mangle)]
unsafe extern "C" fn shen_sdk_floor(actor: u32, position: *const [f32; 3], height: *mut f32) -> i32 {
    let Some(ctx) = (unsafe { MonsterContext::from_raw(actor) }) else { return 0 };
    let Some(floor) = ctx.character().floor_at(unsafe { position.read() }) else { return 0 };
    unsafe { height.write(floor) };
    1
}

#[unsafe(no_mangle)]
unsafe extern "C" fn shen_sdk_attack_spawn(owner: u32, hts: u32, row: &[u8; 56]) -> u32 {
    let Some(ctx) = (unsafe { MonsterContext::from_raw(owner) }) else { return 0 };
    let attack = WorldShellAttack {
        row: *row,
        hts,
        group: 0,
        targets: 31,
        monster_reaction: 255,
    };
    unsafe { ctx.spawn_world_shell_attack(&attack) }.unwrap_or(0)
}

#[unsafe(no_mangle)]
unsafe extern "C" fn shen_sdk_attack_sweep(owner: u32, id: u32, sweep: &WorldCapsuleSweep) {
    if let Some(ctx) = unsafe { MonsterContext::from_raw(owner) } {
        ctx.sweep_world_attack(id, sweep);
    }
}

#[unsafe(no_mangle)]
unsafe extern "C" fn shen_sdk_attack_contact(owner: u32, id: u32) -> i32 {
    unsafe { MonsterContext::from_raw(owner) }
        .and_then(|ctx| ctx.world_attack_contact(id))
        .map_or(-1, i32::from)
}

#[unsafe(no_mangle)]
unsafe extern "C" fn shen_sdk_attack_cancel(owner: u32, id: u32) {
    if let Some(ctx) = unsafe { MonsterContext::from_raw(owner) } {
        ctx.cancel_world_attack(id);
    }
}
