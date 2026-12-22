//! Offline 23424, AI 281/282 (no event or session override).
//! for Normal G★7 Guanzorumu (`em240_00`).
//!
//! All macro tables, bytecodes, distance bands, phase thresholds, clip sequences,
//! and Egyurasu (`em241_00`) coordination triggers are derived directly from MHF-Z
//! Tables derived from mhfemd.decoded.

use super::*;
use crate::{coop::EgyCmd, stage439};

// Internal request codes (0..=63 map directly to MHF-Z Group 3 action IDs).
pub(super) const REQ_IDLE: u8 = 255;
pub(super) const REQ_COMBAT_IDLE: u8 = 254;
pub(super) const REQ_WAIT_INTRO: u8 = 253; // 0:4 perched waiting for Area 1 entry
pub(super) const REQ_OPENING: u8 = 252;    // 6:1 opening intro (157 -> 165 -> 12)
pub(super) const REQ_AWAKEN: u8 = 251;     // 6:2 Phase 2 awakening (148 -> 3:10)
pub(super) const REQ_ROAR_85: u8 = 250;    // 6:4 HP<=85% roar -> 3:8
pub(super) const REQ_ROAR_40: u8 = 249;    // 6:5 HP<=40% roar -> 3:9
pub(super) const REQ_TURN: u8 = 248;       // 1:4 turn toward target
pub(super) const REQ_STEP: u8 = 247;       // 1:6 step
pub(super) const REQ_TAKEOFF: u8 = 246;    // 2:11 aerial takeoff
pub(super) const REQ_AIR_TURN: u8 = 245;   // 2:14 aerial turn
pub(super) const REQ_LAND: u8 = 244;       // 2:15 aerial land

// Guarded MHF-Z actions (flinch/knockdown/tail-cut blocked while active).
const GUARDED_ACTIONS: &[u8] = &[3, 4, 7, 15, 41, 43, 44, 46];

// Verified MHF-Z `0x824AE258` Cloud Viewing Fortress (`st439`) stage points (`shift = [-8000, 0, -9000]`):
// - `pt[5]` = `(7984, 0, 12155)` -> GU `(-16.0, 0.0, 3155.0)`, `yaw = 0x8000` (South Throne Stone, `6:1`)
// - `pt[4]` = `(8000, 0,  8200)` -> GU `(  0.0, 0.0, -800.0)`, `yaw = 0x8000` (North-Center Arena, `6:2`)
const THRONE_POS: [f32; 3] = [-16.0, 0.0, 3155.0];
const THRONE_YAW: u16 = 0x8000;
const AWAKEN_POS: [f32; 3] = [0.0, 0.0, -800.0];
const AWAKEN_YAW: u16 = 0x8000;

fn set_cutscene_pose(ctx: &mut MonsterContext<'_>, point: [f32; 3], yaw: u16) {
    let actor = ctx.actor_address();
    ctx.set_simulation_position(point);
    ctx.set_yaw(Angle::from_units(yaw));
    unsafe {
        *((actor + 96) as *mut [f32; 3]) = [1.0, 1.0, 1.0];
        let st = status(ctx);
        if st != 0 {
            *(st as *mut [f32; 3]) = point;
            *((st + 432) as *mut f32) = 1.0;
        }
        *((actor + 4976) as *mut [f32; 3]) = point;
        *((actor + 64) as *mut [f32; 3]) = point;
    }
    state(ctx, |s| s.last_position = None);
}

/// Exact MHF-Z `sub_816AA9C0` macro bytecode VM for `PROGRAMS[0..42]`.
#[derive(Default)]
pub(super) struct Script {
    program: &'static [u8],
    macro_id: u8,
    pc: usize,
    relative: u16,
    band: u8,
}

impl Script {
    fn next(
        &mut self,
        phase: u8,
        grab_ready: bool,
        egy_ready: u8,
    ) -> Option<u8> {
        loop {
            let bytes = self.program.get(self.pc..)?;
            let op = *bytes.first()?;
            match op {
                // 05 G S 00 -> emit action (G, S)
                0x05 => {
                    if bytes.len() < 4 {
                        self.clear();
                        return None;
                    }
                    let group = bytes[1];
                    let slot = bytes[2];
                    self.pc += 4;
                    return Some(match (group, slot) {
                        (0, 1) => REQ_IDLE,
                        (1, 4) => REQ_TURN,
                        (1, 6) => REQ_STEP,
                        (2, 11) => REQ_TAKEOFF,
                        (2, 14) => REQ_AIR_TURN,
                        (2, 15) => REQ_LAND,
                        (3, id) => id,
                        _ => REQ_IDLE,
                    });
                }
                // FF 02 -> end of macro
                0xFF => {
                    self.clear();
                    return None;
                }
                // 84 -> increment internal retry counter and continue (`0x816AB0E2`: pc += 1)
                0x84 => {
                    self.pc += 1;
                }
                // 42 00 DEG ... 42 02 (`sub_816A7F18`): angle threshold check
                0x42 => {
                    let sub = *bytes.get(1)?;
                    match sub {
                        0 => {
                            let deg = *bytes.get(2)?;
                            let thresh = ((u32::from(deg) * 65536 + 180) / 360) as u16;
                            let abs_rel = (self.relative as i16).unsigned_abs();
                            if abs_rel >= thresh {
                                self.pc += 3;
                            } else {
                                self.pc += find_pair(bytes, 3, 0x42, 2)?;
                            }
                        }
                        1 => {
                            self.pc += find_pair(bytes, 2, 0x42, 2)?;
                        }
                        _ => {
                            self.pc += 2;
                        }
                    }
                }
                // 79 00 01 COND | 79 01 VAL ... | 79 02 ... | 79 03 (`sub_816AB63A`)
                0x79 => {
                    let sub = *bytes.get(1)?;
                    match sub {
                        0 => {
                            let cond_id = *bytes.get(3)?;
                            let result: u8 = match cond_id {
                                1 => u8::from(grab_ready),
                                2 => u8::from(phase >= 1),
                                4 => {
                                    let min_req = data::MIN_EGYURASU_MACRO
                                        .iter()
                                        .find(|&&(m, _)| m == self.macro_id)
                                        .map_or(4, |&(_, n)| n);
                                    u8::from(egy_ready >= min_req)
                                }
                                _ => 0,
                            };
                            // Advance past `79 00 01 COND` and inspect `79 01 VAL`
                            let after = 4;
                            if bytes.get(after) == Some(&0x79) && bytes.get(after + 1) == Some(&1) {
                                let expect = *bytes.get(after + 2)?;
                                if result == expect {
                                    self.pc += after + 3;
                                } else if let Some(else_off) = find_pair(bytes, after + 3, 0x79, 2) {
                                    self.pc += else_off;
                                } else {
                                    self.pc += find_pair(bytes, after + 3, 0x79, 3)?;
                                }
                            } else {
                                self.pc += after;
                            }
                        }
                        1 => {
                            self.pc += 3;
                        }
                        2 => {
                            // Finished TRUE branch; skip ELSE branch up to `79 03`
                            self.pc += find_pair(bytes, 2, 0x79, 3)?;
                        }
                        _ => {
                            self.pc += 2;
                        }
                    }
                }
                // 20 00 01 20 01 HI ... 20 02 ... 20 03 (`sub_816A960C`): relative yaw sector
                0x20 => {
                    let sub = *bytes.get(1)?;
                    match sub {
                        0 => {
                            let after = 3;
                            if bytes.get(after) == Some(&0x20) && bytes.get(after + 1) == Some(&1) {
                                let hi = u16::from(*bytes.get(after + 2)?) << 8;
                                if self.relative <= hi {
                                    self.pc += after + 3;
                                } else if let Some(else_off) = find_pair(bytes, after + 3, 0x20, 2) {
                                    self.pc += else_off;
                                } else {
                                    self.pc += find_pair(bytes, after + 3, 0x20, 3)?;
                                }
                            } else {
                                self.pc += after;
                            }
                        }
                        1 => {
                            self.pc += 3;
                        }
                        2 => {
                            self.pc += find_pair(bytes, 2, 0x20, 3)?;
                        }
                        _ => {
                            self.pc += 2;
                        }
                    }
                }
                // 83 00 MAX | 83 01..83 05 ... | 83 FF (`sub_816ABB2E`): resample target distance (`M41` aerial moves)
                0x83 => {
                    let sub = *bytes.get(1)?;
                    match sub {
                        0 => {
                            // 816ABB2E: compare the current target against the distance bank.
                        // The final arm also handles the -1 target sentinel.
                        let target_case = self.band.min(*bytes.get(2)?) + 1;
                        if let Some(off) = find_pair(bytes, 3, 0x83, target_case) {
                                self.pc += off;
                            } else {
                                self.pc += find_pair(bytes, 3, 0x83, 0xFF)?;
                            }
                        }
                        1..=5 => {
                            // Finished selected case; jump past `83 FF`
                            self.pc += find_pair(bytes, 2, 0x83, 0xFF)?;
                        }
                        _ => {
                            self.pc += 2;
                        }
                    }
                }
                _ => {
                    self.clear();
                    return None;
                }
            }
        }
    }

