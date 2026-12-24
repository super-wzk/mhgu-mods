//! GU 1.4 native root-blend, slot-168 discontinuity guard, and tail-sweep model skip for em242.
//! Zero raw executable-memory hooks: clones CommonLarge's private actor vtable slot 168 only.

use super::{MonsterContext, port::RAGE, root_speed::ROOT_SPEED, state};
use mhgu_sdk::{
    combat::collision::scene_frames,
    particle::{self, DrawModel, ModelRenderer},
    sync::Shared,
};

// Same GU sampler as 721D4 and 53A288. AAPCS passes time bits in r3, GU expects s0.
#[unsafe(naked)]
unsafe extern "C" fn sample_root(
    _actor: u32,
    _out: *mut [f32; 4],
    _quat: u32,
    _time: u32,
    _entry: u32,
) {
    core::arch::naked_asm!("vmov s0, r3", "ldr r12, [sp]", "bx r12");
}

#[derive(Default, Clone, Copy)]
pub(crate) struct BlendRoot([[f32; 3]; 2]);

impl BlendRoot {
    pub fn capture(ctx: &MonsterContext<'_>) -> Self {
        let layer = ctx.character().motion_frame();
        let c = layer.frame.max(0.);
        if layer.ended || c >= layer.end {
            return Self::default();
        }
        #[repr(C, align(16))]
        struct Point([f32; 4]);
        let sample = |t: f32| {
            let mut p = Point([0.; 4]);
            unsafe {
                sample_root(
                    ctx.actor_address(),
                    &mut p.0,
                    0,
                    t.min(layer.end).to_bits(),
                    forge_sys::mem::forge_mem_getMainTextAddr() + 0x956fc8,
                );
            }
            p.0
        };
        let start = sample(c);
        Self([2., 2. * RAGE.2].map(|step| {
            let end = sample(c + step);
            core::array::from_fn(|i| (end[i] - start[i]) / step)
        }))
    }

    pub fn apply(&self, ctx: &MonsterContext<'_>, rate: f32) {
        // Only the outgoing velocity of GU 72170 (+5072..+5080).
        unsafe {
            ((ctx.actor_address() + 5072) as *mut [f32; 3])
                .write(self.0[usize::from(rate == RAGE.2)]);
        }
    }

    pub fn clear(ctx: &MonsterContext<'_>) {
        unsafe {
            ((ctx.actor_address() + 5072) as *mut [f32; 3]).write([0.; 3]);
        }
    }
}

// GU 1.4 ADB3C -> BLX at AE1FC (slot 168), between C27CC (status -> actor)
// and C2844 (actor -> status), before A8138 publishes the model position.
unsafe extern "C" fn after_terrain(actor: u32) {
    let Some(ctx) = (unsafe { MonsterContext::from_raw(actor) }) else {
        return;
    };
    if !ctx.locally_owned() || !matches!(ctx.character().area(), 2 | 3) {
        return;
    }
    let st = unsafe { *((actor + 5160) as *const u32) };
    if st == 0 {
        return;
    }
    let skip = state(&ctx, |s| {
        if s.controller.trip.moving() || s.controller.spiral.is_some() {
            s.last_position = None;
            true
        } else {
            false
        }
    });
    if skip {
        return;
    }
    unsafe {
        let terrain = *((actor + 30280) as *const u8) == 0
            && *((st + 2328) as *const u8) == 0
            && *((st + 425) as *const u8) & 4 == 0;
        let from = *(st as *const [f32; 3]);
        let step = *((st + 800) as *const [f32; 3]);
        let dst = (actor + 4976) as *mut [f32; 3];
        let out = dst.read();
        let dx = out[0] - from[0];
        let dz = out[2] - from[2];
        let travel2 = step[0] * step[0] + step[2] * step[2];
        let resolved2 = dx * dx + dz * dz;
        let push2 = (dx - step[0]) * (dx - step[0]) + (dz - step[2]) * (dz - step[2]);
        let pushed = terrain && resolved2 > travel2 && push2 > travel2;
        let motion = ctx.character().motion_frame();
        let anchor = state(&ctx, |s| {
            let c = &s.controller;
            let start = s.last_position.take()?;
            if c.clip == 0 || c.packed == u16::MAX || c.packed != ctx.character().packed_motion() {
                return None;
            }
            let mut speed = ROOT_SPEED.get(c.clip as usize).copied().unwrap_or(0);
            if c.outgoing.is_some() && (c.native_left > 0. || motion.blend > 0.) {
                speed = speed.max(ROOT_SPEED.get(c.outgoing_clip as usize).copied().unwrap_or(0));
            }
            let [sx, _, sz] = ctx.character().scale();
            let dt = ctx.character().scene_frames().max(scene_frames());
            let limit = f32::from(speed) * sx.max(sz) * c.motion_rate.max(1.) * dt;
            let x = out[0] - start[0];
            let z = out[2] - start[2];
            let distance2 = x * x + z * z;
            (distance2 > limit * limit).then_some((start, distance2, limit))
        });
        if !pushed && anchor.is_none() {
            return;
        }
        let collision: unsafe extern "C" fn(u32) -> u32 =
            core::mem::transmute((forge_sys::mem::forge_mem_getMainTextAddr() + 0x712a4) as usize);
        let row = collision(actor);
        if row == 0 {
            return;
        }
        let mode = *((st + 442) as *const u8);
        let mut radius = *((row + 48) as *const f32) * *((st + 2324) as *const f32);
        let scale = *((st + 432) as *const f32);
        if mode != 1 || *((st + 426) as *const u8) & 2 == 0 || !(0.6..=1.95).contains(&scale) {
            radius *= scale;
        }
        if !(radius > 0.) {
            return;
        }
        let jump = anchor.filter(|&(_, distance2, limit)| {
            let reach = limit + 2. * radius;
            distance2 > reach * reach
        });
        if jump.is_none() && !(pushed && push2 > 4. * radius * radius) {
            return;
        }
        let start = jump.map_or(from, |(pos, _, _)| pos);
        let mut accepted = [start[0], out[1], start[2]];
        if terrain && mode == 0 {
            accepted[1] = ctx.character().floor_at(start).unwrap_or(start[1]);
        }
        dst.write(accepted);
        state(&ctx, |s| {
            if s.wall_reports < 3 {
                s.wall_reports += 1;
                forge::log::prelude::warn!(
                    "em242 terrain clip={} out_clip={} frame={} blend100={} start=({},{}) step=({},{}) result=({},{}) radius={} prev=({},{}) limit={}",
                    s.controller.clip,
                    s.controller.outgoing_clip,
                    motion.frame as i32,
                    (motion.blend * 100.) as i32,
                    from[0] as i32,
                    from[2] as i32,
                    step[0] as i32,
                    step[2] as i32,
                    out[0] as i32,
                    out[2] as i32,
                    radius as i32,
                    start[0] as i32,
                    start[2] as i32,
                    jump.map_or(-1, |(_, _, limit)| limit as i32),
                );
            }
        });
    }
}

