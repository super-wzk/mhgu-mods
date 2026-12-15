use super::*;
use mhgu_sdk::{combat::collision::scene_frames, monster::world::WorldAttack, particle};

pub fn decision(c: &Ctx) -> Option<(u32, u32)> {
    if c.emc_table() != 0 || c.current_action() != ActionId::new(7, 2) {
        return None;
    }
    let a = c.actor_address();
    let start = ptr(ptr(ptr(a, 0x72f4), 0), 4 * u32::from(c.emc_state()));
    if start == 0 {
        return None;
    }
    let pc = ptr(a, 0x72f8);
    let &(_, off, end) = data::REQUESTS
        .iter()
        .find(|&&(entry, offset, _)| entry == c.emc_state() && start + offset == pc)?;
    (read::<[u8; 5]>(start, off - 3) == [0, 7, 2, 12, 0]
        && read::<[u8; 2]>(start, end - 2) == [12, 255])
    .then_some((pc, start + end))
}
// The private request runs before GU refreshes the selector's distance.
// Resolve both heading and band from the same active hunter.
pub fn target(c: &Ctx) -> Option<(Angle, f32)> {
    let slot = c.primary_hunter()?;
    let [tx, _, tz] = c.hunters_in_area()[slot as usize]?;
    let [x, _, z] = c.simulation_position();
    if (tx, tz) == (x, z) {
        return Some((Angle::from_units(c.yaw()), 0.));
    }
    let b = mhgu_sdk::geometry::Bearing::between_xz((x, z), (tx, tz));
    b.distance.is_finite().then_some((b.yaw, b.distance))
}
pub fn choose(c: &Ctx, mode: u8, trace: bool) -> Option<(u8, u8, u16, f32)> {
    let (face, d) = target(c)?;
    let arm = match mode {
        0 => 0,
        3 => 1,
        _ => return None,
    };
    let band = [450., 1000., 2700., 5000.]
        .iter()
        .filter(|&&x| d >= x)
        .count();
    let roll = (unsafe { particle::random_u32() } & 31) as usize;
    let mac = data::WEIGHTS[arm * 5 + band][roll];
    let code = match mac {
        1 => 17,
        2 => 46,
        // Frontier 0:20 (81C48D02). 3:1 is one HC side swipe.
        10 => {
            if read::<u8>(ptr(c.actor_address(), 0x1428), 0x1bb) != 0 {
                56
            } else {
                32
            }
        }
        26 => 10,
        27 => 80,
        28 => 82,
        29 => 36,
        30 => 25,
        31 => 41,
        32 => 59,
        35 => 21,
        33 => {
            if unsafe { particle::random_u32() } & 0xffff < 0x8000 {
                55
            } else {
                56
            }
        }
        34 => 42,
        36 => 83,
        37 => 84,
        38 => 85,
        _ => 0,
    };
    if trace {
        forge::log::prelude::info!(
            "HC3 state={} mode={} band={} draw={} macro={} clip={}",
            c.emc_state(),
            mode,
            band + 1,
            roll,
            mac,
            code
        );
    }
    (code != 0).then_some((mac, code, face.units(), d))
}
// 81C492D8 initializes +2680 to one. 81C4877E redirects 1:2 to
// combat 1:3. Choose ONE of the three pivots (81C3B576..B63E).
pub fn chain(c: &Ctx, mac: u8, code: u8, face: u16) -> (u8, Vec<u8>) {
    let mut q = Vec::new();
    // 81C2F3FE skips 0:23 while engaged, including after breath 46.
    match code {
        // 17's first 61 samples already contain 550 units of lift.
        // GU mode 3 supplies it independently (BF828). Use its matching
        // local track until the native 107 -> 10F handoff.
        17 => {
            q.push(17);
            return (LAND_AIR, q);
        }
        21 => q.extend([24, 23, 22]),
        25 => q.extend([81, 27]),
        36 => q.extend([30, 2]),
        59 => q.push(60),
        41 => q.push(33),
        55 | 56 if mac == 33 => q.push(code),
        85 => q.push(86),
        _ => {}
    }
    if matches!(mac, 2 | 29..=31 | 34..=37) {
        q.push(code);
        let turn = match face.wrapping_sub(c.yaw()) {
            0..=0x2aab | 0xd555..=0xffff => 7,
            0x2aac..=0x7fff => 8,
            _ => 9,
        };
        return (turn, q);
    }
    (code, q)
}
// 81C35406 -> 8168D3AA. The selector sees the new bearing only after
// takeoff. Store in playback order, including the full airborne 17.
const AIR: [&[u8]; 4] = [
    &[54, 49, 50, 40, 17],         // front, 3:55
    &[20, 52, 52, 17],             // 3:49 -> 3:52
    &[18, 49, 51, 51, 51, 45, 17], // 3:51 -> 3:54
    &[19, 57, 58, 53, 17],         // 3:50 -> 3:53
];
pub fn air_ready(a: u32) -> bool {
    AIR.iter()
        .flat_map(|route| route.iter())
        .all(|&k| ptr(clip(a, k), 0x34) != 0)
}
impl Action {
    pub fn branch_air(&mut self, c: &Ctx) {
        let Some((heading, _)) = target(c) else {
            self.queue.push(17);
            return;
        };
        let bearing = heading.units().wrapping_sub(c.yaw()).wrapping_add(0x4000);
        let side = match bearing {
            0x1000..=0x7000 => 0,
            0x7001..=0xa000 => 3,
            0xa001..=0xdfff => 2,
            _ => 1,
        };
        self.queue.extend(AIR[side].iter().rev().copied());
    }
    fn spin(&mut self, c: &mut Ctx, delta: f32) {
        let angle = delta + self.turn_rest;
        let step = angle as i32;
        self.turn_rest = angle - step as f32;
        if step != 0 {
            c.set_yaw(Angle::from_units(c.yaw().wrapping_add(step as u16)))
        }
    }
    pub fn cancel(&mut self, c: &mut Ctx) {
        self.cast.stop(c);
        self.root_hit = None;
        for id in self.hits.drain(..) {
            c.cancel_world_attack(id)
        }
    }
    fn hit(&mut self, c: &mut Ctx, sub: u8, elapsed: f32) {
        let Some(&(_, full, cut)) = data::HITS.iter().find(|&&(s, _, _)| s == sub) else {
            return;
        };
        let row = if c.tail_detached() { cut } else { full };
        let handle = if matches!(sub, 8 | 29 | 31 | 32 | 38 | 41) {
            let position = if sub == 41 {
                let Some(mut p) = c.character().joint_position(0) else {
                    return;
                };
                // 81C43028..3048 fixes the burst above source joint 2.
                p[1] += 800.;
                if self.trace {
                    forge::log::prelude::info!(
                        "HC83 burst height={} radius={}",
                        (p[1] - c.ground_height()) as i32,
                        (1600. * c.character().scale()[0]) as i32
                    );
                }
                p
            } else {
                c.character().position()
            };
            c.spawn_world_attack(&WorldAttack {
                row,
                yaw: c.yaw(),
                position,
                scale: c.character().scale()[0],
                delay: 0.,
                elapsed,
                damage_flags: 0,
            })
        } else {
            c.spawn_attached_attack_with_handle(row, elapsed)
        };
        if self.trace {
            forge::log::prelude::info!(
                "HC clip={} contact={} row={} live={}",
                self.code,
                sub,
                row,
                handle.is_some() as u8
            );
        }
        if let Some(id) = handle {
            if matches!(sub, 8 | 29 | 31) {
                self.root_hit = Some(id);
            }
            self.hits.push(id)
        }
    }
    fn track(&mut self, c: &mut Ctx, span: f32, rate: f32) {
        if span > 0.
            && let Some((to, _)) = target(c)
        {
            let amount = self.turn_rest + span * rate;
            let step = amount as u16;
            self.turn_rest = amount - step as f32;
            c.set_yaw(Angle::from_units(c.yaw()).step_toward(to, step));
        }
    }
    pub fn extra(&mut self, c: &mut Ctx, prev: f32, t: f32, objects: &mut Objects) {
        let cross = |x: f32| prev < x && x <= t;
        // tick only calls us for t > prev. Convert the fraction after a
        // marker back to GU frames, including the native rage rate.
        let late = |x: f32| scene_frames() * ((t - x) / (t - prev));
        match self.code {
            7..=9 => {
                // 81C3BBA8: the whole signed arc over samples 16..54.
                // Integrate cumulative sample positions as in Lunastra.
                let arc =
                    |x: f32| (((x - 16.).clamp(0., 38.) / 38.) * f32::from(self.pivot)) as u16;
                let step = arc(t) - arc(prev);
                if step != 0 {
                    c.set_yaw(
                        Angle::from_units(c.yaw()).step_toward(Angle::from_units(self.face), step),
                    );
                }
            }
            LAND_AIR if cross(8.) => fx::ground(c, 10.),
            17 => {
                if self.airborne && cross(8.) {
                    fx::ground(c, 10.)
                }
                if self.airborne && cross(62.) {
                    self.altitude(c.actor_address(), ptr(c.actor_address(), 0x1428), false)
                }
                if cross(66.) {
                    fx::ground(c, 12.)
                }
            }
            2 => {
                // 3:46, 81C418CA and 81C47B4A share the same 62:90 producer.
                for (at, x, z) in [
                    (102., 800., 200.),
                    (122., -800., 200.),
                    (142., 0., -600.),
                    (182., -100., -400.),
                ] {
                    if cross(at) {
                        let created = objects.wind.mark(c, c.world_offset([x, 0., z]));
                        if self.trace {
                            forge::log::prelude::info!(
                                "HC walk sample={} mark={} target={}",
                                at as u32,
                                created as u8,
                                target(c).is_some() as u8
                            );
                        }
                    }
                }
            }
            21..=23 => {
                self.track(c, t - prev, 128.);
                if self.code == 21 {
                    if cross(12.) {
                        self.hit(c, 8, late(12.))
                    }
                    if cross(18.) {
                        fx::ground(c, 8.)
                    }
                }
                if let Some(id) = self.root_hit {
                    c.sustain_world_attack(id, c.character().position());
                }
            }
            10 if cross(46.) => fx::ground(c, 1.5),
            18 => {
                self.track(c, t.min(54.) - prev.max(6.), 512.);
                if cross(8.) {
                    fx::ground(c, 1.)
                }
            }
            19 | 20 => {
                self.track(c, t.min(88.) - prev, 256.);
                if cross(4.) {
                    fx::ground(c, if self.code == 20 { 10. } else { 1. })
                }
            }
            27 => self.track(c, t - prev, 512.),
            32 => {
                // 81C2F958 stores the entry heading once, then turns up to
                // 0x200 per source tick until sample 60.
                let delta = (t.min(60.) - prev.min(60.)) * 256.;
                if delta > 0. {
                    let amount = delta + self.turn_rest;
                    self.turn_rest = amount - (amount as u16) as f32;
                    c.set_yaw(
                        Angle::from_units(c.yaw())
                            .step_toward(Angle::from_units(self.face), amount as u16),
                    );
                }
                if cross(62.) {
                    self.hit(c, 28, late(62.))
                }
                if cross(72.) {
                    self.cast.start(c, 89)
                }
                if t >= 72. {
                    self.cast.advance(
                        c,
                        if cross(72.) {
                            late(72.) / FRAMES_PER_TICK
                        } else {
                            object_ticks()
                        },
                    )
                }
                if cross(182.) {
                    fx::ground(c, 7.)
                }
            }
            45 if cross(32.) => self.hit(c, 6, late(32.)),
            49 if cross(2.) => fx::ground(c, 1.),
            50 => {
                self.track(c, t - prev, 256.);
                if cross(24.) {
                    self.cast.start(c, 88)
                }
                if t >= 24. {
                    self.cast.advance(
                        c,
                        if cross(24.) {
                            late(24.) / FRAMES_PER_TICK
                        } else {
                            object_ticks()
                        },
                    )
                }
            }
            51 => {
                // The second and third cycles turn in opposite directions.
                let pass = match self.queue.as_slice() {
                    [17, 45, 51, 51] => 0,
                    [17, 45, 51] => 1,
                    _ => 2,
                };
                let rate = [0., 182., -364.][pass];
                let until = if pass == 2 { 46. } else { t };
                self.spin(c, (t.min(until) - prev).max(0.) * rate);
                if cross(20.) {
                    let pitch = [0x2000, 0x18e4, 0xe39][pass];
                    fx::mouth(c, 2, pitch, 0);
                    objects.launch(c, self.trace, pitch, 0)
                }
            }
            52 => {
                self.track(c, t.min(38.) - prev.max(8.), 256.);
                if cross(2.) {
                    fx::ground(c, 10.)
                }
                if cross(52.) {
                    objects.downburst(c, self.trace)
                }
            }
            53 => {
                if cross(50.) {
                    self.hit(c, if c.tail_detached() { 2 } else { 36 }, late(50.))
                }
                if cross(56.) {
                    fx::ground(c, 8.)
                }
            }
            54 => {
                if cross(2.) {
                    fx::ground(c, 1.)
                }
                if cross(42.) {
                    self.hit(c, 18, late(42.))
                }
                if cross(64.) {
                    fx::ground(c, 10.)
                }
            }
            57 | 58 => {
                let span = (t.min(80.) - prev.max(50.)).max(0.);
                let first = self.code == 57;
                self.spin(c, span * if first { 546. } else { -546. });
                if cross(6.) {
                    fx::ground(c, 10.)
                }
                if cross(50.) {
                    self.hit(c, 35, late(50.))
                }
                if cross(52.) {
                    self.hit(c, if first { 20 } else { 23 }, late(52.))
                }
                if cross(82.) {
                    self.hit(c, if first { 21 } else { 24 }, late(82.))
                }
            }
            59 => objects.wind.cast(c, prev, t),
            60 if cross(100.) => objects.wind.trigger(c, late(100.)),
            81 => {
                self.track(c, t.min(168.) - prev.max(110.), 64.);
                for at in [2., 50., 236., 252., 296.] {
                    if cross(at) {
                        fx::ground(c, if at == 296. { 12. } else { 10. })
                    }
                }
                for at in [104., 114., 114., 124., 134., 144., 154.] {
                    if cross(at) {
                        fx::rush(c)
                    }
                }
                if cross(128.) {
                    self.hit(c, 31, late(128.))
                }
                if let Some(id) = self.root_hit {
                    if t >= 188. {
                        self.cancel(c)
                    } else {
                        c.sustain_world_attack(id, c.character().position())
                    }
                }
                let q = c.simulation_position();
                // 62:150. Spawn on the path, never on a hunter or on a
                // moving joint. Reaction 88 has no SDK conversion yet.
                for stamp in (128..=188).step_by(4) {
                    let at = stamp as f32;
                    if cross(at) {
                        let f = (at - prev) / (t - prev);
                        let p =
                            core::array::from_fn(|i| self.origin[i] + (q[i] - self.origin[i]) * f);
                        fx::residue(c, p);
                    }
                }
                self.origin = q;
            }
            41 => {
                if cross(18.) {
                    self.hit(c, 29, late(18.))
                }
                if let Some(id) = self.root_hit {
                    c.sustain_world_attack(id, c.character().position());
                }
            }
            33 => {
                if cross(16.) {
                    fx::ground(c, 10.)
                }
            }
            42 => {
                if cross(40.) {
                    objects.wind.fan(c)
                }
                if cross(32.) {
                    self.hit(c, 37, late(32.))
                }
            }
            55 | 56 => {
                let span = (t.min(60.) - prev.max(40.)).max(0.);
                let amount =
                    self.turn_rest + span * if self.macro_id == 10 { 1228.5 } else { 819. };
                let step = amount as u16;
                self.turn_rest = amount - step as f32;
                if step > 0 {
                    c.set_yaw(Angle::from_units(if self.code == 55 {
                        c.yaw().wrapping_add(step)
                    } else {
                        c.yaw().wrapping_sub(step)
                    }));
                }
                if cross(60.) {
                    objects.wind.fan(c)
                }
                if cross(42.) {
                    self.hit(c, if self.code == 55 { 33 } else { 34 }, late(42.))
                }
                if cross(54.) {
                    self.hit(c, if self.code == 55 { 13 } else { 15 }, late(54.))
                }
            }
            46 | 82 => {
                let reverse = self.code == 82;
                if !reverse && cross(60.) {
                    self.hit(c, 12, late(60.))
                }
                if reverse && cross(104.) {
                    fx::ground(c, 12.)
                }
                let wind = if reverse { 144. } else { 74. };
                if cross(wind) {
                    fx::mouth(
                        c,
                        2,
                        if reverse { 0x4fa } else { 0 },
                        if reverse { 0x9555 } else { 0 },
                    );
                    self.hit(c, 27, late(wind));
                    self.hit(c, 38, late(wind));
                }
                if reverse && cross(146.) {
                    // 124:2 is already live on the same muzzle from sample
                    // 144. Do not spawn an overlapping second generator.
                    fx::mouth(c, 1, 0x4fa, 0x9555);
                }
                if cross(wind + 4.) {
                    objects.launch(
                        c,
                        self.trace,
                        if reverse { 0x4fa } else { 0 },
                        if reverse { 0x9555 } else { 0 },
                    );
                }
            }
            80 => {
                if cross(10.) || cross(60.) {
                    fx::attack_fx(c, 8)
                }
                if cross(100.) {
                    c.set_motion_speed(clip_rate(self.code, t));
                    fx::attack_fx(c, 9)
                }
                if cross(106.) {
                    self.hit(c, 32, late(106.))
                }
            }
            83 => {
                if cross(54.) {
                    fx::ground(c, 3.)
                }
                if cross(110.) {
                    self.hit(c, 39, late(110.))
                }
                for (stamp, route) in [
                    (114., 10),
                    (114., 11),
                    (124., 11),
                    (134., 11),
                    (140., 11),
                    (144., 11),
                    (146., 12),
                ] {
                    if cross(stamp) {
                        fx::attack_fx(c, route)
                    }
                }
                if cross(146.) {
                    self.hit(c, 41, late(146.))
                }
                if cross(284.) {
                    fx::ground(c, 12.);
                    self.hit(c, 40, late(284.))
                }
            }
            85 => {
                // +164 changes once per pair of motion samples. Retain signed remainder.
                let span = |lo: f32, hi: f32| (t.min(hi) - prev.max(lo)).max(0.);
                let delta = self.turn_rest + span(22., 32.) * 1638. - span(40., 72.) * 1024.;
                let units = delta as i32;
                self.turn_rest = delta - units as f32;
                if units != 0 {
                    c.set_yaw(Angle::from_units(c.yaw().wrapping_add(units as u16)))
                }
                if cross(28.) {
                    fx::ground(c, 3.);
                    self.hit(c, 42, late(28.))
                }
            }
            86 => {
                if cross(56.) {
                    self.hit(c, 43, late(56.))
                }
                if cross(78.) {
                    fx::ground(c, 6.);
                    self.hit(c, 44, late(78.))
                }
                if cross(118.) {
                    fx::ground(c, 6.)
                }
            }
            _ => {}
        }
    }
    pub fn follow(&mut self, c: &mut Ctx, r: u32, next: u8) -> bool {
        let a = c.actor_address();
        let events = ptr(clip(a, next), 0x34);
        if events == 0 {
            return false;
        }
        if !matches!((self.code, next), (21, 22) | (22, 23) | (23, 23)) {
            self.cancel(c);
        }
        if self.code == 51 {
            // Stop only the firing pose. Launched projectiles live independently.
            fx::stop_action(a);
        }
        if self.code == 10 {
            self.altitude(a, r, true)
        }
        if next == 27 || next == 81 {
            self.altitude(a, r, next == 27)
        }
        // GU DF7094 / DFC5D8: remove hover and switch in one update.
        // GU 10F sample 0 corresponds to FZ 17 sample 62. Blending
        // local translations across the two origins would drop the body.
        let (start, blend) = if self.code == LAND_AIR && next == 17 {
            mode(a, 0);
            (LAND_GROUND_START, 0.)
        } else if next == 24
            && matches!(self.code, 21..=23)
            && self.last < (motion(self.code).1 - 1) as f32
        {
            // A distance stop (81C356C8) can cut the stride right after
            // 21 -> 22. Adapt FZ's explicit stop-24 blend (81C37252,
            // r2=6) to GU here only. Keep the attack cutoff and root
            // travel on the original clock, including an ordinary end.
            if self.trace {
                forge::log::prelude::info!("HC run stop {}@{} -> 24", self.code, self.last as u32);
            }
            (0, FRAMES_PER_TICK * (6. / 2. + 1.))
        } else if self.code == 59 && next == 60 {
            // 81C3513E: 10-sample transition, resume at sample 82.
            (82, 12.)
        } else {
            (0, clip_blend(Some(self.code), next))
        };
        c.play_clip_blended(motion(next).0, start, blend);
        if ptr(a, 0x1428) != r
            || c.current_action() != self.req
            || read::<u16>(a, 0x73e8) != self.serial
            || read::<u8>(r, 417) != PHASE
            || ptr(a, 0xf0) != self.model
            || ptr(a, 0xf0c) != self.bank
            || !channel(a, next)
            || ptr(a, 0x5b0) != events
            || !c.character().motion_sample().is_finite()
        {
            return false;
        }
        self.code = next;
        self.origin = c.simulation_position();
        self.turn_rest = 0.;
        self.last = start as f32;
        self.events = events;
        c.set_motion_speed(clip_rate(next, self.last));
        true
    }
}