    fn clear(&mut self) {
        self.program = &[];
        self.pc = 0;
    }
}

fn find_pair(bytes: &[u8], start: usize, a: u8, b: u8) -> Option<usize> {
    let mut i = start;
    while i + 1 < bytes.len() {
        if bytes[i] == a && bytes[i + 1] == b {
            return Some(i + 2);
        }
        i += 1;
    }
    None
}

#[derive(Default)]
pub(super) struct FlightControl {
    pub(super) airborne: bool,
    pub(super) ground: f32,
    pub(super) speed: f32,
    pub(super) glide_speed: f32,
    pounce_yaw: u16,
    pub(super) remaining: f32,
    pub(super) descent_ticks: f32,
    pub(super) passes: u8,
    pub(super) grab_stage: u8,
    pub(super) touch_height: f32,
    pub(super) grab_timer: f32,
    pub(super) grab_dispatched: u8,
    pub(super) grab_wp: usize,
    pub(super) coop_sent: u8,
    pub(super) intro_mask:u8,
}

impl Controller {
    pub(super) fn guards_reaction(&self) -> bool {
        self.guard_frames > 0.0
            || matches!(
                self.request,
                REQ_WAIT_INTRO | REQ_OPENING | REQ_AWAKEN | REQ_ROAR_85 | REQ_ROAR_40
            )
    }

    pub(super) fn writes_guard(&self) -> bool {
        GUARDED_ACTIONS.contains(&self.request)
            || matches!(
                self.request,
                REQ_WAIT_INTRO | REQ_OPENING | REQ_AWAKEN | REQ_ROAR_85 | REQ_ROAR_40
            )
            || self.clip == 112
    }

    pub(super) fn refresh_guard(&mut self, ctx: &MonsterContext<'_>, dt: f32, previous: bool) {
        if previous || self.writes_guard() {
            self.guard_frames = 4.0;
        } else {
            self.guard_frames = (self.guard_frames - dt).max(0.0);
        }
        if !ctx.locally_owned() {
            return;
        }
        let (hp, max) = ctx.health();
        let floor = (status(ctx) + 896) as *mut f32;
        unsafe {
            if self.guard_frames > 0.0 && hp > 0 && max > 1 {
                if self.saved_floor.is_none() && floor.read() == 0.0 {
                    let applied = 1.5 / max as f32;
                    self.saved_floor = Some(applied);
                    floor.write(applied);
                }
            } else if let Some(applied) = self.saved_floor.take()
                && floor.read() == applied
            {
                floor.write(0.0);
            }
        }
    }

    pub(super) fn idle(&mut self, ctx: &mut MonsterContext<'_>) {
        self.turn = None;
        self.hidden_in_sky = false;
        if !self.intro_done {
            self.request = REQ_WAIT_INTRO;
            self.delay = 0.0;
            self.flight = Default::default();
            // MHF-Z `0x81082630`: `*(actor + 1040) = 4` disables wall/floor push while perched on
            // the South Throne Stone (`pt[5] = (-16, 0, +3155)`, behind the `Z = +2061` South wall).
            native::set_airborne_terrain_skip(ctx.actor_address(), true);
            set_cutscene_pose(ctx, THRONE_POS, THRONE_YAW);
            if self.clip != 157 {
                self.submit(ctx, 157, 0, 0);
            }
            return;
        }
        if self.flight.airborne {
            self.land(ctx);
            return;
        }
        if self.engaged && Target::position(ctx).is_some() {
            self.request = REQ_COMBAT_IDLE;
            self.delay = 1.0;
        } else {
            self.request = REQ_IDLE;
            self.delay = 4.0;
        }
        if self.clip != 1 {
            self.run(ctx, &[1]);
        }
    }

    fn start_opening(&mut self, ctx: &mut MonsterContext<'_>) {
        self.clear(ctx);
        self.script.clear();
        self.turn = None;
        self.hidden_in_sky = false;
        self.flight = Default::default();
        self.request = REQ_OPENING;
        crate::frontier_reaction::new_move();
        self.delay = 0.0;
        // Authentic MHF-Z `sub_81082584` (`6:1`): perched atop the South Throne Stone `pt[5]`
        // `(-16.0, 0.0, +3155.0)` facing North (`0x8000`) directly toward the entering hunter
        // at `(0.0, y, 0.0)`. Plays full `clip 157` (`0..694`) with `evcam0026` `member[0]` (`slot 70`),
        // then leaps off the Throne Stone onto the arena floor (`clip 165 -> 12`)!
        native::set_airborne_terrain_skip(ctx.actor_address(), true);
        set_cutscene_pose(ctx, THRONE_POS, THRONE_YAW);
        self.seq = &[165, 12];
        self.submit(ctx, 157, 0, 0);
        let _ = self.film.start(ctx, 70, 0.0);
    }

