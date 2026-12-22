//! Shared MHF-Z `em154` (Guanzorumu) <-> 8x `em157` (Egyurasu) coordination bus.
//!
//! Mirrors MHF-Z `CEnemy154`:
//! - `actor + 3270` (`ready_mask: u8`): bit `i` is 1 iff `egyurasu[i]` is idle in `2:1`
//! - `a1[35..43]` (`slots: [EgySlot; 8]`): up to 8 live `em241_00` actors
//! - `sub_816991EC(em157, 3, cmd_slot, 0)` with formation order `order = 0..7` (`v13 + 56`)
//! - `sub_8108B41E`: every Egyurasu reads `master_pos`, `master_yaw`, `master_phase`, `master_rate`.

use mhgu_sdk::sync::Shared;
use alloc::vec::Vec;

/// Exact MHF-Z `em157` Group 3 action commands (`sub_8108B55E..sub_8108BBEA`).
#[derive(Clone, Copy, PartialEq, Eq)]
pub enum EgyCmd {
    /// `2:1` (`sub_8108B4BE`): idle hidden at `Y = 10000`
    Idle,
    /// `3:1` (`sub_8108B55E`): Phase 2 awakening (`6:2`) — `clip 58 + order%4`
    Awaken { order: u8 },
    /// `3:2` (`sub_8108B608`): `em154 3:7` barrage — `clip 41 + order%4`
    Barrage { order: u8 },
    /// `3:3` (`sub_8108B6B2`): `em154 3:5` gust assist — `clip 45 + order%4`
    GustAssist { order: u8 },
    /// `3:4` (`sub_8108B75C`): `em154 6:1` opening intro — `clip 49..=52`
    Intro { order: u8 },
    /// `3:5` (`sub_8108B850`): `em154 3:4` grab-and-drop swoop — `clip 53 -> 62 -> 63`
    GrabSwoop { route: u8 },
    /// `3:6` (`sub_8108BACA`): `em154 3:6` coop fireball — `clip 54 + order%4`
    Fireball { order: u8 },
    /// `3:7` (`sub_8108BB5A`): `em154 3:16` coop barrage II — `clip 64 + order%4`
    Barrage2 { order: u8 },
}

#[derive(Clone, Copy)]
struct Slot {
    actor: u32,
    ticked: bool,
    ready: bool,
    busy_frames: f32,
    pending: Option<(u32, EgyCmd)>,
}

impl Slot {
    const EMPTY: Self = Self {
        actor: 0,
        ticked: false,
        ready: false,
        busy_frames: 0.0,
        pending: None,
    };
}

pub struct CoopState {
    master_actor: u32,
    clock: (f32,f32),
    master_pos: [f32; 3],
    master_yaw: u16,
    master_phase: u8,
    master_rate: f32,
    master_alive: bool,
    target_pos: Option<[f32; 3]>,
    cmd_seq: u32,
    slots: [Slot; 8],
    shots: Vec<Spit>,
}

impl CoopState {
    const fn new() -> Self {
        Self {
            master_actor: 0,
            clock: (0.,0.),
            master_pos: [0.0, 0.0, 0.0],
            master_yaw: 0x8000,
            master_phase: 0,
            master_rate: 1.0,
            master_alive: false,
            target_pos: None,
            cmd_seq: 0,
            slots: [Slot::EMPTY; 8],
            shots: Vec::new(),
        }
    }
}

static COOP: Shared<CoopState> = Shared::new(CoopState::new());

pub fn reset_master(actor: u32) {
    COOP.with(|c| {
        if c.master_actor == actor || actor == 0 {
            c.shots.clear();
            c.master_actor = 0;
            c.master_alive = false;
            c.master_phase = 0;
            c.master_rate = 1.0;
            c.target_pos = None;
            for s in &mut c.slots {
                s.pending = None;
            }
        }
    });
}

// 8108C48C uses the shared 30 Hz counter, not a per-clip timer.
pub fn source_span() -> (f32,f32) { COOP.with(|c|c.clock) }

