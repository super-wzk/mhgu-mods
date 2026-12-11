use mhgu_sdk::monster::{context::MonsterContext, projectile::{self, Provider, Sweep}};

const _: () = assert!(core::mem::size_of::<Sweep>() == 128);

unsafe extern "C" {
    fn shen_sdk_shot_scan(manager: u32);
    fn shen_shot_result();
}

extern "C" fn before(manager: u32) {
    unsafe { shen_sdk_shot_scan(manager) };
}

extern "C" fn after(_: u32) {
    unsafe { shen_shot_result() };
}

pub fn install() -> bool {
    projectile::register(&Provider { species: super::SHEN, before, after })
}

#[unsafe(no_mangle)]
unsafe extern "C" fn shen_sdk_floor(actor: u32, position: *const [f32; 3], height: *mut f32) -> i32 {
    let Some(ctx) = (unsafe { MonsterContext::from_raw(actor) }) else { return 0 };
    let Some(floor) = ctx.floor_at(unsafe { position.read() }) else { return 0 };
    unsafe { height.write(floor) };
    1
}

#[unsafe(no_mangle)]
unsafe extern "C" fn shen_sdk_projectile_submit(owner: u32, sweeps: *const Sweep, count: usize) -> i32 {
    let rows = unsafe { core::slice::from_raw_parts(sweeps, count) };
    i32::from(unsafe { projectile::submit(owner, rows) })
}

#[unsafe(no_mangle)]
extern "C" fn shen_sdk_projectile_result(owner: u32, id: u32, generation: u32) -> i32 {
    projectile::result(owner, id, generation).map_or(-1, i32::from)
}

#[unsafe(no_mangle)]
extern "C" fn shen_sdk_projectile_release(owner: u32) -> i32 {
    i32::from(projectile::release(owner))
}