    /// Check MHF-Z `sub_81078048` (`EMD[1].floats = [0.85, 0.60, 0.40]`) phase/HP transitions.
    fn check_phase_events(&mut self, ctx: &mut MonsterContext<'_>) -> bool {
        if self.flight.airborne || self.hidden_in_sky || !self.intro_done {
            return false;
        }
        let (hp, max) = ctx.health();
        if max == 0 || hp == 0 {
            return false;
        }
        let ratio = hp as f32 / max as f32;
        // 6:2 Phase 2 Awakening (`0x8108285A`): phase == 0 && hp <= 60% (`EMD[1].floats[1]`)
        // 8107811A takes 6:4 before 81078150 can dispatch 6:2, even across both thresholds.
        if self.phase == 0 && self.roar85_done && ratio <= EMD[1].floats[1] {
            self.clear(ctx);
            self.script.clear();
            self.turn = None;
            self.hidden_in_sky = false;
            self.flight = Default::default();
            native::set_airborne_terrain_skip(ctx.actor_address(), false);
            self.request = REQ_AWAKEN;
            crate::frontier_reaction::new_move();
            self.delay = 0.0;
            set_cutscene_pose(ctx, AWAKEN_POS, AWAKEN_YAW);
            self.cut_next = true;
            self.run(ctx, &[148]);
            self.flight.coop_sent = coop::command_group(4, |order| EgyCmd::Awaken { order });
            let _ = self.film.start(ctx, 71, 0.0);
            return true;
        }
        // 6:4 HP <= 85% once in Phase 0 (`EMD[1].floats[0]`, `sub_81082D2A` calls `sub_8169B0D6` permanent P1 enrage!)
        if self.phase == 0 && !self.roar85_done && ratio <= EMD[1].floats[0] {
            self.roar85_done = true;
            self.clear(ctx);
            self.script.clear();
            self.turn = None;
            self.request = REQ_ROAR_85;
            crate::frontier_reaction::new_move();
            self.run(ctx, &[32, 5, 166, 167, 168, 170]);
            return true;
        }
        // 6:5 HP <= 40% once in Phase 1 (`EMD[1].floats[2]`, `sub_81082E76` calls `sub_8169B0D6` permanent P2 enrage!)
        if self.phase >= 1 && !self.roar40_done && ratio <= EMD[1].floats[2] {
            self.roar40_done = true;
            self.clear(ctx);
            self.script.clear();
            self.turn = None;
            self.request = REQ_ROAR_40;
            crate::frontier_reaction::new_move();
            self.run(ctx, &[32, 151]);
            return true;
        }
        false
    }

    fn lift(&mut self, ctx: &MonsterContext<'_>, speed: f32) {
        self.flight.airborne = true;
        self.flight.ground = ctx
            .character()
            .floor_at(ctx.simulation_position())
            .unwrap_or_else(|| ctx.ground_height());
        self.flight.speed = speed;
        native::set_airborne_terrain_skip(ctx.actor_address(), true);
    }

    fn move_forward_xz(&self, ctx: &mut MonsterContext<'_>, dist: f32) {
        self.move_along(ctx, dist, ctx.yaw());
    }

    fn move_along(&self, ctx: &mut MonsterContext<'_>, dist: f32, yaw: u16) {
        if dist == 0.0 || !dist.is_finite() {
            return;
        }
        let pos = ctx.simulation_position();
        let next = mhgu_sdk::geometry::world_offset(
            pos,
            Angle::from_units(yaw),
            [0.0, 0.0, dist],
        );
        ctx.set_simulation_position(stage439::resolve_boss_step(pos, next));
    }

    fn land(&mut self, ctx: &mut MonsterContext<'_>) {
        // Exact MHF-Z `sub_8107D712` (`2:15`) braking descent solver:
        self.request = REQ_LAND;
        self.turn = None;
        self.hidden_in_sky = false;
        self.flight.descent_ticks = 0.0;
        self.flight.airborne = true;
        let pos = ctx.simulation_position();
        let ground = ctx
            .character()
            .floor_at(pos)
            .unwrap_or_else(|| ctx.ground_height());
        self.flight.ground = ground;
        let mut h = pos[1] - ground;
        let mut v = -10.0f32;
        if h > 0.0 {
            let mut i = -10.75f32;
            loop {
                h += i;
                v = i;
                if h <= 0.0 || i < -200.0 {
                    break;
                }
                i -= 0.75;
            }
        }
        self.flight.speed = v;
        native::set_airborne_terrain_skip(ctx.actor_address(), true);
        if self.clip != 8 {
            self.run(ctx, &[8]);
        } else {
            self.seq = &[];
        }
    }

    fn descend_step(&mut self, ctx: &mut MonsterContext<'_>, dt: f32, done: bool) {
        let mut p = ctx.simulation_position();
        let ground = ctx
            .character()
            .floor_at(p)
            .unwrap_or(self.flight.ground);
        self.flight.ground = ground;
        let v = self.flight.speed;
        let offset = |t: f32| {
            let braking = ((-10.0 - v) / 0.75).max(0.0).min(t);
            let n = braking as u32 as f32;
            v * t + 0.75 * (n * (n - 1.0) * 0.5 + n * (braking - n) + braking * (t - braking))
        };
        let prev = self.flight.descent_ticks;
        self.flight.descent_ticks += dt * 0.5;
        p[1] = (p[1] + offset(self.flight.descent_ticks) - offset(prev)).max(ground);
        ctx.set_simulation_position(p);
        if done && p[1] <= ground + 1.0 {
            p[1] = ground;
            ctx.set_simulation_position(p);
            self.flight.airborne = false;
            native::set_airborne_terrain_skip(ctx.actor_address(), false);
            self.run(ctx, &[71, 73]);
        } else if done {
            self.restart_loop(ctx);
        }
    }

    fn distance_band(distance: f32, height: f32) -> usize {
        let d2 = distance * distance + height * height;
        data::DIST_BANDS.partition_point(|&d| d2 > d * d)
    }

    // 816A35A6 mode 0: atan2(target_z-self_z, self_x-target_x) - 0x4000
    // already matches GU Bearing. Preserve the caller's continuation for 120 chains.
    fn face(&mut self, ctx: &mut MonsterContext<'_>, goal: Angle) {
        let d = goal.units().wrapping_sub(ctx.yaw());
        let a = (d as i16).unsigned_abs();
        self.turn = Some(goal);
        let clip = if self.request == 38 {
            if d < 0x8000 { 59 } else { 60 }
        } else if a <= 4096 {
            5
        } else if self.request != REQ_TURN || a < 0x4000 {
            if d < 0x8000 { 4 } else { 3 }
        } else if d < 0x8000 { 6 } else { 7 };
        self.begin(ctx, clip, 0);
    }

