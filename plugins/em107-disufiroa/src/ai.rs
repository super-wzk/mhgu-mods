use super::*;
const IDLE: u8 = 255;
const TURN: u8 = 254;
const APPROACH: u8 = 253;
const LAND: u8 = 252;
const RECOVER: u8 = 251;
const SEARCH: u8 = 250;
const ALERT: u8 = 249;
const COMBAT_IDLE: u8 = 248;

// Layer 2 of the 23602 scripts. 05 saves the byte after the command,
// including when the next request is identical. FF 02 returns to selection.
#[derive(Default)]
pub(super) struct Script {
    program: &'static [u8],
    pc: usize,
    roll: u8,
    relative: u16,
}
impl Script {
    fn next(&mut self) -> Option<u8> {
        loop {
            let bytes = self.program.get(self.pc..)?;
            let opcode = *bytes.first()?;
            let skip_to = |tag: u8| {
                bytes
                    .windows(2)
                    .position(|p| p == [opcode, tag])
                    .map(|n| n + 2)
            };
            self.pc += match (opcode, bytes[1]) {
                (5, group) => {
                    self.pc += 4;
                    return Some(match (group, bytes[2]) {
                        (1, 4) => APPROACH,
                        (1, 10) => TURN,
                        (3, id) => id,
                        _ => unreachable!(),
                    });
                }
                (0xff, 2) => {
                    self.program = &[];
                    self.pc = 0;
                    return None;
                }
                (0x14, 0) => {
                    let threshold = match bytes[2] {
                        20 => 3641,
                        90 => 16384,
                        _ => unreachable!(),
                    };
                    if (self.relative as i16).unsigned_abs() >= threshold {
                        3
                    } else {
                        skip_to(1).or_else(|| skip_to(2)).unwrap()
                    }
                }
                (0x78, 0) => {
                    if self.relative <= u16::from_le_bytes([bytes[2], bytes[3]]) {
                        4
                    } else {
                        skip_to(1).unwrap()
                    }
                }
                (0x14 | 0x78, 1) => skip_to(2).unwrap(),
                (0x14 | 0x78, 2) | (0x80, 0xff) => 2,
                // Macro 15 uses the original low five bits again.
                (0x80, 0) => {
                    if self.roll < bytes[5] {
                        6
                    } else {
                        skip_to(2).unwrap() + 1
                    }
                }
                (0x80, 2) => skip_to(0xff).unwrap(),
                _ => unreachable!(),
            }
        }
    }
}