pub fn update_master(
    actor: u32,
    pos: [f32; 3],
    yaw: u16,
    phase: u8,
    rate: f32,
    alive: bool,
    target_pos: Option<[f32; 3]>,
    dt: f32, scene_clock: f32,
) {
    COOP.with(|c| {
        if actor!=c.master_actor || !alive {c.shots.clear();}
        c.clock=((scene_clock-dt)*0.5,scene_clock*0.5);
        c.master_actor = actor;
        c.master_pos = pos;
        c.master_yaw = yaw;
        c.master_phase = phase;
        c.master_rate = rate;
        c.master_alive = alive;
        c.target_pos = target_pos;
        if dt > 0.0 {
            for s in &mut c.slots {
                if s.actor != 0 && s.ticked && !s.ready {
                    s.busy_frames += dt;
                    if s.busy_frames > 660.0 {
                    // A timeout cannot grant readiness. Require actual consumption and enter_idle.
                    if s.pending.is_none() {
                        s.pending=Some((c.cmd_seq,EgyCmd::Idle));
                    }
                    s.busy_frames=0.0;
                    }
                } else {
                    s.busy_frames = 0.0;
                }
            }
        }
    });
}

// em241 owns the origin and FX bank. em240 owns the actual Family 154 HDE.
pub struct Spit {
    pub clip:u16,
    pub pos:[f32;3], pub yaw:u16, pub phase:u8, pub slot:usize,
}
pub fn spit(shot:Spit) {
    COOP.with(|c| if c.master_alive {c.shots.push(shot)});
}
pub fn take_spits(actor:u32)->Vec<Spit> {
    COOP.with(|c| if actor==c.master_actor && c.master_alive {
        core::mem::take(&mut c.shots)
    } else {Vec::new()})
}

pub fn master_snapshot() -> (u32, [f32; 3], u16, u8, f32, bool, Option<[f32; 3]>) {
    COOP.with(|c| {
        (
            c.master_actor,
            c.master_pos,
            c.master_yaw,
            c.master_phase,
            c.master_rate,
            c.master_alive,
            c.target_pos,
        )
    })
}

/// Register an `em241_00` actor into the first free slot `0..8` (or return its existing slot).
/// Starts `ready: false` until `egyurasu::tick` -> `enter_idle` confirms the actor is actively ticking!
pub fn register_egyurasu(actor: u32) -> Option<usize> {
    if actor == 0 {
        return None;
    }
    COOP.with(|c| {
        if let Some(idx) = c.slots.iter().position(|s| s.actor == actor) {
            return Some(idx);
        }
        if let Some(idx) = c.slots.iter().position(|s| s.actor == 0) {
            c.slots[idx] = Slot {
                actor,
                ticked: false,
                ready: false,
                busy_frames: 0.0,
                pending: None,
            };
            return Some(idx);
        }
        None
    })
}

// A slot may be reclaimed between lunge and carry. Check the live roster
// before resolving a borrowed actor address. A released fall has no carrier.
pub fn live_carrier(actor:u32)->bool {
    if !COOP.with(|c|c.master_alive && c.slots.iter().any(|s|s.actor==actor && s.ticked)){
        return false;
    }
    let roster=unsafe{*((forge::mem::text_addr()+0x1851fe0) as *const u32)};
    roster!=0 && (0..10u32).any(|i|unsafe{*((roster+28+4*i) as *const u32)}==actor)
}

pub fn unregister_egyurasu(actor: u32) {
    COOP.with(|c| {
        for s in &mut c.slots {
            if s.actor == actor {
                *s = Slot::EMPTY;
            }
        }
    });
}

pub fn set_slot_ready(actor: u32, ready: bool) {
    COOP.with(|c| {
        if let Some(s) = c.slots.iter_mut().find(|s| s.actor == actor) {
            s.ticked = true;
            s.ready = ready;
            if ready {
                s.busy_frames = 0.0;
            }
        }
    });
}

// A successful registration may precede model load, and an area reload
// may reuse a roster slot. Reconcile pointers against GU 5CEB4 before
// counting or dispatching. Never synthesize an idle acknowledgement.
pub fn reconcile() -> Option<usize> {
    let roster=unsafe{*((forge::mem::text_addr()+0x1851fe0) as *const u32)};
    if roster==0 {return None;}
    let mut live=[0u32;10];
    let mut count=0;
    for i in 0..10u32 {
        let a=unsafe{*((roster+28+4*i) as *const u32)};
        if a==0 {continue;}
        let Some(ctx)=(unsafe{mhgu_sdk::monster::context::MonsterContext::from_raw(a)}) else {continue};
        if ctx.kind()==crate::em241_port::SPECIES {
            live[count]=a;
            count+=1;
        }
    }
    COOP.with(|c|{
        for slot in &mut c.slots {
            if slot.actor!=0 && !live[..count].contains(&slot.actor) {*slot=Slot::EMPTY;}
        }
    });
    for &a in &live[..count] { let _=register_egyurasu(a); }
    Some(count)
}