    fn choose(&mut self, ctx: &mut MonsterContext<'_>) {
        if !self.intro_done {
            if ctx.in_active_area() {
                self.start_opening(ctx);
            }
            return;
        }
        if self.check_phase_events(ctx) {
            return;
        }
        let grab_ready = self.grab_cooldown <= 0.0;
        let egy_ready = coop::ready_count();
        // Re-sample after each emitted action. M41 can cross bands during takeoff.
        self.script.band = if let Some((t, h)) = Target::geometry(ctx) {
            self.script.relative = t.yaw.units().wrapping_sub(ctx.yaw());
            Self::distance_band(t.distance, h) as u8
        } else {
            u8::MAX
        };
        if let Some(id) = self.script.next(self.phase, grab_ready, egy_ready) {
            if Target::current(ctx).is_some() || id == REQ_LAND {
                self.accept(ctx, id);
                return;
            }
            self.script.clear();
        }
        if self.flight.airborne {
            self.land(ctx);
            return;
        }
        let Some((target, h)) = Target::choose(ctx) else {
            self.engaged = false;
            self.request = REQ_IDLE;
            self.delay = 20.0;
            if self.clip != 1 {
                self.run(ctx, &[1]);
            }
            return;
        };
        self.engaged = true;
        let (hp, max) = ctx.health();
        // Phase 2 HP Milestones (`sub_8107B950(case 3)`): EMD[3].floats = [0.45, 0.25, 0.10] -> Macro 3 (`3:3`)
        if self.phase >= 1 && max > 0 && hp > 0 {
            let ratio = hp as f32 / max as f32;
            let thresholds = [EMD[3].floats[0], EMD[3].floats[1], EMD[3].floats[2]];
            if (self.milestone as usize) < thresholds.len()
                && ratio <= thresholds[self.milestone as usize]
            {
            // 8107B950 case 3 spends the lowest crossed tier on selecting M3,
            // before the optional facing action. Interrupts cannot refund it.
            if let Some(i)=(usize::from(self.milestone)..3).rev()
                .find(|&i| ratio<=thresholds[i]) {
                self.milestone=(i+1) as u8;
                forge::log::prelude::info!("em240 solar accepted tier={} hp={}/{}",self.milestone,hp,max);
            }
                self.script = Script {
                    program: data::PROGRAMS[3],
                    macro_id: 3,
                    pc: 0,
                    relative: target.yaw.units().wrapping_sub(ctx.yaw()),
                    band: 0,
                };
                if let Some(id) = self.script.next(self.phase, grab_ready, egy_ready) {
                    self.accept(ctx, id);
                    return;
                }
            }
        }

        let band = Self::distance_band(target.distance, h);
        let rage = self.frontier_rage();
        let table = if self.phase >= 1 {
            &MACROS_282
        } else {
            &MACROS_281
        };
        let rel = target.yaw.units().wrapping_sub(ctx.yaw());

        // Draw without replacement from the current band. Discard only unavailable
        // macros, retaining the multiplicity of every eligible cell.
        // 816A8A2C: 35 00 falls through when +AA6 is set.
        // Otherwise it skips to 35 01. Both EMD tables retain file order.
        let begin=(usize::from(!rage)*5+band)*32;
        let mut remaining=[0u8;32];
        remaining.copy_from_slice(&table[begin..begin+32]);
        for n in (1..=32usize).rev() {
        // GU 27C8F8 -> 3F8344 zero-extends a u16, even though the SDK returns u32.
        let idx=(((unsafe{random_u32()} & 0xffff) * n as u32) >> 16) as usize;
            let m=remaining[idx];
            remaining[idx]=remaining[n-1];
            if (m==4 && !grab_ready) || data::MIN_EGYURASU_MACRO.iter()
                .any(|&(id,min)| id==m && egy_ready<min) { continue; }
            self.script = Script {
                program: data::PROGRAMS[usize::from(m)],
                macro_id: m,
                pc: 0,
                relative: rel,
                band: band as u8,
            };
            if let Some(id)=self.script.next(self.phase,grab_ready,egy_ready)
                && !data::MIN_EGYURASU_ACTION.iter().any(|&(g,s,min)|g==3 && s==id && egy_ready<min) {
                self.accept(ctx, id);
                return;
            }
        }
        self.script.clear();
        self.idle(ctx);
    }

