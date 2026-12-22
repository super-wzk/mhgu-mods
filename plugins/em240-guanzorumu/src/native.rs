//! GU 1.4 native bridges for Guanzorumu (`em240_00`) and Egyurasu (`em241_00`).
//!
//! Zero raw executable-memory hooks: clones CommonLarge's private actor vtable
//! (identical to `em107-disufiroa/src/reaction.rs::install`) to install:
//! - slot 140 (`cut_allowed`): tail severing gated at HP <= 30% & grounded
//! - slot 168 (`after_terrain`): root-motion wall-push discontinuity guard

use crate::{data, state, status};
use mhgu_sdk::{
    combat::collision::scene_frames,
    geometry::Bearing,
    monster::context::MonsterContext,
    sync::Shared,
    weapon::style::feedback::camera_vertical,
};

/// AAPCS -> GU 1.4 VFP bridge for `0x956FC8` root-motion sampler (`BlendRoot`).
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

fn root_at(ctx: &MonsterContext<'_>, time: f32) -> [f32; 4] {
    #[repr(C, align(16))]
    struct Point([f32; 4]);
    let mut p = Point([0.0; 4]);
    unsafe {
        sample_root(ctx.actor_address(), &mut p.0, 0, time.to_bits(),
                    forge::mem::text_addr() + 0x956FC8);
    }
    p.0
}

pub(super) fn forward_travel(ctx: &MonsterContext<'_>, from: f32, to: f32) -> f32 {
    root_at(ctx, to)[2] - root_at(ctx, from)[2]
}

#[derive(Default, Clone, Copy)]
pub struct BlendRoot([[f32; 3]; 2]);

impl BlendRoot {
    pub fn capture(ctx: &MonsterContext<'_>) -> Self {
        let layer = ctx.character().motion_frame();
        let c = layer.frame.max(0.0);
        if c >= layer.end {
            return Self::default();
        }
        let sample = |t: f32| root_at(ctx, t.min(layer.end));
        let start = sample(c);
        Self([2.0, 2.0 * data::RAGE.2].map(|step| {
            let end = sample(c + step);
            core::array::from_fn(|i| (end[i] - start[i]) / step)
        }))
    }

    pub fn apply(&self, ctx: &MonsterContext<'_>, rate: f32) {
        unsafe {
            ((ctx.actor_address() + 5072) as *mut [f32; 3])
                .write(self.0[usize::from(rate == data::RAGE.2)]);
        }
    }
}

/// Target/alert and 5B454 already test +46583. Do not mark a live roster
/// monster as the separate demo object allocated by CD3A0. That bit also
/// bypasses AD59C's normal transform setup and changes 71A40 / AD484.
pub fn set_non_target_boss(actor: u32) {
    if actor == 0 {
        return;
    }
    unsafe {
        *((actor + 46583) as *mut u8) = 1;
    }
}

/// The SDK action callback follows GU ADB3C. Actors initialized via the
/// 68208 path take its +480 return and skip A5F7C. Run only that missed
/// native decision, leaving the area, action, fade and species tests intact.
/// The later AE42C / 723D4 pass owns the unit flag.
pub fn update_egyurasu_display(actor:u32) {
    unsafe {
        if *((actor+29734) as *const u8)==0 {return;}
        let update:unsafe extern "C" fn(u32)->u32 =
            core::mem::transmute(forge::mem::text_addr()+0xA5F7C);
        update(actor);
    }
}

/// Detach an `uEnemy` from GU 1.4 quest boss target HUD slots (`sub_C2634(actor, -1)`).
pub fn detach_boss_target_slot(actor: u32) {
    if actor == 0 {
        return;
    }
    unsafe {
        let base = forge::mem::text_addr();
        let bind_target: unsafe extern "C" fn(u32, i32) =
            core::mem::transmute(base + 0xC2634);
        bind_target(actor, -1);
    }
}