/// The FZ slots carry formation orders. GU may have sparse slots or
/// delayed model binds. Prefer the same slot; then use a ready reserve.
pub fn intro(order:u8)->bool {
    let preferred=[3usize,0,1,2][order as usize];
    let cmd=EgyCmd::Intro{order};
    if command_slot(preferred,cmd) {return true;}
    (4..8).any(|i|command_slot(i,cmd))
}

// One summary per event, read only from live roster actors. No draw-thread IO.
pub fn formation_report(event:u16) {
    let snapshot=COOP.with(|c| c.slots);
    let mut masks=[0u8;6];
    for (i,s) in snapshot.iter().enumerate() {
        if s.actor==0 {continue;}
        let bit=1u8<<i;
        masks[0]|=bit;
        if s.ticked {masks[1]|=bit;}
        if s.pending.is_some() {masks[2]|=bit;}
        let Some(ctx)=(unsafe{mhgu_sdk::monster::context::MonsterContext::from_raw(s.actor)})else{continue};
        let actor=ctx.character();
        if !actor.has_model() || !ctx.in_active_area(){continue;}
        masks[3]|=bit;
        if (0..4).any(|g|actor.draw_group_visible(g)){masks[4]|=bit;}
        let motion=actor.packed_motion();
        if (41..=67).contains(&motion) && actor.motion_sample()>0.0 {
            masks[5]|=bit;
            // One sample per opening actor, on the game thread. Distinguish
            // a missing pose from an actor whose mask alone looks correct.
            if event==157 {
                let xyz=|v:[f32;3]|v.map(|x|x as i32);
                let a=s.actor;
                let (unit,short,display,alpha)=unsafe{
                    (*((a+12) as *const u32),*((a+29734) as *const u8),
                     *((a+5020) as *const u8),*((a+344) as *const f32) as i32)
                };
                forge::log::prelude::info!("em241 intro slot={} clip={} key={} pos={:?} J2={:?} unit={:x} short={} display={} alpha={}",
                    i,motion,actor.motion_sample() as i32,xyz(actor.position()),
                    actor.joint_position(2).map(xyz),unit,short,display,alpha);
            }
        }
    }
    forge::log::prelude::info!("em241 event={} roster/tick/queued/model/draw/motion={:02x?}",event,masks);
}

/// Exact equivalent of MHF-Z `actor + 3270` ready bitmask (`bits 0..7`).
pub fn ready_mask() -> u8 {
    COOP.with(|c| {
        let mut mask = 0u8;
        for (i, s) in c.slots.iter().enumerate() {
            if s.actor != 0 && s.ready {
                mask |= 1 << i;
            }
        }
        mask
    })
}

pub fn ready_count() -> u8 {
    ready_mask().count_ones() as u8
}

/// Dispatch a specific slot `slot_idx` (`0..8`) if registered & ready (used by `6:1` intro & `3:4` grab waves).
pub fn command_slot(slot_idx: usize, cmd: EgyCmd) -> bool {
    COOP.with(|c| {
        let Some(s) = c.slots.get_mut(slot_idx) else {
            return false;
        };
        if s.actor == 0 || !s.ready {
            return false;
        }
        c.cmd_seq = c.cmd_seq.wrapping_add(1);
        s.ready = false;
        s.busy_frames = 0.0;
        s.pending = Some((c.cmd_seq, cmd));
        true
    })
}

/// Dispatch a formation to the available slots in order.
pub fn command_group(max_count: usize, make_cmd: impl Fn(u8) -> EgyCmd) -> u8 {
    COOP.with(|c| {
        let mut issued = 0u8;
        for s in &mut c.slots {
            if s.actor != 0 && s.ready {
                c.cmd_seq = c.cmd_seq.wrapping_add(1);
                s.ready = false;
                s.busy_frames = 0.0;
                s.pending = Some((c.cmd_seq, make_cmd(issued)));
                issued += 1;
                if usize::from(issued) >= max_count {
                    break;
                }
            }
        }
        issued
    })
}

/// Take any newly issued command for `actor`.
pub fn take_command(actor: u32) -> Option<EgyCmd> {
    COOP.with(|c| {
        let s = c.slots.iter_mut().find(|s| s.actor == actor)?;
        s.pending.take().map(|(_, cmd)| cmd)
    })
}

/// Recall all Egyurasu back to `2:1` idle (e.g. on master death or flinch abort).
pub fn recall_all() {
    COOP.with(|c| {
        c.cmd_seq = c.cmd_seq.wrapping_add(1);
        let seq = c.cmd_seq;
        for s in &mut c.slots {
            if s.actor != 0 {
                s.ready=false;
                s.pending=Some((seq,EgyCmd::Idle));
            }
        }
    });
}
