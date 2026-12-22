//! The common GU actor still owns durability, attack type filtering,
//! accepted break stages, ailments, the tail child and the carve handles.
use super::*;
use mhgu_sdk::{geometry::Bearing, monster::hit::HunterHit};

// 81746C66 and 81747DD4. The two grounded paths use disjoint GU HDE
// classes in this species. Leave GU's guard / armor overrides intact.
pub(super) extern "C" fn hunter_hit(_: &MonsterContext<'_>, hit: &mut HunterHit<'_>) {
    if hit.is_hunter_airborne()
        && hit.reaction() == hit.hit_reaction()
        && matches!((hit.hit_reaction(), hit.hit_power()), (49, 40) | (0, 0))
    {
        hit.set_reaction(2);
    }
}

// GU 989F4 calls slot 140 with (actor,part) only when the current DTT
// channel would be exhausted. Returning zero takes 98A48, leaving one
// durability point. This is distinct from the ordinary stagger counter.
unsafe extern "C" fn cut_allowed(actor: u32, part: u32) -> u32 {
    if part != u32::from(TAIL_PART) {
        return 1;
    }
    let Some(ctx) = (unsafe { MonsterContext::from_raw(actor) }) else {
        return 0;
    };
    let (hp, max) = ctx.health();
    if hp == 0 || hp > (max as f32 * 0.3) as u32 || ctx.tail_detached() {
        return 0;
    }
    state(&ctx, |s| {
        let c = &s.controller;
        u32::from(
            !c.flight.airborne
                && !c.guards_reaction()
                && c.falling_reaction.is_none()
                && c.clip != 112,
        )
    })
}

// SDK spawn.rs for CommonLarge preserves two ABI words and a private
// descriptor at [-3] for getDTI and the EMC callback. Clone these too.
// No edits to executable memory, shared class tables or retail actors.
pub(super) fn install(ctx: &MonsterContext<'_>) {
    static METHODS: Shared<usize> = Shared::new(0);
    const SLOTS: usize = 286;
    let actor = ctx.actor_address() as *mut *const u32;
    unsafe {
        let table = actor.read();
        let base = forge::mem::text_addr();
        if table.is_null() || table.add(140).read() != base + 0x6bf54 {
            return;
        }
        let methods = METHODS.with(|cached| {
            if *cached == 0 {
                let mut copy = core::slice::from_raw_parts(table.sub(3), SLOTS + 3).to_vec();
                copy[3 + 140] = cut_allowed as *const () as u32;
                // Private CommonLarge slot 168 is BX LR. Other implementations
                // retain their original slot, including native actor subclasses.
                if copy[3 + 168] == base + 0x6c01c {
                    copy[3 + 168] = native::after_terrain as *const () as u32;
                }
                *cached = copy.leak().as_ptr().add(3) as usize;
            }
            *cached
        });
        actor.write(methods as *const u32);
    }
}

fn release(ctx: &mut MonsterContext<'_>) -> bool {
    if !ctx.locally_owned()
        || ctx.tail_detached()
        || !ctx.part_break_stage(TAIL_PART).is_some_and(|n| n > 0)
    {
        return false;
    }
    let Some(m) = ctx.character().joint_transform(TAIL_JOINT.into()) else {
        return false;
    };
    // 81F92226 and em108's native option child. GU projects the landing.
    let yaw = Bearing::between_xz((0., 0.), (-m[10], m[8]))
        .yaw
        .offset(0x4000);
    let [dx, _, dz] = TAIL_CARVE_OFFSET.map(f32::from);
    let [sx, _, sz] = ctx.character().scale();
    let p = mhgu_sdk::geometry::world_offset([m[12], m[13], m[14]], yaw, [sx * dx, 0., sz * dz]);
    ctx.detach_tail(TAIL_JOINT, p)
}