    fn accept(&mut self, ctx: &mut MonsterContext<'_>, id: u8) {
        self.request = id;
        self.seq = &[];
        self.flight.passes = 0;
        self.flight.coop_sent = 0;
        self.turn = None;

        // Check `MIN_EGYURASU_ACTION` before starting a cooperative Group 3 action.
        if let Some(&(_, _, min_egy)) = data::MIN_EGYURASU_ACTION
            .iter()
            .find(|&&(g, s, _)| g == 3 && s == id)
            && coop::ready_count() < min_egy
        {
            self.script.clear();
            self.idle(ctx);
            return;
        }

        if !matches!(id,REQ_IDLE | REQ_TURN) {crate::frontier_reaction::new_move();}
        match id {
            REQ_IDLE => {
                self.idle(ctx);
                return;
            }
            REQ_TURN => {
                let Some(target) = Target::current(ctx) else {
                    self.idle(ctx);
                    return;
                };
                self.face(ctx, target.yaw);
                return;
            }
            REQ_STEP => {
                self.run(ctx, &[5]);
                return;
            }
            REQ_TAKEOFF => {
                // MHF-Z `sub_8107D39A` (`2:11`): starts grounded on `21`, lifts `10.0/tick` ONLY during `22`!
                self.run(ctx, &[21, 22, 23, 8]);
                return;
            }
            REQ_AIR_TURN => {
                // 8107D694 -> 2:6, 2:13, 2:12. 8168C518 measures the reverse vector.
                let d = Target::current(ctx).map_or(0, |t| t.yaw.units().wrapping_sub(ctx.yaw()));
                let a = (d as i16).unsigned_abs();
                let clip = if a < 3641 { 8 } else if a >= 16384 { 14 }
                    else if d < 32768 { 16 } else { 15 };
                self.begin(ctx, clip, 0);
                return;
            }
            38 => {
                if let Some(t) = Target::current(ctx) {
                    self.face(ctx, t.yaw);
                } else {
                    self.land(ctx);
                }
                return;
            }
            REQ_LAND => {
                self.land(ctx);
                return;
            }
            // Signature `3:4` Grab-and-Drop (`sub_8107DAA4`):
            // Stage 0: grounded `clip 158` rockets straight into the storm clouds (`b2.y -> 11,019`).
            // Stage 1: hidden in clouds (`hidden_in_sky = true`) while 8 Egyurasu swoop across arena up to 600 GU frames.
            // Stage 2: un-hide at `WP1` (`yaw = 0x2000`) or `WP3` (`yaw = 0xE000`) at `+5957.76`, 4 loops of `clip 8` braking parabola.
            // Stage 3: `clip 164 -> clip 173` touch-down and 180° turnaround!
            4 => {
                self.hidden_in_sky = false;
                self.flight.grab_stage = 0;
                self.flight.grab_timer = 0.0;
                self.flight.grab_dispatched = 0;
                self.flight.descent_ticks = 0.0;
                self.flight.passes = 0;
                self.flight.ground = ctx
                    .character()
                    .floor_at(ctx.simulation_position())
                    .unwrap_or_else(|| ctx.ground_height());
                self.flight.grab_wp = if (unsafe { random_u32() } & 1) == 0 { 1 } else { 3 };
                native::set_airborne_terrain_skip(ctx.actor_address(), false);
                self.run(ctx, &[158]);
                return;
            }
            _ => {}
        }

        if matches!(id, 31 | 32) {
            self.flight.remaining = Target::current(ctx).map_or(0.0, |t| t.distance);
            self.flight.pounce_yaw = ctx.yaw();
        }

        let seq: &'static [u16] = match id {
            1 => &[148],
            2 | 3 => &[162, 33],
            5 => &[154],
            6 => &[156],
            7 => &[149],
            8 => &[166, 167, 168, 170],
            9 => &[151],
            10 => &[152, 153], // `sub_8107E406`: `152` ascent FIRST, `153` dive slam SECOND!
            11 => &[163],
            12 => &[159, 174], // 8107EC46 -> case 6
            13 => &[160],
            14 => &[161],
            15 => &[171, 172], // `sub_8107EDDC`: `171` back-leap FIRST, `172` slam SECOND!
            16 => &[156],
            17 => &[188],
            18 => &[191],
            19 => &[189],
            20 => &[190, 33],
            21 => &[192],
            22 | 23 => &[193],
            24 | 29 => &[194],
            25 => &[195],
            26 => &[196],
            27 => &[197],
            28 => &[198, 199],
            30 => &[152, 153],
            31 => &[10, 9, 11], // `sub_8107FA38`: `10 -> 9 -> 11` aerial glide swipe (stays airborne!)
            32 => &[17, 18, 20],
            33 | 34 => &[45],
            35 => &[47],
            36 | 37 => &[49, 50, 51],
            39 | 43 => &[120, 160],
            40 | 41 => &[122],
            42 => &[49, 50, 51], // `sub_81080440`: loops `50` 3 times
            44 => &[120, 166, 167, 168, 170],
            45 => &[120, 152, 153], // 81080DEA inserts the directed ground turn.
            46 => &[120, 151],
            47 => &[57],
            48 => &[58],
            49 => &[60],
            _ => &[1],
        };
        self.run(ctx, seq);
        // Case 0 sends the group once (8107DF0C / 8107EF8E). A slot that
        // finishes its prior flight later must not join a volley out of sync.
        match id {
            5 | 23 => coop::command_group(4, |order| EgyCmd::GustAssist { order }),
            6 | 24 | 29 => coop::command_group(4, |order| EgyCmd::Fireball { order }),
            7 | 25 => coop::command_group(4, |order| EgyCmd::Barrage { order }),
            16 | 19 => coop::command_group(4, |order| EgyCmd::Barrage2 { order }),
            _ => 0,
        };
    }

    // 8107E0FE and 8107E284: one locked displacement vector over 21
    // source updates. Root speed on clip 168 is zero. Only yaw tracks.
    pub(super) fn pounce_step(&mut self,ctx:&mut MonsterContext<'_>,a:f32,b:f32) {
        native::set_airborne_terrain_skip(ctx.actor_address(), (14.0..56.0).contains(&b));
        let keys=(b.min(56.)-a.max(14.)).max(0.);
        if keys>0. {
            self.move_along(ctx,self.flight.glide_speed*keys,self.flight.pounce_yaw);
        }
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

        // 0:4 Waiting on the South Throne Stone (`pt[5]`) for hunter to enter Area 1
        if self.request == REQ_WAIT_INTRO {
            native::set_airborne_terrain_skip(ctx.actor_address(), true);
            set_cutscene_pose(ctx, THRONE_POS, THRONE_YAW);
            if ctx.in_active_area() {
                self.delay += dt;
                if camera::ready() || self.delay >= 24.0 {
                    self.start_opening(ctx);
                    return;
                }
            }
            if done || b >= 8.0 {
                self.submit(ctx, 157, 0, 0);
            }
            return;
        }

        // 6:1 Opening Encounter Intro (`clip 157@0..694 -> 165 -> 12`) + `evcam0026` `member[0]` (`slot 70`)
        if self.request == REQ_OPENING {
            if c == 157 {
                // MHF-Z `sub_81082584`: `THRONE_POS` (`pt[5] = (-16, 0, 3155)`) is set ONCE at `start_opening`
                // so `clip 157`'s authored `+143.3` X root motion seats Guanzorumu squarely atop the South
                // Throne Stone without clipping into the stone pillar, and `clip 165`'s `-159.2` leap lands at `X = 0`!
                native::set_airborne_terrain_skip(ctx.actor_address(), true);
                // 157 and 49..52 use GU keys. LCM 70 is at half their rate.
                // Do not run the camera ahead while Layer 0 is binding.
                self.delay = b * 0.5;
                self.film.try_late_start(ctx, 70, self.delay);
                self.film.advance(self.delay, dt);
                // MHF-Z `0x81082730` (`400.0`) & `0x8108277A` (`420.0`): `order = 0` (`clip 52`), then `order = 1..=3` (`clips 49..51`)!
                let wanted=if b>=420.0 {4u8} else if b>=400.0 {1} else {0};
                if a<520.0 && b>=520.0 {coop::formation_report(c);}
                let sent=self.flight.coop_sent;
                if sent<wanted {
                    // 81082730: slot 3 at 400. 8108277A: slots 0..2 at 420.
                    // Track issued slots independently, including late binds.
                    for order in 0..wanted {
                        let bit=1u8<<order;
                    if self.flight.intro_mask&bit==0 && coop::intro(order) {
                            self.flight.intro_mask|=bit;
                            self.flight.coop_sent+=1;
                        }
                    }
                }
            } else if c == 165 {
                // MHF-Z `0x810826A8` (`176.0`): re-enable floor/wall collision once clear of South wall!
                if b >= 176.0 {
                    native::set_airborne_terrain_skip(ctx.actor_address(), false);
                }
            }
            if done {
                if c == 157 {
                    self.film.stop();
                }
                if let Some((&next, rest)) = self.seq.split_first() {
                    self.seq = rest;
                    self.cut_next = true;
                    state(ctx, |s| s.last_position = None);
                    self.begin(ctx, next, 0);
                } else {
                    native::set_airborne_terrain_skip(ctx.actor_address(), false);
                    self.intro_done = true;
                    self.engaged = true;
                    // Brief initial cooldown (~7s) after Throne Stone landing so Guanzorumu showcases normal Phase 1
                    // ground/breath moves first before summoning the `3:4` Egyurasu grab-and-drop wave.
                    self.grab_cooldown = 420.0;
                    self.cut_next = true;
                    self.idle(ctx);
                }
            }
            return;
        }

        // 6:2 Phase 2 Awakening (`0x8108285A`: `clip 148`, `pt[4]`, `evcam0026` `member[1]` `slot 71`, chains `3:10`)
        if self.request == REQ_AWAKEN {
            if c == 148 {
                // evcam0026/1 is sampled at half the actual 148 key, as for the intro.
                self.delay = b * 0.5;
                if b < 588.0 {
                    self.film.try_late_start(ctx, 71, self.delay);
                    self.film.advance(self.delay, dt);
                } else {
                    self.film.stop();
                }
                // MHF-Z `0x810829BA`: airborne window `[250.0, 300.0]` during awakening ascent
                native::set_airborne_terrain_skip(
                    ctx.actor_address(),
                    (250.0..300.0).contains(&b),
                );
                let sent=self.flight.coop_sent;
                if a<120.0 && b>=120.0 {coop::formation_report(c);}
                if sent<4 && b>=4.0 && b<150.0 {
                    self.flight.coop_sent+=coop::command_group(usize::from(4-sent),|i| EgyCmd::Awaken{order:sent+i});
                }
                // 0x8108294C/52: stage event pair sent at the start of 6:2.
                // 81082A34: 0x43E70000 = 462. 81D96D1E writes actor+3268.
                if self.phase == 0 && (crate::cross(148,a,b,false,462.) || done) {
                    // 81082A4E/54: the awakening clears +AA6 at marker 462.
                    self.phase = 1;
                    ctx.end_enrage();
                }
            }
            if done {
                self.film.stop();
                native::set_airborne_terrain_skip(ctx.actor_address(), false);
                self.phase = 1;
                self.cut_next = true;
                state(ctx, |s| s.last_position = None);
                self.accept(ctx, 10); // Chains directly into `3:10` (`152 -> 153`)!
            }
            return;
        }

        // 2:15 Landing descent
        if self.request == REQ_LAND && c == 8 {
            self.descend_step(ctx, dt, done);
            return;
        }

        // Idle wait before next AI selection
        if matches!(self.request, REQ_IDLE | REQ_COMBAT_IDLE) {
            if self.delay > 0.0 {
                self.delay = (self.delay - dt).max(0.0);
                if done && c == 1 {
                    self.restart_loop(ctx);
                }
                return;
            }
            if ctx.in_active_area() {
                self.choose(ctx);
            } else if done && c == 1 {
                self.restart_loop(ctx);
            }
            return;
        }

        // Turning logic (`1:4` ground turn / `2:14` air turn / `0x816933A4` per-clip yaw curves)
        let window = |lo: f32, hi: f32| (b.min(hi) - a.max(lo)).max(0.0);
        let heading = Angle::from_units(ctx.yaw());
        if let Some(goal) = self.turn {
            // 824AD1BC / 1D8 / 1F4. Consume only keys actually played.
            let (lo, hi, arc) = match c {
                59 | 60 => (40.0, 90.0, 16384.0),
                6 | 7 => (8.0, 46.0, 32768.0),
                _ => (8.0, 46.0, 16384.0),
            };
            let units = |t: f32| ((t.clamp(lo, hi) - lo) * arc / (hi - lo)) as u16;
            let facing = heading.step_toward(goal, units(b).saturating_sub(units(a)));
            ctx.set_yaw(facing);
            if done {
                self.turn = None;
                let diff = (goal.units().wrapping_sub(facing.units()) as i16).unsigned_abs();
                // 816A378E accepts a residual smaller than one source tick.
                if diff >= (arc * 2.0 / (hi - lo)) as u16 {
                    self.face(ctx, goal);
                    return;
                }
            }
        } else {
            // Exact MHF-Z `0x816933A4` per-clip root yaw rotation curves verified from `vtable[451 + clip]`
            let rotate = |lo: f32, hi: f32, slope: f32| {
                let at = |t: f32| ((t.clamp(lo, hi) - lo) * slope) as i32;
                at(b) - at(a)
            };
            let change = match c {
                // 8108345C / 8108347A / 81083582. Absolute progress avoids roundoff
                // accumulating on short dt. Air strafe and target correction are separate.
                14 => -rotate(6.0, 54.0, 32768.0 / 48.0),
                15 => -rotate(0.0, 88.0, 16384.0 / 88.0),
                16 => rotate(0.0, 88.0, 16384.0 / 88.0),
                57 => rotate(40.0, 60.0, 819.2),
                58 => -rotate(40.0, 60.0, 819.2),
                163 => -rotate(198.0, 238.0, 409.6) + rotate(508.0, 544.0, 455.1111),
                173 => -rotate(10.0, 62.0, 630.1538),
                174 => rotate(20.0, 64.0, 744.7273),
                _ => 0,
            };
            let heading = if change != 0 {
                let h = heading.offset(change);
                ctx.set_yaw(h);
                h
            } else {
                heading
            };
            // Exact MHF-Z `sub_816A2FEA` target-tracking windows (no artificial circular curving on charges!):
            let track_step = match c {
                5 => 260.0 * window(0.0, b),
                8 if self.request == REQ_TAKEOFF => 273.0 * window(0.0, b),
                8 | 15 | 16 if self.request == REQ_AIR_TURN => 273.0 * window(0.0, b),
                159 if self.request == 12 => 182.0 * window(120.0, b),
                // 8107E650 converts the 2 degree EMD field twice (728 units per source tick).
                174 if self.request == 12 => 364.0 * window(0.0, 70.0),
                175 | 176 if self.request == 12 =>
                    91.0 * window(0.0, 80.0) + 910.0 * window(80.0, 110.0),
                50 if self.request == 42 => 91.0 * window(0.0, if self.flight.passes < 2 { b } else { 46.0 }),
                17 => 91.0 * window(0.0, 90.0),
                18 => 91.0 * window(0.0, b),
                120 => 260.0 * window(120.0, 190.0),
                152 => 182.0 * window(250.0, 424.0),
                153 => 182.0 * window(0.0, 50.0),
                160 => 273.0 * window(40.0, 118.0),
                // 8107E080: 0.3 degrees = 55 angle units per two keys.
                166 => 27.5 * window(0.0, 60.0),
                167 => 27.5 * window(0.0, b),
                168 => 910.0 * window(14.0, 56.0),
                172 => 91.0 * window(12.0, 100.0),
                _ => 0.0,
            };
            if track_step > 0.0
                && let Some(target) = Target::current(ctx)
            {
                ctx.set_yaw(heading.step_toward(target.yaw, track_step as u16));
            }
        }

        if self.request == REQ_AIR_TURN && matches!(c, 15 | 16) {
            // 81083516 / 8108361C: 80 units per source update through key 60.
            let side = if c == 15 { 0x4000 } else { -0x4000 };
            let yaw = Angle::from_units(ctx.yaw()).offset(side).units();
            self.move_along(ctx, 40.0 * window(0.0, 60.0), yaw);
        }

        // Takeoff (`2:11`) altitude lift ONLY during `clip 22`: transitions to `clip 23` at `b >= 14.0`
        // (`b2.y = 853 -> 861`, exact MHF-Z `sub_8173331C` marker instead of `done` at `590`!)
        if self.request == REQ_TAKEOFF && c == 22 {
            let mut p = ctx.simulation_position();
            p[1] += 5.0 * window(0.0, 14.0);
            ctx.set_simulation_position(p);
            if b >= 14.0 {
                self.seq = &[8];
                self.begin(ctx, 23, 0);
                return;
            }
        }

        // 8108054E and 81080516: arm 50 at 106, count crossings of 46.
        if self.request == 42 && c == 49 && b >= 106.0 {
            self.seq = &[51];
            self.begin(ctx, 50, 0);
            return;
        }
        if matches!(self.request, 36 | 37 | 42) && c == 50 && a < 46.0 && b >= 46.0 {
            self.flight.passes += 1;
            if self.request != 42 || self.flight.passes >= 3 {
                self.seq = &[];
                self.begin(ctx, 51, 0);
                return;
            }
        }

        // `3:10` / `3:30` / `3:45` forward aerial dive glide during `clip 153` `[0, 68]` (`sub_8107E406`)
        if matches!(self.request, 10 | 30 | 45) && c == 153 {
            let w = window(0.0, 68.0);
            native::set_airborne_terrain_skip(ctx.actor_address(), b < 70.0);
            if w > 0.0 && self.flight.glide_speed > 0.0 {
                self.move_forward_xz(ctx, self.flight.glide_speed * w);
            }
        }
        if matches!(self.request, 10 | 30 | 45) && c == 152 {
            native::set_airborne_terrain_skip(ctx.actor_address(), b >= 250.0);
        }

        // `3:15` (`171 -> 172`) airborne terrain skip during `172` `[12, 106]`
        if self.request == 15 && c == 172 {
            native::set_airborne_terrain_skip(ctx.actor_address(), (12.0..106.0).contains(&b));
        }

        // 8107FA38: captured heading, EMD speed per 30 Hz tick. Clip 10
        // starts at key 30, 9 consumes the balance, 11 coasts through key 30.
        if self.request == 31 {
            let keys = match c {
                10 => window(30.0, b),
                9 => window(0.0, b),
                11 => window(0.0, 30.0),
                _ => 0.0,
            };
            let step = keys * EMD[10].floats[0] * 0.5;
            if step > 0.0 {
                self.move_along(ctx, step, self.flight.pounce_yaw);
                self.flight.remaining -= step;
            }
            if c == 9 && b > a && self.flight.remaining <= 0.0 {
                self.seq = &[];
                self.begin(ctx, 11, 0);
                return;
            }
        }

        // 8107FC28 / 816A30A0: consume animation-local forward travel,
        // including the first segment. GU already applies this root to the actor.
        if self.request == 32 && matches!(c, 17 | 18) && b > a {
            let end = if c == 17 { b.min(90.0) } else { b };
            self.flight.remaining -= native::forward_travel(ctx, a, end);
            if c == 17 && b >= 90.0 {
                self.seq = &[20];
                self.begin(ctx, 18, 0);
                return;
            }
            if c == 18 && self.flight.remaining <= 0.0 {
                self.run(ctx, &[20]);
                return;
            }
        }

        // Signature `3:4` Grab-and-Drop (`sub_8107DAA4`).
        if self.request == 4 {
            // Advance 600-GU-frame (300-tick) wave timer & dispatch all 8 staggered Egyurasu swoops!
            if self.flight.grab_stage <= 1 {
                self.flight.grab_timer += dt;
                // 8107DAA4: +788 is compared to EMD[131+i].shorts[0] once.
                // The same i selects both the actor and the route (not the dispatch order).
                for slot in 0..8 {
                    let bit = 1u8 << slot;
                    let trigger = f32::from(EMD[131 + slot].shorts[0]) * 2.0;
                    if self.flight.grab_dispatched & bit == 0 && self.flight.grab_timer >= trigger
                        && coop::command_slot(slot, EgyCmd::GrabSwoop { route: slot as u8 }) {
                        self.flight.grab_dispatched |= bit;
                    }
                }
            }

            match self.flight.grab_stage {
                // Stage 0: `clip 158` grounded base (`b2.y` rockets straight into the storm clouds!)
                0 => {
                    native::set_airborne_terrain_skip(ctx.actor_address(), b >= 140.0);
                    if done {
                        // `sub_8107DAA4` line 321: `*(actor + 1042) |= 0x100` (hide in sky!)
                        self.flight.grab_stage = 1;
                        self.hidden_in_sky = true;
                        self.flight.airborne = true;
                        let mut p = ctx.simulation_position();
                        p[1] = self.flight.ground + 5957.76;
                        ctx.set_simulation_position(p);
                        state(ctx, |s| s.last_position = None);
                    }
                    return;
                }
                // Stage 1: Hidden in the clouds while the 8 Egyurasu swoop across Cloud Viewing Fortress!
                1 => {
                    if self.flight.grab_timer >= 600.0 {
                        // `sub_8107DAA4` lines 326..356: un-hide at `WP1` (`yaw=0x2000`) or `WP3` (`yaw=0xE000`)!
                        self.flight.grab_stage = 2;
                        self.flight.passes = 0;
                        self.flight.descent_ticks = 0.0;
                        let wp = stage439::WAYPOINTS[self.flight.grab_wp];
                        let yaw = if self.flight.grab_wp == 1 {
                            0x2000u16
                        } else {
                            0xE000u16
                        };
                        let start_pos = [wp[0], f32::from_bits(0x3f3a2e8c)*8192., wp[2]];
                        set_cutscene_pose(ctx, start_pos, yaw);
                        native::set_airborne_terrain_skip(ctx.actor_address(), true);
                        self.cut_next = true;
                        self.run(ctx, &[8]);
                        // 8107DAA4 clears the sky flag at the high waypoint.
                        self.hidden_in_sky = false;
                    }
                    return;
                }
                // Stage 2: 4 loops of `clip 8` descending along MHF-Z braking parabola (`vy0 = -93.09056, ay = +0.72727`)!
                2 => {
                    // 8107DAA4 case 2, 8183EB3A zeroes X/Z. MOT 8 has
                    // no locomotion and vtable[459] is nullsub_555. Only
                    // clip 164 brings the actor inward, with its own root.
                    self.flight.descent_ticks+=dt*0.5;
                    let t=self.flight.descent_ticks;
                    let mut p=stage439::WAYPOINTS[self.flight.grab_wp];
                    let yaw=if self.flight.grab_wp==1 {0x2000} else {0xe000};
                    // 8183E8D0 adds acceleration before each translation.
                    let n=t as u32 as f32;
                    let sum=(n+1.)*(0.5*n+(t-n));
                    p[1]=f32::from_bits(0x3f3a2e8c)*(8192.-128.*t+sum);
                    ctx.set_yaw(Angle::from_units(yaw));
                    sync_boundary(ctx,p);
                    unsafe {crate::frontier_reaction::align_render_root(ctx.actor_address(),p);}
                    if done {
                        self.flight.passes += 1;
                        if self.flight.passes>=4 {
                            self.hidden_in_sky=false;
                            self.flight.grab_stage=3;
                            let cur_p=ctx.simulation_position();
                            // The waypoints are outside playable collision. Use
                            // the arena plane, not scenery beneath the cloud deck.
                            self.flight.descent_ticks=0.;
                            self.flight.touch_height=cur_p[1];
                            self.cut_next = true;
                            state(ctx, |s| s.last_position = None);
                            self.run(ctx, &[164, 173]);
                        } else {
                            self.restart_loop(ctx);
                        }
                    }
                    return;
                }
                // Stage 3: `clip 164 -> clip 173` touch-down skim & `-0x8000` turnaround
                _ => {
                    if c==164 {
                        let mut p=ctx.simulation_position();
                        // 8107DAA4 sets vy=(floor-altitude)/39 and advances
                        // 8183E8D0 once per scene tick, independent of rage.
                        self.flight.descent_ticks+=dt*0.5;
                        let u=self.flight.descent_ticks/39.;
                        p[1]=self.flight.touch_height+(self.flight.ground-self.flight.touch_height)*u;
                        ctx.set_simulation_position(p);
                        unsafe {crate::frontier_reaction::align_render_root(ctx.actor_address(),p);}
                    }
                    if self.flight.airborne && (c==173 || (c==164 && done)) {
                        self.flight.airborne=false;
                        native::set_airborne_terrain_skip(ctx.actor_address(),false);
                    }
                    if done && self.seq.is_empty() {
                        self.grab_cooldown = 1800.0;
                    }
                }
            }
        }

        // 8107E102: the body turns while the translation vector stays fixed.


        // 8107E610: case 6 hands off at key 70. Case 2's clip 8 and +450 lift
        // are not on the path from case 1. J2 height is 1000 on both sides.
        if self.request == 12 {
            if c == 174 {
                native::set_airborne_terrain_skip(ctx.actor_address(), b >= 6.0);
                if b >= 70.0 {
                    let mut pos = ctx.simulation_position();
                    pos[1] = ctx.character().floor_at(pos).unwrap_or(self.flight.ground);
                    ctx.set_simulation_position(pos);
                    self.flight.airborne = false;
                    let distance = Target::current(ctx).map_or(0.0, |t| t.distance);
                    let near = distance <= EMD[159].floats[0];
                    self.flight.glide_speed = if near { distance.min(EMD[176].floats[0]) / 20.0 } else { 0.0 };
                    if !self.dive_reported {
                        self.dive_reported = true;
                        forge::log::prelude::info!("em240 dive 174 key={} distance={} next={} pos={:?}",
                            b, distance, if near {176} else {175}, pos);
                    }
                    self.cut_next = true;
                    self.run(ctx, if near { &[176] } else { &[175] });
                    return;
                }
            } else if c == 176 {
                native::set_airborne_terrain_skip(ctx.actor_address(), b < 130.0);
                self.move_forward_xz(ctx, self.flight.glide_speed * window(110.0, 130.0));
            } else if c == 175 {
                native::set_airborne_terrain_skip(ctx.actor_address(), b < 140.0);
            }
        }

        // Loopable mid-sequence clips (`3:32` charge `18`, `3:8/44` roar-run `167`, `3:42` `50` x3, `3:31` `9`)
        if done {
            let need_more_loops = match (self.request, c) {
                (32, 18) => self.flight.remaining > 0.0,
                (8 | 44 | REQ_ROAR_85, 167) => {
                    // MOT 167 loops from 0 to 158. Its full local LMT delta is Z=764.125.
                    self.flight.remaining -= 764.125;
                    self.flight.remaining > 0.0 && Target::current(ctx)
                        .is_some_and(|t| t.distance > EMD[166].floats[1])
                }
                (42, 50) => self.flight.passes < 3,
                (31, 9) => self.flight.remaining > 0.0,
                _ => false,
            };
            if need_more_loops {
                self.restart_loop(ctx);
                return;
            }
        }

        if !done {
            return;
        }

        // Exact MHF-Z end-of-clip transitions (`2:11` `21 -> 22` lift, `3:10` `152 -> 153` glide,
        // and 122/120 yaw commits).
        match (self.request, c) {
            (8 | 44 | REQ_ROAR_85, 166) => {
                self.flight.remaining = EMD[166].floats[0];
            }
            (8 | 44 | REQ_ROAR_85, 167) => {
                // 8107E29C: capture bearing once, distribute distance over 21 source updates.
                let (yaw, distance) = Target::current(ctx)
                    .map_or((ctx.yaw(), 0.0), |t| (t.yaw.units(), t.distance));
                self.flight.pounce_yaw = yaw;
                self.flight.glide_speed = distance.min(EMD[166].floats[2]) / 42.0;
            }
            (REQ_TAKEOFF, 21) => {
                self.lift(ctx, 10.0);
            }
            (REQ_TAKEOFF, 23) => {
                // MHF-Z `sub_8107D39A`: `vtable[+2680](a1, 8, 0, 28)` (`clip 8` at `frame 28` has `b2.y = 641` matching `23` end `640`!)
                self.seq = &[];
                self.begin(ctx, 8, 28);
                return;
            }
            (10 | 30 | 45, 152) => {
                let dist = Target::current(ctx)
                    .map_or(0.0, |t| (t.distance - 280.0).clamp(0.0, 2200.0));
                self.flight.glide_speed = dist / 68.0;
            }
            _ => {}
        }

        if c == 122 {
            ctx.set_yaw(Angle::from_units(ctx.yaw()).offset(0x8000));
            self.cut_next = true;
            state(ctx, |s| s.last_position = None);
        } else if c == 120 {
            ctx.set_yaw(Angle::from_units(ctx.yaw()).offset(0x4000));
            self.cut_next = true;
            state(ctx, |s| s.last_position = None);
            // 810806D2 / 81080B42 / 81080DEA / 81080F7C use the
            // short turn table before resuming the remaining attack.
            if matches!(self.request, 43..=46) && let Some(t) = Target::current(ctx) {
                self.face(ctx, t.yaw);
                return;
            }
        }

        // Advance to next clip in `self.seq`
        if let Some((&next, rest)) = self.seq.split_first() {
            self.seq = rest;
            self.begin(ctx, next, 0);
            return;
        }

        // End of sequence: if in a macro (`self.script` has more steps, e.g. `2:11 -> 2:14 -> 3:38 -> 2:15`),
        // immediately pull next macro instruction!
        if !self.script.program.is_empty() {
            self.choose(ctx);
            return;
        }
        self.idle(ctx);
    }

    pub(super) fn restart_loop(&mut self, ctx: &mut MonsterContext<'_>) {
        self.volley.reset_clip_stamp();
        let start = data::MOT[self.clip as usize].2;
        if self.wrapped && ctx.character().motion_frame().next == start as f32 {
            self.previous = start as f32;
            return;
        }
        self.submit(ctx, self.clip, u32::from(start), 0);
    }

    // --- Group 10 GU Reactions (Flinch / Stagger / Air Crash / KO / Para / Sleep / Tail Cut) ---

    pub(super) fn react(&mut self, ctx: &mut MonsterContext<'_>, slot: u8) {
        let airborne = self.flight.airborne;
        self.hidden_in_sky = false;
        self.flight = Default::default();
        native::set_airborne_terrain_skip(ctx.actor_address(), false);
        self.control_duration = ctx.ailment_frames();
        self.falling_reaction = None;

        let part = ctx.break_reaction_part();
        let count = state(ctx, |s| s.parts.get(part as usize).copied().unwrap_or(0))
            .max(ctx.part_break_state(part));

        // Tail sever (part 6, J47)
        if matches!(slot, 114..=117) && part == TAIL_PART && release_tail(ctx) {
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
                self.falling_reaction = Some(if part == 0 { 8 } else { 4 });
                self.flight.speed = -50.0;
                &[103, 104, 105, 106]
            }
            _ => match part {
                0 => &[111, 105, 106],
                1..=5 if self.phase >= 1 && count >= 2 => &[101],
                _ => &[100],
            },
        };
        self.run(ctx, seq);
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
            let turn = |t: f32| ((t.clamp(76.0, 142.0) - 76.0) * 496.0) as i32;
            ctx.set_yaw(Angle::from_units(ctx.yaw()).offset(turn(from) - turn(to)));
        }
        if c == 103 {
            let mut p = ctx.simulation_position();
            let ground = ctx
                .character()
                .floor_at(p)
                .unwrap_or_else(|| ctx.ground_height());
            let v = self.flight.speed;
            let disp = |t: f32| {
                let n = t as u32 as f32;
                v * t - 10.0 * (n * (n - 1.0) * 0.5 + n * (t - n))
            };
            let prev = self.flight.descent_ticks;
            self.flight.descent_ticks += dt * 0.5;
            p[1] = (p[1] + disp(self.flight.descent_ticks) - disp(prev)).max(ground);
            ctx.set_simulation_position(p);
            if p[1] > ground {
                if done {
                    self.restart_loop(ctx);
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
                if ctx.locally_owned() && ctx.ailment_frames() <= 0.0 {
                    change(ctx, 69);
                } else if done {
                    self.restart_loop(ctx);
                }
                return;
            }
            (32, 111) if done => {
                if ctx.locally_owned() {
                    ctx.set_ailment_frames(self.control_duration);
                }
            }
            (31, 108) | (32, 105) => {
                if ctx.ailment_frames() > 0.0 {
                    if done {
                        self.restart_loop(ctx);
                    }
                    return;
                }
                if ctx.locally_owned() {
                    ctx.finish_timed_ailment();
                }
            }
            _ if !done && c != 103 => return,
            _ => {}
        }
        if let Some((&next, rest)) = self.seq.split_first() {
            self.seq = rest;
            let first = if c == 111 && next == 105 && slot != 32 {
                24
            } else {
                0
            };
            self.begin(ctx, next, first);
        } else {
            self.falling_reaction = None;
            ctx.schedule_emc();
        }
    }
}

