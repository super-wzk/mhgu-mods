#![no_std]
extern crate alloc;
mod config;
mod data;
mod fx;
mod hc;
mod objects;
mod wind;
use alloc::vec::Vec;
use core::sync::atomic::{AtomicBool, AtomicU32, Ordering};
use mhgu_sdk::{
    combat::collision::hurt::MonsterSpawn,
    geometry::Angle,
    monster::{
        ActionId, MonsterKind,
        context::MonsterContext as Ctx,
        direction::AttackDirection,
        species::{self, ResourceSource, SpeciesDefinition, SpeciesName},
    },
    sync::Shared,
};
use objects::Objects;
const HOST: MonsterKind = MonsterKind(24);

// DFBA68 publishes 1 during execution. Keep ownership in Instance.action,
// not in a made-up game phase visible to other monster consumers.
const PHASE: u8 = 1;
type Point = [f32; 3];
// One Frontier update spans two GU scene frames. Motion2 already runs
// in samples, whereas independent Frontier objects count updates.
const FRAMES_PER_TICK: f32 = 2.;
fn object_ticks() -> f32 {
    mhgu_sdk::combat::collision::scene_frames() / FRAMES_PER_TICK
}
// B0870 applies GU's actor and rage multipliers to this relative rate.
// 81C36A5C sets +2848 to 0.5 during the charge and restores 1 at 100.
fn clip_rate(code: u8, sample: f32) -> f32 {
    if code == 80 && sample < 100. { 0.5 } else { 1. }
}
// 8269167C + 12*clip, entry +6, exit +7. 81695980/817315F8 select
// the new entry or previous exit. GU 53A1DC adds 2 to positive inputs
// before applying the live rate. Values here are AFF40 arguments.
fn clip_blend(previous: Option<u8>, next: u8) -> f32 {
    // GU retargeting: use the existing 31->32 / 59->60 pose transition
    // for dissimilar endpoints. Never seek into an attack to close a gap.
    // 52@60 restarts and 57@110 changes clips before reaching the end.
    match (previous, next) {
        (_, 32)
        | (Some(7..=9), 36)
        | (Some(27), 81)
        | (Some(52), 52)
        | (Some(57), 58) => return 12.,
        // 23 is the continuous run loop. Repeated attacks (51, 55,
        // 56, or another decision) need their entry fade on GU.
        (Some(23), 23) => return 0.,
        _ => {}
    }
    let duration: u8 = match next {
        22 | 27 => 0,
        23 if previous == Some(22) => 0,
        // 3:46 explicitly passes 2 at 81C371E0 and 81C37F00.
        // The automatic exit values (4 and 6) are not used here.
        2 | 30 => 2,
        18 => 4,
        58 => 8,
        85 | 86 => 8,
        82 | 84 => 6,
        31 | 33 | 80 | 83 => match previous {
            Some(41 | 82) => 0,
            Some(9 | 46) => 4,
            Some(80 | 84) => 8,
            Some(83 | 85 | 86) => 10,
            _ => 2, // pivot exit or existing GU host transition
        },
        _ => 2,
    };
    if duration < 2 {
        0.
    } else {
        FRAMES_PER_TICK * f32::from(duration / 2 + 1)
    }
}
fn base() -> u32 {
    forge::mem::text_addr()
}
// All calls below run on the game thread with a live GU actor or SDK object.
fn read<T: Copy>(p: u32, o: u32) -> T {
    unsafe { ((p + o) as *const T).read_unaligned() }
}
fn write<T: Copy>(p: u32, o: u32, x: T) {
    unsafe { ((p + o) as *mut T).write_unaligned(x) }
}
fn ptr(p: u32, o: u32) -> u32 {
    if p == 0 { 0 } else { read(p, o) }
}
fn original(a: u32, rva: u32) -> u32 {
    let call: unsafe extern "C" fn(u32) -> u32 = unsafe { core::mem::transmute(base() + rva) };
    unsafe { call(a) }
}
fn mode(a: u32, m: u32) {
    let call: unsafe extern "C" fn(u32, u32) = unsafe { core::mem::transmute(base() + 0xbc8b0) };
    unsafe { call(a, m) }
}
fn quest() -> u32 {
    ptr(ptr(ptr(base(), 0x188ad90), 164), 8)
}
fn identity(c: &Ctx) -> bool {
    let b = config::get();
    c.kind() == MonsterKind(b.species)
        && u16::from_le_bytes([c.base_kind(), c.sub_kind()]) == b.species
        && quest() == b.quest
        && b.quest != 0
}
// Internal segment of 17, not an additional attack or selection.
const LAND_AIR: u8 = u8::MAX;
const LAND_GROUND_START: u32 = 62;
fn motion(code: u8) -> (u16, u32) {
    // FZ 7/8/9 and 31 share their poses with GU Motion0 14/12/13 and 2.
    match code {
        LAND_AIR => return (0x107, 61),
        7 => return (14, 59),
        8 => return (12, 93),
        9 => return (13, 93),
        31 => return (2, 143),
        _ => {}
    }
    let &(_, id, n) = data::CLIPS.iter().find(|&&(k, _, _)| k == code).unwrap();
    (id, n)
}
fn clip(a: u32, code: u8) -> u32 {
    let (id, len) = motion(code);
    // GU 954718..954730 uses bits 8..11 to select the LMT.
    let bank = ptr(a, 0xf04 + 4 * u32::from((id >> 8) & 15));
    if bank == 0 {
        return 0;
    }
    let get: unsafe extern "C" fn(u32, u32) -> u32 =
        unsafe { core::mem::transmute(base() + 0xb49e54) };
    let p = unsafe { get(bank, u32::from(id & 255)) };
    let looping = if code == 31 { 0 } else { u32::MAX };
    if p != 0 && read::<[u32; 3]>(p, 4) == [53, len, looping] {
        p
    } else {
        0
    }
}
fn channel(a: u32, code: u8) -> bool {
    let (id, len) = motion(code);
    read::<u16>(a, 0x4b4) == id && read::<f32>(a, 0x504) == (len - 1) as f32
}
struct Action {
    queue: Vec<u8>,
    cast: objects::Cast,
    macro_id: u8,
    pivot: u16,
    motion0: u32,
    motion1: u32,
    face: u16,
    root_hit: Option<u32>,
    distance: f32,
    origin: Point,
    req: ActionId,
    code: u8,
    hits: Vec<u32>,
    trace: bool,
    serial: u16,
    model: u32,
    bank: u32,
    events: u32,
    last: f32,
    airborne: bool,
    float_y: f32,
    turn_rest: f32,
    area: u8,
    speed: f32,
}
impl Action {
    fn altitude(&mut self, a: u32, r: u32, up: bool) {
        if up == self.airborne {
            return;
        }
        if up {
            self.float_y = read(r, 460);
            mode(a, 3);
            // BF808 loads an extra hover offset consumed at A5EB4.
            // Joint 2 already supplies the lift. Keep the simulation root
            // on the floor (BF340, mode 3). GU owns the per-update +5BC
            // flag, cleared at A528C even when this action is still live.
            write(r, 460, 0f32);
        } else if read::<u8>(r, 442) == 3 {
            write(r, 460, self.float_y);
            mode(a, 0); // GU restores simulation Y from status +5B4
        }
        self.airborne = up;
    }
    fn release(&mut self, c: &mut Ctx, r: u32) {
        let a = c.actor_address();
        self.altitude(a, r, false);
        self.cancel(c);
        if read::<f32>(r, 920) == clip_rate(self.code, self.last)
            && (channel(a, self.code)
                || (read::<u16>(a, 0x73e8) == self.serial
                    && c.current_action() == self.req
                    && read::<u8>(r, 417) == PHASE))
        {
            c.set_motion_speed(self.speed)
        }
        fx::stop_action(a);
    }
    fn tick(&mut self, c: &mut Ctx, r: u32, objects: &mut Objects) -> bool {
        let a = c.actor_address();
        let ended = c.character().motion_ended();
        let now = if ended {
            (motion(self.code).1 - 1) as f32
        } else {
            c.character().motion_sample()
        };
        let prev = self.last;
        if now <= prev {
            return ended;
        }
        self.last = now;
        if self.code != 84 {
            self.extra(c, prev, now, objects);
            // Combat landing 2:14, 81C39806..9828. The rest of 17
            // lowers the wings to the out-of-combat idle.
            if matches!(self.code, 21..=23) {
                // 816A30A4 uses source motion delta Z, even at a wall.
                let z = data::RUN_Z[(self.code - 21) as usize];
                let sample = |t: f32| {
                    let i = (t as usize).min(z.len() - 1);
                    z[i] + (z[(i + 1).min(z.len() - 1)] - z[i]) * (t - i as f32)
                };
                self.distance -= sample(now) - sample(prev);
                if self.distance <= 0. {
                    self.queue.truncate(1); // stop on 24
                    return true;
                }
                if self.code == 23 && ended {
                    self.queue.push(23)
                }
            }
            return ended
                || match self.code {
                    17 => now >= 146.,
                    59 => now >= 120.,
                    49 => now >= 40.,
                    51 => self.queue.last() == Some(&45) && now >= 46.,
                    52 => self.queue.last() == Some(&52) && now >= 60.,
                    57 => now >= 110.,
                    _ => false,
                };
        }
        let crosses = |t: f32| prev < t && t <= now;
        if self.trace && (prev == 0. || crosses(40.) || crosses(100.) || crosses(212.)) {
            let table = ptr(a, 0);
            forge::log::prelude::info!(
                "HC84 start/FX sample={} table={:x} HUD={:x}/{:x}",
                now as i32,
                table,
                ptr(table, 0x3c4),
                ptr(table, 0x340)
            );
        }
        // Only the interval shared with [128,190) can consume turn budget.
        let span = now.min(190.) - prev.max(128.);
        if span > 0.
            && let Some((to, _)) = hc::target(c)
        {
            let budget = self.turn_rest + span * 256.;
            let limit = budget as u16;
            self.turn_rest = budget - limit as f32;
            c.set_yaw(Angle::from_units(c.yaw()).step_toward(to, limit));
        }
        // Merged in source order, including both records at 210.
        for &(t, route, joint) in data::EVENTS {
            if !crosses(t as f32) {
                continue;
            }
            match t {
                98 => fx::ground(c, 3.),
                100 if joint == 0 => self.altitude(a, r, true),
                200 => self.altitude(a, r, false),
                204 => fx::ground(c, 5.),
                212 => objects.fire(c, self.trace),
                _ => fx::motion(c, route, joint),
            }
        }
        ended
    }
}
// GU 70C5C..70CA0 caches the actor's area action record using the FILES
// layout byte. The SDK allocates 137+ for a variant with overrides, while
// resident AAT has just 137 entries. Keep the private FILES row intact.
fn bind_area_action(a: u32) {
    let table = ptr(a, 0x7610);
    if table == 0 || ptr(a, 0x7628) != 0 || read::<u8>(a, 0xb5f6) < 137 {
        return;
    }
    // Same accessor as 70C88. The shared Molten dispatcher passes retail
    // indices through. Do not take a second reference to the resident table.
    let lookup: unsafe extern "C" fn(u32, u32) -> u32 =
        unsafe { core::mem::transmute(base() + 0x69c258) };
    let entry = unsafe { lookup(table, 23) };
    if entry != 0 {
        write(a, 0x7628, entry);
        write(a, 0x7630, read::<u8>(entry, 0xc) as u32);
    }
}