impl Controller {
    pub(super) fn writes_guard(&self) -> bool {
        data::GUARDED.contains(&self.request) || matches!(self.request, 66 | 68) || self.clip == 112
    }
    pub(super) fn refresh_guard(&mut self, ctx: &MonsterContext<'_>, dt: f32, previous: bool) {
        // 816B462C decrements once per source update. 819F9102,
        // 80E8, 8574 and the attack handlers refresh +2731 to two.
        if previous || self.writes_guard() {
            self.guard_frames = 4.;
        } else {
            self.guard_frames = (self.guard_frames - dt).max(0.);
        }
        if !ctx.locally_owned() {
            return;
        }
        // GU clamps after both ordinary and delayed damage, before
        // dispatching the death event (status+896, GU 97DDC).
        // Save the existing quest floor, and keep the integer floor at 1.
        let (hp, max) = ctx.health();
        let floor = (status(ctx) + 896) as *mut f32;
        unsafe {
            if self.guard_frames > 0. && hp > 0 && max > 1 {
                if self.saved_floor.is_none() && floor.read() == 0. {
                    let applied = 1.5 / max as f32;
                    self.saved_floor = Some(applied);
                    floor.write(applied);
                }
            } else if let Some(applied) = self.saved_floor.take()
                && floor.read() == applied
            {
                floor.write(0.);
            }
        }
    }
    pub(super) fn react(&mut self, ctx: &mut MonsterContext<'_>, slot: u8) {
        let airborne = self.flight.airborne;
        let descent = self.flight.speed.min(-50.);
        self.flight = Default::default();
        self.control_duration = ctx.ailment_frames();
        self.falling_reaction = None;
        let part = ctx.break_reaction_part();
        let count = state(ctx, |s| s.parts[part as usize]).max(ctx.part_break_state(part));
        let cut = matches!(slot, 114..=117) && part == TAIL_PART && release(ctx);
        // The GU actor has already accepted group 10. A rejected request
        // cannot activate the sever mesh or consume the normal script.
        if cut
            || (!ctx.locally_owned()
                && matches!(slot, 114..=117)
                && part == TAIL_PART
                && ctx.tail_detached())
        {
            self.run(ctx, &[112]);
            return;
        }
        if slot == 30 && self.clip == 110 {
            self.seq = &[];
            self.restart_loop(ctx);
            return;
        }
        let seq: &'static [u16] = match slot {
            29 | 30 => &[110],
            69 => &[106, 109],
            31 => &[108, 109],
            32 => &[111, 105, 106, 109],
            _ if airborne => {
                // All reachable flight starts write +1040=2. Event 12
                // distinguishes 4:8 (head) from 4:4 (other part).
                // Both have a single 105 cycle, at 96D4 and 97B8.
                self.falling_reaction = Some(if part == 0 { 8 } else { 4 });
                self.flight.speed = descent;
                &[103, 104, 105, 106]
            }
            _ => match part {
                0 => &[111, 105, 106],
                2..=5 if count >= 2 => &[101],
                _ => &[100],
            },
        };
        self.run(ctx, seq)
    }
    pub(super) fn reaction_step(
        &mut self,
        ctx: &mut MonsterContext<'_>,
        slot: u8,
        from: f32,
        to: f32,
        dt: f32,
        done: bool,
    ) {
        let c = self.clip;
        if c == 112 {
            // 819F98EE decrements 0x3E0 once per two motion samples.
            let turn = |t: f32| ((t.clamp(76., 142.) - 76.) * 496.) as i32;
            ctx.set_yaw(Angle::from_units(ctx.yaw()).offset(turn(from) - turn(to)));
        }
        if c == 103 {
            let mut p = ctx.simulation_position();
            let ground = ctx
                .character()
                .floor_at(p)
                .unwrap_or_else(|| ctx.ground_height());
            // 819F965A / 973E set acceleration -10. 81698346
            // adds velocity before acceleration once per source tick.
            let v = self.flight.speed;
            let displacement = |t: f32| {
                let n = t as u32 as f32;
                v * t - 10. * (n * (n - 1.) * 0.5 + n * (t - n))
            };
            let prev = self.flight.descent_ticks;
            self.flight.descent_ticks += dt * 0.5;
            p[1] =
                (p[1] + displacement(self.flight.descent_ticks) - displacement(prev)).max(ground);
            ctx.set_simulation_position(p);
            if p[1] > ground {
                if done {
                    self.restart_loop(ctx)
                }
                return;
            }
        }
        let change = |ctx: &mut MonsterContext<'_>, next| {
            ctx.request_action(ActionId::new(10, next), monster::TransitionMode::Interrupt)
        };
        match (slot, c) {
            (29, 110) if done => {
                if ctx.locally_owned() {
                    ctx.set_ailment_frames(self.control_duration);
                    change(ctx, 30);
                }
                return;
            }
            (30, 110) => {
                if ctx.locally_owned() && ctx.ailment_frames() <= 0. {
                    change(ctx, 69);
                } else if done {
                    self.restart_loop(ctx);
                }
                return;
            }
            (32, 111) if done => {
                if ctx.locally_owned() {
                    ctx.set_ailment_frames(self.control_duration)
                }
            }
            (31, 108) | (32, 105) => {
                if ctx.ailment_frames() > 0. {
                    if done {
                        self.restart_loop(ctx)
                    }
                    return;
                }
                if ctx.locally_owned() {
                    ctx.finish_timed_ailment()
                }
            }
            _ if !done && c != 103 => return,
            _ => {}
        }
        if let Some((&next, rest)) = self.seq.split_first() {
            self.seq = rest;
            // 4:3 starts 105 at 24 (819F97D0). 4:12 and
            // the airborne knockdowns start that same clip at 0.
            let first = if c == 111 && next == 105 && slot != 32 {
                24
            } else {
                0
            };
            self.begin(ctx, next, first);
        } else {
            self.falling_reaction = None;
            ctx.schedule_emc()
        }
    }
}