fn release_tail(ctx: &mut MonsterContext<'_>) -> bool {
    if !ctx.locally_owned()
        || ctx.tail_detached()
        || !ctx.part_break_stage(TAIL_PART).is_some_and(|n| n > 0)
    {
        return false;
    }
    let Some(m) = ctx.character().joint_transform(TAIL_JOINT.into()) else {
        return false;
    };
    // J47 cut plane, GU option child. GU projects the landing.
    let yaw = mhgu_sdk::geometry::Bearing::between_xz((0., 0.), (-m[10], m[8]))
        .yaw
        .offset(0x4000);
    let [dx, _, dz] = TAIL_CARVE_OFFSET.map(f32::from);
    let [sx, _, sz] = ctx.character().scale();
    let p = mhgu_sdk::geometry::world_offset([m[12], m[13], m[14]], yaw, [sx * dx, 0., sz * dz]);
    ctx.detach_tail(TAIL_JOINT, p)
}

include!("normal_ai.rs");

pub(super) fn sync_boundary(ctx:&mut MonsterContext<'_>,p:[f32;3]) {
    if !ctx.locally_owned() || !p.iter().all(|v|v.is_finite()) {return;}
    ctx.set_simulation_position(p);
    let actor=ctx.actor_address();
    unsafe {
        let st=status(ctx);
        if st!=0 {*(st as *mut [f32;3])=p;}
        *((actor+4976) as *mut [f32;3])=p;
        *((actor+64) as *mut [f32;3])=p;
    }
}