// Bounded opening trace on the game thread. Sample action changes, mode
// changes, and source-time milestones. Never modify the active channel.
#[derive(Default)]
struct Opening {
    lines: u8,
    serial: u16,
    mode: u8,
    milestone: u8,
}
impl Opening {
    fn observe(&mut self, c: &Ctx, r: u32, owned: bool) {
        if self.lines >= 32 || !c.in_active_area() {
            return;
        }
        let a = c.actor_address();
        let serial = read::<u16>(a, 0x73e8);
        let mode = read::<u8>(r, 442);
        let sample = c.character().motion_sample() as u32;
        let milestone = (sample / 120).min(3) as u8;
        if self.lines != 0
            && serial == self.serial
            && mode == self.mode
            && milestone <= self.milestone
        {
            return;
        }
        if self.lines == 0 {
            let entry = ptr(ptr(ptr(a, 0x72f4), 0), 0);
            if entry != 0 {
                forge::log::prelude::info!(
                    "HC84 selector sub={} case={}",
                    c.sub_kind(),
                    read::<u8>(entry, 4)
                );
            }
        }
        self.lines += 1;
        self.serial = serial;
        self.mode = mode;
        self.milestone = milestone;
        forge::log::prelude::info!(
            "HC84 polar {} area={} local={} AAT={} type={} emc={}:{} req={}:{} seq={} phase={} motion={:x}@{} mode={} y={} floor={} own84={} combat={} hunter={}",
            self.lines,
            c.character().area(),
            c.locally_owned() as u8,
            (ptr(a, 0x7628) != 0) as u8,
            ptr(a, 0x7630),
            c.emc_table(),
            c.emc_state(),
            read::<u8>(a, 0x73e0),
            read::<u8>(a, 0x73e1),
            serial,
            read::<u8>(r, 417),
            read::<u16>(a, 0x4b4),
            sample,
            mode,
            c.character().position()[1] as i32,
            c.ground_height() as i32,
            owned as u8,
            read::<u8>(r, 0x2c0),
            c.primary_hunter().unwrap_or(255)
        );
    }
}
// Both entry requests dispatch to DF6EF8 with r2=0. They differ in
// phase 3 (ordinary end vs. the native early roar transition). A new
// request between 102 and 107 must not restart the descent from 102.
#[derive(Clone, Copy)]
struct Descent {
    serial: u16,
    area: u8,
    model: u32,
    bank: u32,
}
struct Instance {
    descent: Option<Descent>,
    roar_entry: Option<(u16, f32)>,
    recovery_blend: f32,
    no_blend_next: bool,
    opening: Opening,
    actor: u32,
    record: u32,
    spawn: MonsterSpawn,
    table: u32,
    count: u32,
    seen: u32,
    traced_walk: bool,
    traced_jump: bool,
    rolled: Option<(u16, ActionId)>,
    armor: hc::Armor,
    action: Option<Action>,
    objects: Objects,
}
static INSTANCES: Shared<Vec<Instance>> = Shared::new(Vec::new());
fn take(a: u32) -> Option<Instance> {
    INSTANCES.with(|v| {
        v.iter()
            .position(|i| i.actor == a)
            .map(|ix| v.swap_remove(ix))
    })
}
fn put(s: Instance) {
    INSTANCES.with(|v| v.push(s))
}
static BGM_OWNER: AtomicU32 = AtomicU32::new(0);
extern "C" fn select_bgm(_: u16) -> u32 {
    if BGM_OWNER.load(Ordering::Relaxed) == 0 {
        mhgu_sdk::sound::bgm::NO_OVERRIDE
    } else {
        24
    }
}
fn dispose(a: u32) {
    let _ = BGM_OWNER.compare_exchange(a, 0, Ordering::Relaxed, Ordering::Relaxed);
    if let Some(mut s) = take(a) {
        if let Some(mut c) = unsafe { Ctx::from_raw(a) } {
            if let Some(action) = s.action.as_mut() {
                action.cancel(&mut c)
            }
            s.objects.clear(&mut c)
        }
        fx::stop_all(a);
    }
}
extern "C" fn destroy(a: u32) -> u32 {
    dispose(a);
    original(a, 0xdf20e8)
}
extern "C" fn delete(a: u32) -> u32 {
    dispose(a);
    original(a, 0xdf20ec)
}
// 61A92C calls slot 241 and C09C4 tail-dispatches to 208, retaining
// the very same LR. Preserve both retail functions. The SDK getDTI
// reads table[-3]; the two words immediately before slot 0 are C++ ABI.
// Build once on the creation thread, publish only the finished table.
const NATIVE_TABLE: u32 = 0x17ba7a8;
const SLOTS: usize = 286;
static mut PRIVATE: [u32; SLOTS + 3] = [0; SLOTS + 3];
static TABLE_READY: AtomicBool = AtomicBool::new(false);
fn instance_table(sdk: u32) -> u32 {
    let start = core::ptr::addr_of_mut!(PRIVATE).cast::<u32>();
    let table = start as u32 + 12;
    if !TABLE_READY.load(Ordering::Acquire) {
        unsafe {
            core::ptr::copy_nonoverlapping((sdk - 12) as *const u32, start, 3);
            core::ptr::copy_nonoverlapping(
                (base() + NATIVE_TABLE) as *const u32,
                start.add(3),
                SLOTS,
            );
        }
        write(table, 5 * 4, ptr(sdk, 5 * 4));
        write(table, 0, destroy as *const () as u32);
        write(table, 4, delete as *const () as u32);
        write(table, 125 * 4, slot125 as *const () as u32);
        TABLE_READY.store(true, Ordering::Release);
    }
    table
}
extern "C" fn created(c: &mut Ctx) {
    if !identity(c) {
        return;
    }
    let a = c.actor_address();
    let v = ptr(a, 0);
    if v == 0 || v == base() + 0x17ba7a8 || ptr(v, 20) == 0 || ptr(v, 20) == base() + 0xe005d4 {
        return;
    }
    // Keep the SDK factory table untouched for constructors and other actors.
    let slots = [
        (0, 0xdf20e8, destroy as *const () as u32),
        (1, 0xdf20ec, delete as *const () as u32),
        (125, 0xdff868, slot125 as *const () as u32),
    ];
    for (slot, rva, target) in slots {
        let p = ptr(v, slot * 4);
        if p != base() + rva && p != target {
            return;
        }
    }
    dispose(a);
    bind_area_action(a);
    forge::log::prelude::info!(
        "HC84 polar init layout={} resident={} AAT={}",
        read::<u8>(a, 0xb5f6),
        (ptr(a, 0x7610) != 0) as u8,
        (ptr(a, 0x7628) != 0) as u8
    );
    if !fx::prepare() {
        return;
    }
    objects::preload();
    let table = instance_table(v);
    forge::log::prelude::info!(
        "HC84 actor={:x} sdk={:x} private={:x} HUD={:x}/{:x} -> {:x}/{:x}",
        a,
        v,
        table,
        ptr(v, 0x3c4),
        ptr(v, 0x340),
        ptr(table, 0x3c4),
        ptr(table, 0x340)
    );
    write(a, 0, table);
    put(Instance {
        opening: Opening::default(),
        actor: a,
        record: ptr(a, 0x1428),
        spawn: c.spawn(),
        table,
        descent: None,
        roar_entry: None,
        recovery_blend: 0.,
        no_blend_next: false,
        count: 0,
        seen: 0,
        traced_walk: false,
        traced_jump: false,
        rolled: None,
        armor: hc::Armor::default(),
        action: None,
        objects: Objects::default(),
    });
}
enum Route {
    Native,
    Owned,
    Finish,
    Orphan,
}
impl Instance {
    fn continue_descent(&mut self, c: &Ctx, live: bool) {
        let a = self.actor;
        let r = self.record;
        let prev = self.descent.take();
        let req = c.current_action();
        if !live
            || c.emc_table() != 1
            || c.emc_state() != 2
            || (req != ActionId::new(3, 1) && req != ActionId::new(3, 14))
            || read::<u8>(r, 442) != 1
        {
            return;
        }
        let active = Descent {
            serial: read(a, 0x73e8),
            area: c.character().area(),
            model: ptr(a, 0xf0),
            bank: ptr(a, 0xf08),
        };
        self.descent = Some(active);
        let Some(prior) = prev else { return };
        if prior.serial == active.serial
            || prior.area != active.area
            || prior.model != active.model
            || prior.bank != active.bank
            || active.model == 0
            || active.bank == 0
            || read::<u8>(r, 417) != 0
        {
            return;
        }
        let clip = read::<u16>(a, 0x4b4);
        let phase = match (clip, read::<f32>(a, 0x504)) {
            (0x102, 66.) => 1u8,
            (0x107, 60.) => 2u8,
            _ => return,
        };
        // Only resume a real running channel of this entry action; leave
        // velocity, root, sample, floor query and transition to GU.
        if c.character().motion_sample() > 0. && !c.character().motion_ended() {
            write(r, 417, phase);
            if self.opening.lines < 32 {
                forge::log::prelude::info!(
                    "HC84 descent continue {:x}@{} phase={}",
                    clip,
                    c.character().motion_sample() as i32,
                    phase
                );
            }
        }
    }
    fn update(&mut self, c: &mut Ctx, second: bool) -> Route {
        let a = self.actor;
        let r = self.record;
        let recovery_blend = core::mem::take(&mut self.recovery_blend);
        let no_blend_next = core::mem::take(&mut self.no_blend_next);
        if ptr(a, 0x1428) != r || ptr(a, 0) != self.table || c.spawn() != self.spawn {
            let _ = BGM_OWNER.compare_exchange(a, 0, Ordering::Relaxed, Ordering::Relaxed);
            self.descent = None;
            self.objects.clear(c);
            fx::stop_all(a);
            if let Some(mut action) = self.action.take() {
                action.cancel(c)
            }
            return Route::Native;
        }
        let target = identity(c);
        if target && c.health().0 > 0 && c.in_active_area() {
            BGM_OWNER.store(a, Ordering::Relaxed);
        } else {
            let _ = BGM_OWNER.compare_exchange(a, 0, Ordering::Relaxed, Ordering::Relaxed);
        }
        // Resource setup can complete after the SDK creation callback.
        if target && ptr(a, 0x7628) == 0 {
            bind_area_action(a);
        }
        // HC requests and the private action queue belong to the GU controller.
        // set_yaw now applies on every peer, so keep tick and exit turns under live.
        let live = target
            && c.locally_owned()
            && c.health().0 > 0
            && c.in_active_area()
            && matches!(ptr(a, 12) & 7, 1 | 2)
            && c.roster_slot().is_some();
        self.continue_descent(c, live);
        if !live || c.character().area() != self.objects.area {
            self.objects.clear(c);
            fx::stop_all(a);
            self.armor = hc::Armor::default();
            self.objects.area = c.character().area();
        } else if !second {
            self.objects
                .advance(c, self.action.as_ref().map(|a| a.code));
            self.armor
                .update(c, r, self.action.as_ref().map(|x| x.code));
        }
        let req = c.current_action();
        let phase = read::<u8>(r, 417);
        let serial = read::<u16>(a, 0x73e8);
        // DF6EF8 may hand off at 10F@83 in combat. GU 5 starts with
        // folded wings, matching the normal 10F endpoint at 134. Let the
        // existing non-looping channel finish, then enter GU 1:15 once.
        // Never retain an interrupted request or a stalled channel.
        let prior = self.roar_entry.take();
        if live
            && self.action.is_none()
            && phase == 0
            && req == ActionId::new(1, 15)
            && c.emc_table() == 5
            && c.emc_state() == 0
            && read::<u8>(r, 442) == 0
            && read::<u16>(a, 0x4b4) == 0x10f
            && read::<f32>(a, 0x504) == 134.
            && !c.character().motion_ended()
        {
            let t = c.character().motion_sample();
            if t > 0.
                && t < 134.
                && prior
                    .is_none_or(|(seq, last)| seq == serial && (t > last || (second && t == last)))
            {
                self.roar_entry = Some((serial, t));
                return Route::Owned;
            }
        }
        if let Some(mut old) = self.action.take() {
            let same = req == old.req && serial == old.serial && phase == PHASE;
            if same
                && live
                && c.character().area() == old.area
                && old.model == ptr(a, 0xf0)
                && old.bank == ptr(a, 0xf0c)
                && old.motion0 == ptr(a, 0xf04)
                && (old.code != LAND_AIR
                    || (old.motion1 == ptr(a, 0xf08) && read::<u8>(r, 442) == 3))
                && channel(a, old.code)
                && ptr(a, 0x5b0) == old.events
                && c.character().motion_sample().is_finite()
                && (c.character().motion_ended() || c.character().motion_sample() >= old.last)
            {
                if old.tick(c, r, &mut self.objects) {
                    // motion_ended may arrive one update after the final sample.
                    if old.code == 10 {
                        old.branch_air(c)
                    }
                    if let Some(next) = old.queue.pop() {
                        if old.follow(c, r, next) {
                            // A selection can be interrupted during the pivot. Trace
                            // the first actual walk and leap independently of that roll.
                            match next {
                                2 => old.trace = !core::mem::replace(&mut self.traced_walk, true),
                                83 => old.trace = !core::mem::replace(&mut self.traced_jump, true),
                                _ => {}
                            }
                            self.action = Some(old);
                            return Route::Owned;
                        }
                        if ptr(a, 0x1428) != r {
                            return Route::Native;
                        }
                        old.release(c, r);
                        if c.current_action() != old.req
                            || read::<u16>(a, 0x73e8) != old.serial
                            || read::<u8>(r, 417) != PHASE
                        {
                            return Route::Native;
                        }
                        return Route::Orphan;
                    }
                    old.release(c, r);
                    if matches!(old.code, 80..=84 | 86) {
                        let blend = if matches!(old.code, 80 | 83 | 84 | 86) {
                            // Long HC recoveries end in combat stance. Use
                            // +7 into 31 (+6 = 0) before slot 247 selects GU or HC.
                            // No yaw transfer, root correction or idle request.
                            clip_blend(Some(old.code), 31)
                        } else {
                            // 81C38B60 / 81C37FF6 transfer rotation to actor
                            // yaw. Do not blend the baked rotation twice.
                            c.set_yaw(Angle::from_units(c.yaw().wrapping_add(if old.code == 81 {
                                0x8000
                            } else {
                                0x9555
                            })));
                            0.
                        };
                        c.play_clip_blended(motion(31).0, 0, blend);
                        if ptr(a, 0x1428) != r
                            || c.current_action() != req
                            || read::<u16>(a, 0x73e8) != serial
                            || read::<u8>(r, 417) != PHASE
                        {
                            return Route::Native;
                        }
                        self.recovery_blend = blend;
                        self.no_blend_next = matches!(old.code, 81 | 82);
                    }
                    return Route::Finish;
                }
                self.action = Some(old);
                return Route::Owned;
            }
            old.release(c, r);
            // No stale ground completion on interruption. If the action itself
            // wasn't replaced, yield the orphaned request to normal scheduling.
            if same && c.locally_owned() && c.health().0 > 0 {
                return Route::Orphan;
            }
        }
        if phase != 0 {
            return Route::Native;
        }
        let Some((pc, after)) = hc::decision(c) else {
            return Route::Native;
        };
        // This request precedes the entire GU switch. Return to that switch
        // if its movement/ordinary attack is needed, with no artificial breath.
        if !live
            || read::<u8>(r, 0x2c0) == 0
            || !c.character().has_model()
            || read::<u8>(r, 424) & 4 != 0
            || self.rolled == Some((serial, req))
        {
            return Route::Orphan;
        }
        self.rolled = Some((serial, req));
        let Some((mac, attack, face, range)) = hc::choose(c, read(r, 442), self.count < 12) else {
            self.count = self.count.wrapping_add(1);
            return Route::Orphan;
        };
        let (code, queue) = hc::chain(c, mac, attack, face);
        if (attack == 10 && !hc::air_ready(a))
            || queue.iter().any(|&k| ptr(clip(a, k), 0x34) == 0)
            || (matches!(attack, 25 | 80 | 82..=85) && ptr(clip(a, 31), 0x34) == 0)
        {
            return Route::Orphan;
        }
        let header = clip(a, code);
        let events = ptr(header, 0x34);
        if events == 0
            || c.character().joint_transform(3).is_none()
            || c.character().joint_transform(5).is_none()
        {
            return Route::Orphan;
        }
        let every = config::get().every as u32;
        self.count = self.count.wrapping_add(1);
        if every == 0
            || self.count % every != 0
            || !fx::ready()
            || (matches!(attack, 10 | 32 | 46 | 82 | 84) && !objects::ready())
        {
            return Route::Orphan;
        }
        let bank = ptr(a, 0xf0c);
        let motion0 = ptr(a, 0xf04);
        let motion1 = ptr(a, 0xf08);
        let model = ptr(a, 0xf0);
        let speed = read::<f32>(r, 920);
        let flags = ptr(a, 0x1408);
        let old_blend: [u32; 3] = read(r, 0x308);
        let old_mode: [u32; 4] = read(r, 0x900);
        let kind = read::<u8>(r, 0x992);
        write(r, 417, PHASE);
        if code != LAND_AIR {
            mode(a, 0);
        }
        let prior = read::<u16>(a, 0x4b4);
        let exit = data::CLIPS
            .iter()
            .find(|&&(_, id, _)| id == prior && c.character().motion_ended())
            .map(|x| x.0);
        // A5BD0 can replace 31 before its first animation update. Carry
        // the unused fade once, and keep blend=0 after 81/82 yaw transfer
        // so GU 95123C never double-blends the baked b0 rotation.
        let (start, blend) = if no_blend_next
            && channel(a, 31)
            && c.character().motion_sample() == 0.
        {
            (if code == 32 { 30 } else { 0 }, 0.)
        } else if recovery_blend > 0.
            && channel(a, 31)
            && c.character().motion_sample() == 0.
        {
            (0, clip_blend(exit, code).max(recovery_blend))
        } else if code == 32 && prior == motion(31).0 {
            (30, 12.)
        } else {
            (0, clip_blend(exit, code))
        };
        c.play_clip_blended(motion(code).0, start, blend);
        if ptr(a, 0x1428) != r
            || c.current_action() != req
            || read::<u16>(a, 0x73e8) != serial
            || read::<u8>(r, 417) != PHASE
        {
            return Route::Native;
        }
        if ptr(a, 0x72f8) != pc
            || !channel(a, code)
            || ptr(a, 0x5b0) != events
            || ptr(a, 0xf0) != model
            || ptr(a, 0xf0c) != bank
            || ptr(a, 0xf04) != motion0
            || (code == LAND_AIR && ptr(a, 0xf08) != motion1)
            || !c.character().motion_sample().is_finite()
        {
            // Restore the entry state before native phase zero rebinds its channels.
            write(r, 417, 0u8);
            write(r, 0x900, old_mode);
            write(r, 0x992, kind);
            write(r, 0x308, old_blend);
            write(a, 0x1408, flags);
            write(r, 920, speed);
            return Route::Orphan;
        }
        // Consume exactly one verified, not-yet-entered mode switch.
        write(a, 0x72f8, after);
        if code == 80 {
            self.armor.discharge(a)
        } else if code == 32 {
            self.armor.raise(c, r)
        }
        c.set_motion_speed(clip_rate(code, start as f32));
        let bit = 1u32 << (motion(attack).0 - 0x22a);
        let trace = self.seen & bit == 0;
        self.seen |= bit;
        if trace {
            forge::log::prelude::info!(
                "HC clip={} emc={} req=7:{} range={}",
                attack,
                c.emc_state(),
                req.slot,
                range as u32
            );
        }

        self.objects.area = c.character().area();
        self.action = Some(Action {
            queue,
            macro_id: mac,
            cast: objects::Cast::default(),
            motion0,
            motion1,
            pivot: (face.wrapping_sub(c.yaw()) as i16).unsigned_abs(),
            face,
            root_hit: None,
            distance: range,
            origin: c.simulation_position(),
            trace,
            req,
            code,
            hits: Vec::new(),
            serial,
            bank,
            model,
            events,
            last: start as f32,
            airborne: false,
            float_y: 0.,
            turn_rest: 0.,
            area: c.character().area(),
            speed: if speed > 0. && speed.is_finite() {
                speed
            } else {
                1.
            },
        });
        Route::Owned
    }
}
// A5C40 pushes {r4,r5,r6,lr}. A5CBC is a BLX with no stack arguments.
// Only independent objects skip the second pass. New phase-zero requests
// are always considered, including A5BD0 in the very same update.
#[unsafe(naked)]
unsafe extern "C" fn slot125(_a: u32) -> u32 {
    core::arch::naked_asm!("mov r1,lr","ldr r2,[sp,#12]","b {call}",call=sym dispatch)
}
#[inline(never)]
extern "C" fn dispatch(a: u32, caller: u32, outer: u32) -> u32 {
    let Some(mut c) = (unsafe { Ctx::from_raw(a) }) else {
        return original(a, 0xdff868);
    };
    let Some(mut s) = take(a) else {
        return original(a, 0xdff868);
    };
    let route = s.update(
        &mut c,
        caller == base() + 0xa5cc0 && outer == base() + 0xa5bd4,
    );
    if s.opening.lines < 32 && ptr(a, 0x1428) == s.record && identity(&c) {
        s.opening.observe(&c, s.record, s.action.is_some());
    }
    put(s);
    match route {
        Route::Native => return original(a, 0xdff868),
        Route::Owned => {}
        Route::Finish => c.resume_emc(),
        Route::Orphan => c.schedule_emc(),
    }
    0
}
// Vita 816F3BA0 / 816F3F00. The SDK takes the recipient's live
// yaw per contact, including when several hunters share a sphere.
static DIRECTIONS: [AttackDirection; data::MARKER_ROW as usize + 1] = {
    let mut rows = [AttackDirection::Native; data::MARKER_ROW as usize + 1];
    let mut i = 0;
    while i < data::RELATIVE_ROWS.len() {
        rows[data::RELATIVE_ROWS[i]] = AttackDirection::RelativeToHunter(-0x4000);
        i += 1;
    }
    rows
};
static REGISTERED: AtomicBool = AtomicBool::new(false);
const fn species_def(kind: u16) -> SpeciesDefinition {
    SpeciesDefinition {
        resources: ResourceSource::Native {
            base: HOST,
            overrides: data::SLOTS,
        },
        icon: species::SpeciesIcon::Texture {
            code: 10060,
            path: c"GUI\\hc84\\species\\em024_04",
        },
        name: SpeciesName::Localized([
            None,
            Some(c"Rusted Kushala Daora"),
            None,
            None,
            None,
            None,
            None,
            Some(c"鏽鋼龍"),
            Some(c"锈钢龙"),
        ]),
        on_create: Some(created),
        ..SpeciesDefinition::variant_of(MonsterKind(kind), HOST)
    }
}