/// Enable/disable GU 1.4 terrain floor snapping for airborne actors (`em107-disufiroa` verified).
pub fn set_airborne_terrain_skip(actor: u32, skip: bool) {
    if actor == 0 {
        return;
    }
    unsafe {
        let v = u8::from(skip);
        *((actor + 30280) as *mut u8) = v;
        let st = *((actor + 5160) as *const u32);
        if st != 0 {
            *((st + 2328) as *mut u8) = v;
        }
    }
}

/// Dynamically spawn an `em241_00` Egyurasu into GU 1.4 `sEnemy` (`dword_1851FE0`) via `sub_5D628`.
/// Immediately marks `actor+46583 = 1` (hidden from Target Camera/Alert) and `sub_C2634(actor, -1)`
/// (not a quest target slot). Requires `em241_00.arc` preloaded via EXT slot 1.
pub fn spawn_dynamic_egyurasu(species_raw: u16, area: u32, pos: [f32; 3]) -> u32 {
    unsafe {
        let base = forge::mem::text_addr();
        let s_enemy = *((base + 0x1851FE0) as *const u32);
        if s_enemy == 0 {
            return 0;
        }
        // Check available sEnemy slots (max 10: a1[7..17]). Keep at least 1 slot margin if full.
        let count = *((s_enemy + 68) as *const u32);
        if count >= 10 {
            return 0;
        }
        // Exact 32-byte BossSet spawn descriptor matching GU 1.4 `sub_6FB14`:
        // +0: flags0, +1: area (`u8`), +2: fixed_scale (`1`), +3..8: flags, +8..20: pos, +20..32: rot.
        #[repr(C)]
        struct SpawnDesc {
            flags0: u8,
            area: u8,
            fixed_scale: u8,
            flags3_7: [u8; 5],
            pos: [f32; 3],
            rot: [f32; 3],
        }
        let desc = SpawnDesc {
            flags0: 0,
            area: area as u8,
            fixed_scale: 1,
            flags3_7: [0; 5],
            pos,
            rot: [0.0, 0.0, 0.0],
        };
        let spawn_fn: unsafe extern "C" fn(u32, u32, *const SpawnDesc, u32, u32) -> u32 =
            core::mem::transmute(base + 0x5D628);
        let actor = spawn_fn(s_enemy, u32::from(species_raw), &desc, 0xFFFF, 0);
        if actor != 0 {
            // Mirror GU 1.4 `sub_68208` (`0x68208`) quest-boss initialization:
            // - +29728 is local ownership. +29734 selects the short ADB3C path.
            //   The SDK dispatches the behavior after either native return.
            // - `status + 421 = 5`, `status + 432 = 1.0`, `status + 924..926 = 18` (valid DTB/DTT stat ranks).
            *((actor + 96) as *mut [f32; 3]) = [1.0, 1.0, 1.0];
            *((actor + 108) as *mut u32) = 0;
            *((actor + 29728) as *mut u8) = 1;
            *((actor + 29734) as *mut u8) = 1;
            // GU 5D628 allocates the first free roster slot (sparse),
            // which need not equal +68. Use 6FB14's actual set ID.
            let st = *((actor + 5160) as *const u32);
            if st != 0 {
                *((actor+46882) as *mut u16)=*((st+438) as *const u16);
                *((st + 421) as *mut u8) = 5;
                *((st + 432) as *mut f32) = 1.0;
                *((st + 924) as *mut u8) = 18;
                *((st + 925) as *mut u8) = 18;
                *((st + 926) as *mut u8) = 18;
                *((st + 1452) as *mut u8) = 1;
            }
            set_non_target_boss(actor);
            set_airborne_terrain_skip(actor, true);
            // Detach from quest boss target slots (`sub_C2634(actor, -1)`).
            let bind_target: unsafe extern "C" fn(u32, i32) =
                core::mem::transmute(base + 0xC2634);
            bind_target(actor, -1);
            let _ = crate::coop::register_egyurasu(actor);
        }
        actor
    }
}