/// Clone CommonLarge's private actor vtable to install `after_terrain` at slot 168 only.
/// Touches zero executable memory or shared class tables.
pub(crate) fn install_vtable(ctx: &MonsterContext<'_>) {
    static METHODS: Shared<usize> = Shared::new(0);
    const SLOTS: usize = 286;
    let actor = ctx.actor_address() as *mut *const u32;
    unsafe {
        let table = actor.read();
        let base = forge_sys::mem::forge_mem_getMainTextAddr();
        if table.is_null() || table.add(168).read() != base + 0x6c01c {
            return;
        }
        let methods = METHODS.with(|cached| {
            if *cached == 0 {
                let mut copy = core::slice::from_raw_parts(table.sub(3), SLOTS + 3).to_vec();
                copy[3 + 168] = after_terrain as *const () as u32;
                *cached = copy.leak().as_ptr().add(3) as usize;
            }
            *cached
        });
        actor.write(methods as *const u32);
    }
}

// Preserved verbatim from Fix53-司银龙-扫尾性能01 (c88ed613e8ca):
// skip zero-scale single-node mesh draws for em242 tail-sweep particle models.
unsafe extern "C" fn sweep_matches(params: u32) -> bool {
    const PREFIX: &[u8; 26] = b"effect\\frontier_em242_00\\m";
    if params == 0 {
        return false;
    }
    unsafe {
        let path = ((params + 0x50) as *const [u8; 26]).read_unaligned();
        if &path != PREFIX {
            return false;
        }
        let fzr = ((params + 0x74) as *const [u8; 3]).read_unaligned();
        if &fzr != b"FZR" || ((params + 0x7e) as *const u16).read_unaligned() != 11 {
            return false;
        }
        if ((params + 0x88) as *const u32).read_unaligned() != 0x3046_5a46 {
            return false;
        }
        let word = ((params + 0x78) as *const u32).read_unaligned();
        if (word >> 16) != 0xfd09 {
            return false;
        }
        let id = (word & 0xffff) as u16;
        id.wrapping_sub(0x0212) < 0x59
            || id.wrapping_sub(0x02e9) < 0x59
            || id == 0x03b3
            || id == 0x03d0
            || id.wrapping_sub(0x08d2) < 0x22
            || id.wrapping_sub(0x0a7c) < 0x22
    }
}

unsafe extern "C" fn sweep_draw(
    native: DrawModel,
    generator: u32,
    _params: u32,
    context: u32,
    gain: u32,
) -> u32 {
    unsafe {
        let node = *((generator + 0xb0) as *const u32);
        if node != 0 && *((node + 4) as *const u32) == 0 {
            let s0 = ((node + 0xd0) as *const [u32; 3]).read_unaligned();
            let s1 = ((node + 0xe0) as *const [u32; 3]).read_unaligned();
            if ((s0[0] | s0[1] | s0[2]) & 0x7fff_ffff) == 0
                && ((s1[0] | s1[1] | s1[2]) & 0x7fff_ffff) == 0
            {
                return 0;
            }
        }
        native(generator, context, gain)
    }
}

pub(crate) fn install_sweep_model() {
    static RENDERER: ModelRenderer = ModelRenderer {
        matches: sweep_matches,
        draw: sweep_draw,
    };
    let _ = particle::bind_model(&RENDERER);
}
