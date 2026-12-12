use mhgu_sdk::monster::{context::MonsterContext, world::WorldAttack};

// The source generic 11 captures the world center on creation. The existing
// HDE world service keeps its native hit ID throughout the source window.
#[unsafe(no_mangle)]
unsafe extern "C" fn yama_world_attack(actor: u32, row: u32, position: *const [f32; 3]) -> u32 {
    let Some(mut ctx) = (unsafe { MonsterContext::from_raw(actor) }) else { return 0 };
    ctx.spawn_world_attack(&WorldAttack {
        row: row as u16,
        yaw: 0,
        position: unsafe { position.read_unaligned() },
        scale: 1.,
        delay: 0.,
        elapsed: 0.,
        damage_flags: 0,
    }).unwrap_or(0)
}

#[unsafe(no_mangle)]
unsafe extern "C" fn yama_cancel_world_attack(actor: u32, id: u32) {
    if let Some(mut ctx) = unsafe { MonsterContext::from_raw(actor) } {
        ctx.cancel_world_attack(id);
    }
}