/// Tail-cut gate (`sub_8107BB74`): HP <= 30% (`EMD[0].floats[2]`), grounded, not guarded.
unsafe extern "C" fn cut_allowed(actor: u32, part: u32) -> u32 {
    // Part 7 = Tail in Guanzorumu EMD body parts.
    if part != u32::from(crate::port::TAIL_PART) {
        return 1;
    }
    let Some(ctx) = (unsafe { MonsterContext::from_raw(actor) }) else {
        return 0;
    };
    let (hp, max) = ctx.health();
    if hp == 0 || hp > (max as f32 * 0.30) as u32 || ctx.tail_detached() {
        return 0;
    }
    state(&ctx, |s| {
        let c = &s.controller;
        u32::from(!c.flight.airborne && c.falling_reaction.is_none() && !c.guards_reaction() && c.clip != 112)
    })
}

/// GU 1.4 `ADB3C` -> slot 168 (`AE1FC`) root-motion / wall-push discontinuity guard.
/// Exact equivalent of `em107-disufiroa/src/native.rs::after_terrain`.
pub unsafe extern "C" fn after_terrain(actor: u32) {
    let Some(ctx) = (unsafe { MonsterContext::from_raw(actor) }) else {
        return;
    };
    if !ctx.locally_owned() || ctx.character().area() != 1 {
        return;
    }
    let st = status(&ctx);
    unsafe {
        let terrain = *((actor + 30280) as *const u8) == 0
            && *((st + 2328) as *const u8) == 0
            && *((st + 425) as *const u8) & 4 == 0;
        let from = *(st as *const [f32; 3]);
        let step = *((st + 800) as *const [f32; 3]);
        let dst = (actor + 4976) as *mut [f32; 3];
        let mut out = dst.read();
        let walls = state(&ctx, |s| s.controller.uses_arena_walls(out[1]));
        if walls {
            out = crate::stage439::resolve_boss_step(from, out);
            dst.write(out);
        }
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
            let mut speed = data::ROOT_SPEED.get(c.clip as usize).copied().unwrap_or(0);
            if c.outgoing.is_some() && (c.native_left > 0.0 || motion.blend > 0.0) {
                speed = speed.max(
                    data::ROOT_SPEED
                        .get(c.outgoing_clip as usize)
                        .copied()
                        .unwrap_or(0),
                );
            }
            let [sx, _, sz] = ctx.character().scale();
            let dt = ctx.character().scene_frames().max(scene_frames());
            let limit = f32::from(speed) * sx.max(sz) * c.motion_rate.max(1.0) * dt;
            let x = out[0] - start[0];
            let z = out[2] - start[2];
            let distance2 = x * x + z * z;
            (distance2 > limit * limit).then_some((start, distance2, limit))
        });
        if !pushed && anchor.is_none() {
            return;
        }
        let collision: unsafe extern "C" fn(u32) -> u32 =
            core::mem::transmute(forge::mem::text_addr() + 0x712A4);
        let row = collision(actor);
        if row == 0 {
            return;
        }
        let mode = *((st + 442) as *const u8);
        let mut radius = *((row + 48) as *const f32) * *((st + 2324) as *const f32);
        let scale = *((st + 432) as *const f32);
        if mode != 1
            || *((st + 426) as *const u8) & 2 == 0
            || !(0.6..=1.95).contains(&scale)
        {
            radius *= scale;
        }
        if !(radius > 0.0) {
            return;
        }
        let jump = anchor.filter(|&(_, distance2, limit)| {
            let reach = limit + 2.0 * radius;
            distance2 > reach * reach
        });
        if jump.is_none() && !(pushed && push2 > 4.0 * radius * radius) {
            return;
        }
        let start = jump.map_or(from, |(pos, _, _)| pos);
        let mut accepted = [start[0], out[1], start[2]];
        if terrain && mode == 0 {
            accepted[1] = ctx.character().floor_at(start).unwrap_or(start[1]);
        }
        // Discontinuity recovery must not reinstate a pre-landing or outside anchor.
        if walls {
            accepted = crate::stage439::resolve_boss_step(out, accepted);
        }
        dst.write(accepted);
    }
}

