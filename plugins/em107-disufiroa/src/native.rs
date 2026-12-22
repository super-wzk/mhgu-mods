use super::*;

// 49C68 would force both ends to the same height (1836B4/B8).
// 183140 uses the same virtual terrain masks and mode 2 without
// flattening the segment. 182F70 permits null normal and triangle outputs.
pub(super) fn intersection(
    ctx: &MonsterContext<'_>,
    from: [f32; 3],
    to: [f32; 3],
) -> Option<[f32; 3]> {
    unsafe {
        let base = forge::mem::text_addr();
        let scene = *((base + 0x21270e0) as *const u32);
        if scene == 0 {
            return None;
        }
        let segment: unsafe extern "C" fn(
            u32,
            u32,
            *const f32,
            *const f32,
            u32,
            *mut f32,
            u32,
            u32,
            u32,
        ) -> u32 = core::mem::transmute(base + 0x183140);
        let mut point = [0f32; 4];
        let ok = segment(
            scene,
            ctx.actor_address(),
            from.as_ptr(),
            to.as_ptr(),
            ctx.character().area().into(),
            point.as_mut_ptr(),
            0,
            0,
            0,
        );
        (ok != 0).then_some([point[0], point[1], point[2]])
    }
}

// Same GU sampler as 721D4 and 53A288. The output has four words.
// AAPCS passes the time bits in r3, GU expects s0. No VFP return value.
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
#[derive(Default)]
pub(super) struct BlendRoot([[f32; 3]; 2]);
impl BlendRoot {
    pub fn capture(ctx: &MonsterContext<'_>) -> Self {
        let layer = ctx.character().motion_frame();
        let c = layer.frame.max(0.);
        if c >= layer.end {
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
                    forge::mem::text_addr() + 0x956fc8,
                );
            }
            p.0
        };
        // FZ 81732978 fixes c through the blend. GU multiplies by its
        // own elapsed time, including a fractional last update (722A4).
        let start = sample(c);
        Self([2., 2. * RAGE.2].map(|step| {
            let end = sample(c + step);
            core::array::from_fn(|i| (end[i] - start[i]) / step)
        }))
    }
    pub fn apply(&self, ctx: &MonsterContext<'_>, rate: f32) {
        // Only the outgoing velocity of 72170. No actor/world translation here.
        unsafe {
            ((ctx.actor_address() + 5072) as *mut [f32; 3])
                .write(self.0[usize::from(rate == RAGE.2)]);
        }
    }
}

// GU 1.4 ADB3C, BLX at AE1FC. This slot is between C27CC (status -> actor)
// and C2844 (actor -> status), before A8138 publishes the model position.
// A6084 saves the requested step at status+800 BEFORE A6298 resolves the
// wall. Do not limit a long authored step, or the distance of a valid slide.
pub(super) unsafe extern "C" fn after_terrain(actor: u32) {
    let Some(ctx) = (unsafe { MonsterContext::from_raw(actor) }) else {
        return;
    };
    if !ctx.locally_owned() || ctx.character().area() != 1 {
        return;
    }
    let st = status(&ctx);
    unsafe {
        // AE1CC and A62D4 skip terrain in some modes. The root-motion
        // request still runs in A6084, including airborne attacks.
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
            if c.clip == 0 || c.packed != ctx.character().packed_motion() {
                return None;
            }
            let mut speed = data::ROOT_SPEED[c.clip as usize];
            if c.outgoing.is_some() && (c.native_left > 0. || motion.blend > 0.) {
                speed = speed.max(data::ROOT_SPEED[c.outgoing_clip as usize]);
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
        // A73E8..A7468: use the active collision row and its two scale
        // factors. An ordinary penetration correction can move a stationary
        // actor, but cannot require crossing its own entire collision body.
        let collision: unsafe extern "C" fn(u32) -> u32 =
            core::mem::transmute(forge::mem::text_addr() + 0x712a4);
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
        // Allow a full body diameter beyond the authored motion for
        // collision separation. Only reject an impossible discontinuity,
        // never rescale the controller's persistent velocity.
        let jump = anchor.filter(|&(_, distance2, limit)| {
            let reach = limit + 2. * radius;
            distance2 > reach * reach
        });
        if jump.is_none() && !(pushed && push2 > 4. * radius * radius) {
            return;
        }
        let start = jump.map_or(from, |(pos, _, _)| pos);
        // Reject just this invalid horizontal result. Keep the original
        // movement clock, yaw and airborne height. Re-query the ground at
        // the accepted position for grounded actors.
        let mut accepted = [start[0], out[1], start[2]];
        if terrain && mode == 0 {
            accepted[1] = ctx.character().floor_at(start).unwrap_or(start[1]);
        }
        dst.write(accepted);
        state(&ctx, |s| {
            if s.wall_reports < 3 {
                s.wall_reports += 1;
                forge::log::prelude::info!(
                    "em107 terrain clip={} frame={} start=({},{}) step=({},{}) result=({},{}) radius={} contacts={} previous=({},{}) limit={}",
                    s.controller.clip,
                    ctx.character().motion_frame().frame as i32,
                    from[0] as i32,
                    from[2] as i32,
                    step[0] as i32,
                    step[2] as i32,
                    out[0] as i32,
                    out[2] as i32,
                    radius as i32,
                    *((st + 2288) as *const u8),
                    start[0] as i32,
                    start[2] as i32,
                    jump.map_or(-1, |(_, _, limit)| limit as i32)
                );
            }
        });
    }
}