#[derive(Default)]
pub struct Armor {
    wave: Option<f32>,
    level: u8,
    lock: Option<(Point, u16)>,
    scale: f32,
    engaged: bool,
    restore: bool,
}
impl Armor {
    pub fn discharge(&mut self, a: u32) {
        self.restore = true;
        if ptr(a, 0xcac0) != 0 {
            original(a, 0xdf46ec);
        }
    }
    fn blocked(c: &Ctx, r: u32) -> bool {
        let state = ptr(c.actor_address(), 0xcac0);
        let req = c.current_action();
        state == 0
            || read::<u8>(state, 0x24) != 0
            || read::<u8>(r, 0x5e08) & 0x17 != 0
            || c.emc_table() == 13
            || (req.group == 4 && matches!(req.slot, 18 | 19))
            || matches!(req.group, 10 | 11)
    }
    pub fn raise(&mut self, c: &Ctx, r: u32) {
        if !Self::blocked(c, r) && read::<u8>(r, 0x1bb) == 0 {
            let raise: unsafe extern "C" fn(u32, u32, u32) =
                unsafe { core::mem::transmute(base() + 0xdf248c) };
            unsafe { raise(c.actor_address(), 1, 20) };
            self.restore = false;
        }
    }
    pub fn update(&mut self, c: &Ctx, r: u32, owned: Option<u8>) {
        let a = c.actor_address();
        let state = ptr(a, 0xcac0);
        if state == 0 || !c.character().has_model() {
            return;
        }
        let dt = object_ticks();
        if dt <= 0. {
            return;
        }
        let combat = read::<u8>(r, 0x2c0) != 0;
        let broken = read::<u8>(state, 0x24) != 0;
        let req = c.current_action();
        let suppressed = Self::blocked(c, r);
        if !self.engaged && combat {
            self.restore = true;
        }
        self.engaged = combat;
        let level = read::<u8>(r, 0x1bb);
        // GU's own status controller handles level changes, poison and
        // breaks. Use its clear path and its one-step raise event, never
        // write a synthetic level or change the hunter's hit flags.
        if suppressed && matches!(level, 1..=3) {
            self.restore = !broken;
            original(a, 0xdf46ec);
        }
        if broken {
            self.restore = false;
        }
        if level != 0 && !suppressed && owned != Some(80) {
            self.restore = false;
        }
        if !suppressed
            && self.restore
            && combat
            && level == 0
            && owned != Some(80)
            && req.group != 11
            && c.emc_table() == 1
        {
            self.raise(c, r);
        }
        // GU renders sustained armor at DF36F0. Never stack another
        // permanent loop over it. Use 28:12 for an actual rise in strength.
        let level = read::<u8>(r, 0x1bb);
        let active = combat && !suppressed && matches!(level, 1..=3) && owned != Some(80);
        if !active {
            self.level = 0;
        }
        let Some(prev) = self.wave else {
            if active
                && (owned != Some(32) || c.character().motion_sample() >= 186.)
                && level > self.level
                && !matches!(c.emc_table(), 3 | 4 | 5)
                && read::<u16>(a, 0x4b4) != 5
                && fx::ready()
            {
                self.level = level;
                self.scale = c.character().scale()[0];
                self.lock = None;
                self.wave = Some(0.);
            } else if active && level < self.level {
                self.level = level
            }
            return;
        };
        let t = prev + dt;
        let cross = |x: f32| prev < x && x <= t;
        for stamp in 2..=7 {
            if cross(stamp as f32) && c.character().joint_position(0).is_some() {
                fx::armor(c, 0, c.character().position(), c.yaw(), self.scale)
            }
        }
        if cross(7.)
            && let Some(mut p) = c.character().joint_position(0)
        {
            let floor = c.ground_height();
            if owned.is_none()
                && read::<u8>(r, 442) == 0
                && matches!(c.current_action().group, 0 | 1 | 2 | 7)
                && floor.is_finite()
                && c.character().position()[1] - floor <= 1000.
            {
                p[1] = floor;
                self.lock = Some((p, c.yaw()));
            }
        }
        if let Some((p, yaw)) = self.lock {
            for stamp in [8., 11., 14.] {
                if cross(stamp) {
                    fx::armor(c, 1, p, yaw, self.scale)
                }
            }
            for (i, stamp) in [11., 13., 15., 17.].into_iter().enumerate() {
                if cross(stamp) {
                    fx::armor(
                        c,
                        2,
                        p,
                        yaw.wrapping_add((i as u16) * 16384),
                        self.scale * 0.75,
                    )
                }
            }
        }
        if t >= 38. {
            fx::stop_armor(a);
            self.wave = None;
        } else {
            self.wave = Some(t)
        }
    }
}