// HC84_BINDING remains patchable after linking. Each valid variant needs a static definition.
macro_rules! hc_register {
    ($kind:expr, $($id:literal),+) => {
        match $kind {
            $($id => {
                static SPECIES: SpeciesDefinition = species_def($id);
                static DEF: mhgu_sdk::monster::MonsterDefinition = mhgu_sdk::monster::MonsterDefinition {
                    entities: &[mhgu_sdk::monster::MonsterEntity {
                        directions: Some(&DIRECTIONS),
                        ..mhgu_sdk::monster::MonsterEntity::new(&SPECIES)
                    }],
                    ..mhgu_sdk::monster::MonsterDefinition::DEFAULT
                };
                mhgu_sdk::monster::register(&DEF)
            },)+
            _ => return,
        }
    }
}
// QST4 runs before manifest evaluation. Defer success and all unrelated quests to GU.
extern "C" fn quest_guard(id: u32) -> mhgu_sdk::quest::UnlockDecision {
    use mhgu_sdk::quest::UnlockDecision;
    if id == config::get().quest && !REGISTERED.load(Ordering::Acquire) {
        UnlockDecision::Locked
    } else {
        UnlockDecision::Native
    }
}

extern "C" fn bind() {
    if !mhgu_sdk::quest::QuestManager::current().is_some_and(|m| m.register_unlock(quest_guard).is_ok()) {
        forge::log::prelude::error!("QST4 registration failed");
        return;
    }
    let b = config::get();
    if b.species & 255 != 24
        || b.species > 0xf18
        || matches!(b.species, 24 | 0x218)
        || matches!(b.quest, 0 | 21512)
        || REGISTERED.load(Ordering::Acquire)
    {
        return;
    }
    if let Err(err) = hc_register!(b.species, 0x118, 0x318, 0x418, 0x518, 0x618, 0x718,
        0x818, 0x918, 0xa18, 0xb18, 0xc18, 0xd18, 0xe18, 0xf18) {
        forge::log::prelude::error!("HC84 registration failed: {err:?}");
        return;
    }
    if !mhgu_sdk::sound::bgm::register(
        MonsterKind(b.species),
        c"sound\\bgm\\em\\bgm_em024_04",
        select_bgm,
    ) {
        forge::log::prelude::error!("HC84 BBG1 registration failed");
    }
    REGISTERED.store(true, Ordering::Release);
}
#[forge::entry]
fn start() {
    if config::get().species != 0 {
        mhgu_sdk::monster::when_ready(bind)
    }
}