#[derive(Default)]
pub(super) struct FlightControl {
    pub(super) airborne: bool,
    ground: f32,
    pub(super) speed: f32,
    passes: u8,
    remaining: f32,
    roll: u16,
    pub(super) descent_ticks: f32,
    spin: f32,
}
fn approach_z(clip: u16, t: f32) -> f32 {
    let track: &[f32] = if clip == 17 {
        &data::APPROACH_17
    } else {
        &data::APPROACH_18
    };
    let i = t as usize;
    let a = track[i];
    a + (track.get(i + 1).copied().unwrap_or(a) - a) * (t - i as f32)
}
impl Controller {
    pub(super) fn idle(&mut self, ctx: &mut MonsterContext<'_>) {
        self.turn = None;
        if self.flight.airborne {
            self.land(ctx);
            return;
        }
        // 819F73AC -> 81A0429C maps 0:1 to 0:3 in combat. The
        // immediate second dispatch starts clip 1, but 0:3 does not
        // reload the two-tick AI wait. 816A135C can select on the
        // next Frontier update (two GU frames), even during the blend.
        // 6:8 writes its own wait, unlike an ordinary combat recovery.
        if self.request != 68 && self.engaged && Target::position(ctx).is_some() {
            self.request = COMBAT_IDLE;
            self.delay = 2.;
        } else {
            self.request = IDLE;
            self.delay = 4.;
        }
        if self.clip != 1 {
            self.run(ctx, &[1]);
        }
    }
    fn recover(&mut self, ctx: &mut MonsterContext<'_>) {
        // 819F73AC compares actual action numbers. GU tracking supplies
        // the combat context for this port's disengaged recovery.
        if !self.flight.airborne
            && Target::current(ctx).is_none()
            && data::RECOVERY.contains(&(1000 + self.clip))
        {
            self.request = RECOVER;
            self.begin(ctx, 1, 146);
        } else {
            self.idle(ctx)
        }
    }
    fn choose(&mut self, ctx: &mut MonsterContext<'_>) {
        if self.flight.airborne {
            self.land(ctx);
            return;
        }
        if let Some(id) = self.script.next() {
            if Target::current(ctx).is_some() {
                self.accept(ctx, id);
                return;
            }
            self.script = Default::default();
        }
        let Some((target, h)) = Target::choose(ctx) else {
            // 825E3204 -> 1/2 -> 9/10. Never issue a ground macro
            // from a stale target. A real sighting interrupts the wait.
            if !state(ctx, |s| s.tracking.has_recognized_hunter()) {
                let roll = unsafe { random_u32() } & 31;
                let [turn, look] = data::SEARCH_CUTS[usize::from(self.engaged)];
                self.engaged = false;
                self.request = SEARCH;
                // 06 06 n 00 sets a point 500 units away. The same
                // +1096 low five bits select the direction and action.
                if roll < turn {
                    let angle = [0, -16384, 16384, 32768][(roll >> 3) as usize];
                    if angle == 32768 {
                        self.turn = None;
                        self.run(ctx, &[21, 22, 38]);
                    } else {
                        self.face(ctx, Angle::from_units(ctx.yaw()).offset(angle));
                    }
                } else {
                    let c = if roll >= turn && roll < look { 12 } else { 1 };
                    if self.clip != c {
                        self.begin(ctx, c, 0)
                    }
                }
            }
            return;
        };
        self.engaged = true;
        self.notice = [0.; 4];
        let (hp, max) = ctx.health();
        let rage = ctx.is_enraged();
        let late = rage && max > 0 && u64::from(hp) * 100 / u64::from(max) < 40;
        let dist = target.distance * target.distance + h * h;
        let band = [600., 1000., 3000., 5000.].partition_point(|x| dist > x * x);
        let roll = (unsafe { random_u32() } & 31) as u8;
        let index = ((late as usize * 2 + (!rage) as usize) * 5 + band) * 32 + roll as usize;
        let m = data::MACROS[index];
        self.script = Script {
            program: data::PROGRAMS[usize::from(m - 1)],
            pc: 0,
            roll,
            relative: target.yaw.units().wrapping_sub(ctx.yaw()),
        };
        if let Some(id) = self.script.next() {
            self.accept(ctx, id)
        }
    }
    // 8169CCEA sets 2821 and bit 0x10 of 2823 for species 107.
    // 816AAF14 scans slots in order and keeps the last eligible one.
    // The event layer yields 1:2, then FF FD returns to the wait script.
    fn alert(&mut self, ctx: &mut MonsterContext<'_>, dt: f32) -> bool {
        let origin = ctx.simulation_position();
        let heading = Angle::from_units(ctx.yaw());
        let mut target = None;
        for (elapsed, hunter) in self.notice.iter_mut().zip(ctx.hunters_in_area()) {
            let Some(p) = hunter else {
                *elapsed = 0.;
                continue;
            };
            let b = mhfz_sdk::monster::target::bearing(origin, p);
            if b.distance > data::NOTICE_LIMIT {
                *elapsed = 0.;
                continue;
            }
            if b.distance <= data::NOTICE_RANGE
                && heading.delta_to(b.yaw).unsigned_abs() <= data::NOTICE_ARC
            {
                *elapsed += dt * 0.5;
            }
            if *elapsed >= data::NOTICE_TICKS {
                *elapsed = 0.;
                target = Some(b.yaw);
            }
        }
        let Some(goal) = target else { return false };
        self.request = ALERT;
        self.seq = &[];
        self.turn = Some(goal);
        self.begin(ctx, if heading.delta_to(goal) < 0 { 3 } else { 4 }, 0);
        true
    }
    fn lift(&mut self, ctx: &MonsterContext<'_>, speed: f32) {
        self.flight.airborne = true;
        self.flight.ground = ctx.ground_height();
        self.flight.speed = speed;
    }
    fn land(&mut self, ctx: &mut MonsterContext<'_>) {
        self.request = LAND;
        self.turn = None;
        self.flight.descent_ticks = 0.;
        self.lift(ctx, -10.);
        // 819FBD32: choose a descent speed, then brake by 0.75 per FZ tick.
        let mut excess = ctx.simulation_position()[1] - self.flight.ground - 1000.;
        while excess > 0. && self.flight.speed >= -200. {
            self.flight.speed -= 0.75;
            excess += self.flight.speed;
        }
        self.run(ctx, &[8, 71, 73]);
    }
    fn descend(&mut self, ctx: &mut MonsterContext<'_>, dt: f32, done: bool) {
        let mut p = ctx.simulation_position();
        let v = self.flight.speed;
        // Integrated displacement at a source tick boundary plus its
        // fractional tail. The initial velocity stays in source units.
        let offset = |t: f32| {
            let braking = ((-10. - v) / 0.75).min(t);
            let n = braking as u32 as f32;
            v * t + 0.75 * (n * (n - 1.) * 0.5 + n * (braking - n) + braking * (t - braking))
        };
        let prev = self.flight.descent_ticks;
        self.flight.descent_ticks += dt * 0.5;
        p[1] += offset(self.flight.descent_ticks) - offset(prev);
        if p[1] <= self.flight.ground {
            p[1] = self.flight.ground;
        }
        ctx.set_simulation_position(p);
        if done && p[1] <= self.flight.ground {
            self.flight.airborne = false;
            self.run(ctx, &[71, 73])
        } else if done {
            self.restart_loop(ctx)
        }
    }
    fn face(&mut self, ctx: &mut MonsterContext<'_>, goal: Angle) {
        let d = goal.units().wrapping_sub(ctx.yaw());
        let a = (d as i16).unsigned_abs();
        self.turn = Some(goal);
        let clip = match (a < 16384, d < 32768) {
            (true, true) => 4,
            (true, false) => 3,
            (false, true) => 6,
            (false, false) => 7,
        };
        self.begin(ctx, clip, 0)
    }
    fn accept(&mut self, ctx: &mut MonsterContext<'_>, id: u8) {
        let (hp, max) = ctx.health();
        if id < 47
            && id != 0
            && !self.flight.airborne
            && self.phase == 0
            && 4 * u64::from(hp) <= 3 * u64::from(max)
        {
            self.phase = 1;
            stage_event(1);
            self.script = Default::default();
            self.request = 66;
            self.turn = None;
            self.delay = 0.;
            ctx.set_yaw(Angle::from_units(0x8000));
            self.run(ctx, &[32]);
            self.film.start(ctx, 70);
            // 819F8058 requests 32 and immediately enters 8169B1D8.
            if !ctx.is_enraged() && ctx.start_enrage(2. * RAGE.1 as f32) {
                state(ctx, |s| s.rage = 0);
            }
            return;
        }
        self.request = id;
        self.flight.passes = 0;
        self.flight.spin = 0.;
        if id == APPROACH {
            // 81A04380[4] -> 4694 -> 4676. 816A2D16 deducts
            // 500 scaled units for a selected hunter.
            self.flight.remaining = Target::current(ctx).map_or(0., |t| {
                (t.distance - 500. * ctx.character().scale()[2]).max(0.)
            });
        }
        if id == 14 {
            self.flight.roll = unsafe { random_u32() } as u16;
        }
        if id == TURN {
            let Some(target) = Target::current(ctx) else {
                self.idle(ctx);
                return;
            };
            let folded = ctx.yaw().wrapping_sub(target.yaw.units());
            let a = folded.min(65535 - folded);
            if a >= 24576 && target.distance < 700. {
                self.run(ctx, &[21, 22, 38]);
                return;
            }
            self.face(ctx, target.yaw);
            return;
        }
        if id == 22 {
            self.flight.airborne = true;
        }
        if id == 24 {
            self.lift(ctx, 25.)
        }
        if data::REENTER.contains(&id) {
            self.script = Default::default();
        }
        self.run(
            ctx,
            match id {
                APPROACH => &[17, 18, 20],
                0 => &[45],
                1 => &[46],
                2 => &[47],
                3 => &[57],
                4 => &[58],
                5 => &[120, 41, 8, 42, 43],
                6 => &[121],
                // B59E plays 122 again after the first half turn.
                7 => &[122, 122],
                8 => &[123],
                9 => &[124],
                10 => &[125],
                11 => &[126],
                12 | 25 => &[127],
                13 => &[21, 22, 23],
                14 => &[70, 72, 8],
                // A2B6 jumps directly to step 2 (54) for parameter zero.
                // The first 55 always goes through 61 before step 5 decrements.
                15 => &[54, 55, 61, 55, 61, 55, 56],
                16 => &[59],
                17 => &[60],
                18 => &[14, 49, 50, 51],
                19 => &[49, 52, 53],
                20 => &[15, 54, 55, 61, 55, 61, 55, 56],
                21 => &[16, 54, 55, 61, 55, 61, 55, 56],
                22 => &[48, 62],
                23 => &[2, 70, 72],
                24 => &[39, 48, 62],
                26 => &[8, 39, 48, 62],
                30 => &[132],
                31 => &[133],
                32 => &[134],
                33 => &[135],
                34 => &[136],
                35 => &[137],
                36 => &[138],
                37 => &[139],
                38 => &[140],
                39 => &[141],
                41 => &[142],
                42 => &[144],
                43 => &[145],
                44 => &[146],
                45 | 46 => &[147],
                _ => unreachable!(),
            },
        )
    }
    pub(super) fn advance(
        &mut self,
        ctx: &mut MonsterContext<'_>,
        a: f32,
        b: f32,
        dt: f32,
        done: bool,
    ) {
        let c = self.clip;
        if self.request == LAND && c == 8 {
            self.descend(ctx, dt, done);
            return;
        }
        if self.request == RECOVER {
            if done {
                self.idle(ctx);
                self.begin(ctx, 1, 0)
            }
            return;
        }
        if self.request == COMBAT_IDLE {
            self.delay = (self.delay - dt).max(0.);
            if self.delay > 0. {
                return;
            }
            self.request = IDLE;
        }
        if matches!(self.request, SEARCH | IDLE)
            && ctx.in_active_area()
            && !self.engaged
            && !state(ctx, |s| s.tracking.has_recognized_hunter())
            && self.alert(ctx, dt)
        {
            return;
        }
        if matches!(self.request, SEARCH | ALERT)
            && ctx.in_active_area()
            && state(ctx, |s| s.tracking.has_recognized_hunter())
        {
            self.turn = None;
            self.request = IDLE;
            self.delay = 0.;
            self.choose(ctx);
            if self.request == IDLE && self.clip != 1 {
                self.run(ctx, &[1])
            }
            return;
        }
        if self.request == IDLE {
            if self.delay > 0. {
                self.delay -= dt;
            } else if ctx.in_active_area() {
                self.choose(ctx)
            }
            // Don't submit the loop's first pose immediately before a
            // different action in the same update. Keep GU's queued wrap.
            if done && self.clip == 1 && matches!(self.request, IDLE | SEARCH) {
                self.restart_loop(ctx)
            }
            return;
        }
        let window = |lo: f32, hi: f32| (b.min(hi) - a.max(lo)).max(0.);
        let heading = Angle::from_units(ctx.yaw());
        if let Some(goal) = self.turn {
            let (lo, hi, arc) = if c <= 4 {
                (0., 40., 16384.)
            } else {
                (16., 54., 32768.)
            };
            let units = |t: f32| ((t.max(lo).min(hi) - lo) * arc / (hi - lo)) as u16;
            let facing = heading.step_toward(goal, units(b).saturating_sub(units(a)));
            ctx.set_yaw(facing);
        } else {
            // Difference of absolute angles keeps fractional units when
            // GU samples the same source interval in several updates.
            let rotate = |lo: f32, hi: f32, slope: f32| {
                let at = |t: f32| ((t.max(lo).min(hi) - lo) * slope) as i32;
                at(b) - at(a)
            };
            let change = match c {
                14 if self.request == 18 => rotate(6., 50., 744.7273),
                50 if self.request == 18 => {
                    let angle = self.flight.spin + dt * 91.;
                    self.flight.spin = angle - (angle as i32) as f32;
                    angle as i32
                }
                57 => rotate(40., 60., 819.2),
                58 => -rotate(40., 60., 819.2),
                132 => -rotate(220., 270., 1310.5) - rotate(340., 470., 1008.),
                134 => rotate(200., 330., 756.),
                125 => -rotate(28., 68., 819.),
                126 => rotate(46., 94., 682.5),
                59 => rotate(40., 90., 327.68),
                60 => -rotate(40., 90., 327.68),
                15 if self.request == 20 => -rotate(4., 80., 215.57895),
                16 if self.request == 21 => rotate(4., 80., 215.57895),
                _ => 0,
            };
            if change != 0 {
                ctx.set_yaw(heading.offset(change))
            }
            if matches!(c, 17 | 18 | 127 | 54 | 61)
                && let Some(target) = Target::current(ctx)
            {
                let step = if c == 54 {
                    window(20., 44.) * 768.
                } else if c == 61 {
                    window(0., 32.) * 768.
                } else if c == 127 {
                    window(188., 228.) * 512.
                } else {
                    window(0., b) * 128.
                };
                ctx.set_yaw(heading.step_toward(target.yaw, step as u16))
            }
        }
        // 819F... case 6 uses one counter across clips. A motion ending
        // is not a substitute for crossing counter 128,213,338 or 395.
        if self.request == 66 {
            let previous = self.delay;
            self.delay += dt * 0.5;
            let t = self.delay;
            self.film.advance(t, dt);
            let rise = (t.min(360.) - previous.max(338.)).max(0.);
            if rise > 0. {
                let mut p = ctx.simulation_position();
                p[1] += 19.048 * rise;
                ctx.set_simulation_position(p);
            }
            if t >= 338. && !self.flight.airborne {
                self.lift(ctx, 0.)
            }
            if previous >= 395. && !self.film.running() {
                self.accept(ctx, 26)
            } else if t >= 338. {
                if !matches!(c, 37 | 8) {
                    self.begin(ctx, 37, 0)
                } else if c == 37 && done {
                    self.begin(ctx, 8, 0)
                }
            } else if t >= 213. {
                if c != 36 {
                    self.begin(ctx, 36, 0)
                }
            } else if t >= 128. {
                if c != 1 {
                    self.begin(ctx, 1, 0)
                } else if done {
                    self.restart_loop(ctx)
                }
            }
            return;
        }
        if c == 131 {
            self.delay += dt * 0.5;
            self.film.advance(self.delay, dt);
            if let Some(left) = self.wait.as_mut() {
                *left -= dt;
                if *left <= 0. {
                    self.film.stop();
                    self.wait = None;
                    self.request = 68;
                    self.run(ctx, &[143]);
                    return;
                }
            } else if done {
                self.wait = Some(420.)
            }
            if done {
                self.restart_loop(ctx)
            }
            return;
        }
        let req = self.request;
        // 819FD11E branches to the same decrement while 17 is still
        // playing. Only LMT applies world translation.
        if req == APPROACH && matches!(c, 17 | 18) {
            self.flight.remaining -=
                (approach_z(c, b) - approach_z(c, a)) * ctx.character().scale()[2];
            if self.flight.remaining <= 0. || Target::current(ctx).is_none() {
                self.run(ctx, &[20]);
            } else if c == 17 && done {
                self.run(ctx, &[18, 20]);
            } else if done {
                self.restart_loop(ctx)
            }
            return;
        }
        // Count crossings, not render calls or the number of loop starts.
        let (point, count) = match (req, c) {
            (18, 50) => (46., 3),
            (19, 49) => (106., 2),
            _ => (0., 0),
        };
        let mut ready = done;
        if count != 0 {
            if a <= point && point < b {
                self.flight.passes += 1
            }
            ready = self.flight.passes == count;
        } else if req == 23 && c == 2 {
            if done {
                self.flight.passes += 1
            }
            ready = self.flight.passes == 3;
        } else if req == 18 && c == 49 {
            ready = b >= 106.
        }
        if done && !ready {
            self.restart_loop(ctx);
            return;
        }

        let rate = (b - a).max(0.);
        let ticks = dt * 0.5;
        match (req, c) {
            (5, 41) if b > 12. => self.move_local(
                ctx,
                0.,
                ticks * window(12., b) / rate.max(f32::EPSILON),
                None,
            ),
            (5, 8) | (5, 42) => {
                let limit = if c == 8 { 32. } else { 52. };
                let n = if rate > 0. {
                    ticks * window(0., limit) / rate
                } else {
                    0.
                };
                self.move_local(ctx, if c == 8 { -48. } else { 100. }, n, None);
                ready = b >= limit;
            }
            (13, 22) | (14, 72) => self.move_local(ctx, 0., ticks, None),
            (24, 39) => self.move_local(ctx, 0., ticks, Some(self.flight.ground + 2500.)),
            (26, 39) if b > 200. => self.move_local(
                ctx,
                0.,
                ticks * window(200., b) / rate.max(f32::EPSILON),
                None,
            ),
            _ => {}
        }
        if !ready {
            return;
        }
        match (req, c) {
            (5, 120) => {
                ctx.set_yaw(heading.offset(16384));
                self.lift(ctx, 32.)
            }
            (5, 8) => {
                let p = ctx.simulation_position();
                if let Some(y) = ctx.character().floor_at(p) {
                    self.flight.ground = y;
                }
                self.flight.speed = (self.flight.ground - p[1]) / 26.;
            }
            (5, 42) => {
                let mut p = ctx.simulation_position();
                p[1] = ctx.character().floor_at(p).unwrap_or(self.flight.ground);
                ctx.set_simulation_position(p);
                self.flight.airborne = false;
            }
            (7, 122) => {
                ctx.set_yaw(heading.offset(32768));
                if self.seq.first() == Some(&122) {
                    // 819FB59E resets 1122/1322/1522 before the regular request.
                    // The port has one combined LMT. No second logical entry.
                    ctx.play_clip_blended(122, 0, 0.);
                } else {
                    self.cut_next = true;
                }
            }
            (13, 21) | (14, 70) => self.lift(ctx, 10.),
            (23, 2) => self.lift(ctx, 0.),
            (26, 8) => self.lift(ctx, 25.),
            _ => {}
        }
        if let Some((&next, rest)) = self.seq.split_first() {
            self.seq = rest;
            self.begin(ctx, next, 0);
            return;
        }
        match req {
            13 => {
                self.accept(ctx, 15);
                return;
            }
            23 => {
                self.accept(ctx, 24);
                return;
            }
            15..=22 | 24 | 26 => {
                self.land(ctx);
                return;
            }
            _ => {}
        }
        if self.request == 14
            && let Some(target) = Target::current(ctx)
        {
            let v = target
                .yaw
                .units()
                .wrapping_sub(ctx.yaw())
                .wrapping_add(4096);
            let next = match v {
                0x1000..=0x7000 => 19,
                0xa001..=0xdfff => 18,
                _ if target.distance <= 1000. => {
                    if v <= 4095 || v >= 0xe000 {
                        17
                    } else {
                        16
                    }
                }
                _ if self.flight.roll % 4 == 0 => 19,
                0x7001..=0xa000 => 20,
                _ => 21,
            };
            self.accept(ctx, next);
            return;
        }
        self.recover(ctx);
    }
    pub(super) fn restart_loop(&mut self, ctx: &mut MonsterContext<'_>) {
        let start = data::MOT[self.clip as usize].2;
        // FZ keeps the overrun for the event test, then restarts exactly
        // at b. GU can already have that exact sample queued.
        if self.wrapped && ctx.character().motion_frame().next == start as f32 {
            self.previous = start as f32;
            return;
        }
        self.submit(ctx, self.clip, start.into(), 0);
    }
    fn move_local(
        &self,
        ctx: &mut MonsterContext<'_>,
        forward: f32,
        ticks: f32,
        ceiling: Option<f32>,
    ) {
        let mut p = mhgu_sdk::geometry::world_offset(
            ctx.simulation_position(),
            Angle::from_units(ctx.yaw()),
            [0., self.flight.speed * ticks, forward * ticks],
        );
        if let Some(y) = ceiling
            && p[1] > y
        {
            p[1] = y
        }
        ctx.set_simulation_position(p)
    }
}