/// Clone `CommonLarge`'s private actor vtable to install `cut_allowed` (slot 140) and
/// `after_terrain` (slot 168). Touches zero executable memory or shared class tables.
pub fn install_vtable(ctx: &MonsterContext<'_>) {
    static METHODS: Shared<usize> = Shared::new(0);
    const SLOTS: usize = 286;
    let actor = ctx.actor_address() as *mut *const u32;
    unsafe {
        let table = actor.read();
        let base = forge::mem::text_addr();
        if table.is_null() || table.add(140).read() != base + 0x6BF54 {
            return;
        }
        let methods = METHODS.with(|cached| {
            if *cached == 0 {
                let mut copy = core::slice::from_raw_parts(table.sub(3), SLOTS + 3).to_vec();
                copy[3 + 140] = cut_allowed as *const () as u32;
                if copy[3 + 168] == base + 0x6C01C {
                    copy[3 + 168] = after_terrain as *const () as u32;
                }
                *cached = copy.leak().as_ptr().add(3) as usize;
            }
            *cached
        });
        actor.write(methods as *const u32);
    }
}

fn quest_camera() -> u32 {
    unsafe {
        let base = forge::mem::text_addr();
        let manager = *((base + 0x184D750) as *const u32);
        if manager == 0 {
            return 0;
        }
        let cam = *((manager + 84) as *const u32);
        if cam != 0 && *(cam as *const u32) == base + 0x1730D0C {
            cam
        } else {
            0
        }
    }
}

/// Exact `em107-disufiroa` camera shake feedback (`sub_81677B1C` -> GU `camera_vertical`).
pub fn camera_feedback(
    ctx: &MonsterContext<'_>,
    clip: u16,
    from: f32,
    to: f32,
    wrap: bool,
    rate: f32,
) {
    let Some(&(_, frames, peak, range)) = data::shakes(clip)
        .iter()
        .rev()
        .find(|&&(point, ..)| crate::cross(clip, from, to, wrap, crate::marker(point, rate)))
    else {
        return;
    };
    if clip==167 {return;} // 166 already owns this continuous roar
    trigger_camera_shake(ctx.simulation_position(),frames,peak,range);
}

/// Dynamic world-space camera shake (`sub_81677BBA`) for fireball / cannon / black-energy-pool / slam detonations.
pub fn trigger_camera_shake(origin: [f32; 3], frames: u16, peak: u16, range: u16) {
    unsafe {
        let Some(hunter) = mhgu_sdk::hunter::local() else {
            return;
        };
        let camera = quest_camera();
        if camera == 0 {
            return;
        }
        let [x, y, z] = ((camera + 64) as *const [f32; 3]).read();
        // 1CE9C accepts the next ground impulse over a priority-zero one.
        // Retain player hit priority and the local damage/evade exclusion.
        if *((camera+432) as *const u8)!=0 && *((camera+436) as *const u32)!=0 {return;}
        let Some(local)=mhgu_sdk::hunter::Hunter::local() else {return;};
        let player=local.actor_address();
        if (*((player+10058) as *const u8)&1)!=0 || local.evade_invulnerability_remaining()>0.0 {return;}
        let [a, b, c] = origin;
        let flat = Bearing::between_xz((x, z), (a, c)).distance;
        let d = Bearing::between_xz((0.0, y), (flat, b)).distance;
        if d < range as f32 {
            camera_vertical(hunter, frames as f32, |eye_distance| {
                // Preserve the native falloff. Otherwise the SDK divides by
                // the hunter-camera gain, picking a strong preset on long views.
                peak as f32 * (1.0 - d / range as f32) * (1.0-eye_distance/2600.).max(0.)
            });
        }
    }
}
