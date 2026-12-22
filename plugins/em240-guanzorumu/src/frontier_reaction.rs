//! Reusable Frontier special hunter reaction adapter (`165–168`) for MHGU 1.4.
//!
//! Plays the **authentic baked MHF-Z hunter skeletal animations** extracted from
//! `em154.pac` Member 2 (`1177..1186`) and `plcom.mot` (`220`) via `MotionBanks` + `0x954640`,
//! running inside GU's native `uPlayerQuest` Group 64 `slot 1` (`0x2CBFCC -> 0x2CD978`)
//! without adding any raw inline code hooks beyond `mhgu-sdk`'s `0x178B00`.
//!
//! Baked `player\mot\em240_react\0` LMT slots (Male `0..4`, Female `128..132`):
//! - `Slot 0`: Reaction `165` Super Roar (`2:B9` `0x817FC9FE`, `1179 -> loop -> 1180`, 387f):
//!   Hunter snaps facing monster, keeps weapon drawn, takes non-lethal `-10` HP chip,
//!   collapses onto ground covering ears in agony, writhes on floor, then pushes back up.
//! - `Slot 1`: Reaction `166` Super Tremor (`2:BA` `0x817FC636`, `1177 -> loop -> 1178`, 359f):
//!   Airborne hunters immune; grounded hunter sheathes weapon, takes non-lethal `-10` HP chip,
//!   bounces `167.4 cm` up into mid-air, crashes flat on the floor, then scrambles back up.
//! - `Slot 2`: Reaction `167` Super Wind Front (`2:BB` `0x817FC26E`, `1181 -> 1183`, 346f):
//!   Blown `-1041.5 cm` backward away from monster, rolls on floor, recovers.
//! - `Slot 3`: Reaction `167` Super Wind Back (`2:BC` `0x817FC26E`, `1184 -> 1186`, 346f):
//!   Blown `+1112.7 cm` forward away from monster, rolls on floor, recovers.
//! - `Slot 4`: Reaction `168` Carry Struggle (`2:BD` `0x8180C534`, `plcom 220`, 131f loop):
//!   Zero damage on grab; loops mid-air claw struggle while carried at `lerp(bone25,bone29,0.5)+100`,
//!   and triggers fatal `3:9` instant cart (`0x2F0C9C(..., -9999, &mut guts, 3)`) ONLY if dropped
//!   outside `st439`'s playable arena floor.

use alloc::vec::Vec;
use mhgu_sdk::{
    geometry::{Angle, Bearing, world_offset},
    hunter::Hunter,
    monster::{context::MonsterContext, hit::HunterHit},
    sync::Shared,
    weapon::style::action::MotionBanks,
};

use crate::stage439;

const SLOT_SUPER_ROAR: u8 = 0;
const SLOT_SUPER_TREMOR: u8 = 1;
const SLOT_SUPER_WIND_FRONT: u8 = 2;
const SLOT_SUPER_WIND_BACK: u8 = 3;
const SLOT_CARRY_STRUGGLE: u8 = 4;

/// Per-hunter wave hit immunity window (60 Hz GU frames) so multi-frame `WorldAttack` spheres
/// (`ATTACK_SDT_5 / 7 / 8`) hit each hunter at most once per wave.
const HIT_COOLDOWN_FRAMES: f32 = 96.0;

static REACT_BANKS: MotionBanks<1> = MotionBanks::new([c"player\\mot\\em240_react\\0"]);

#[cfg(all(target_arch = "arm", target_endian = "little"))]
core::arch::global_asm!(
    ".syntax unified",
    ".arm",
    ".fpu vfpv3",
    ".text",
    ".align 2",
    ".global em240_hunter_layer_motion",
    ".hidden em240_hunter_layer_motion",
    ".type em240_hunter_layer_motion,%function",
    "em240_hunter_layer_motion:",
    "vmov s0,r2",
    "vmov s1,r3",
    "vmov.f32 s2,#1.0",
    "mov r2,r1",
    "mov r1,#0",
    "mov r3,#0",
    "ldr ip,[sp]",
    "bx ip",
);

/// Frontier special reaction class attached to a live attack window.
#[derive(Clone, Copy, PartialEq, Eq)]
pub enum SpecialKind {
    /// Reaction `165` (MHF-Z `2:B9`): Super Roar, bypasses normal Earplugs, keeps weapon drawn.
    SuperRoar,
    /// Reaction `166` (MHF-Z `2:BA`): Super Tremor, bypasses normal Tremor Res, forces sheathe,
    /// ignores airborne hunters (`hunter + 9477 == 2`).
    SuperTremor,
    /// Reaction `167` (MHF-Z `2:BB/BC`): Super Wind, bypasses normal Wind Res, heavy launch.
    SuperWind,
    Solar,
    /// Reaction `168` (MHF-Z `2:BD` -> `3:9`): Carry-and-drop grab (`0` damage on hit; instant cart
    /// ONLY when carried outside playable floor and dropped).
    CarryGrab { grabber_actor: u32 },
}

#[derive(Clone, Copy)]
struct ActiveWindow {
    owner_actor: u32,
    kind: SpecialKind,
    ttl_frames: f32,
}

#[derive(Clone, Copy)]
struct PendingImpulse {
    hunter_actor: u32,
    face_monster_yaw: u16,
    away_monster_yaw: u16,
    hunter_yaw: u16,
    kind: SpecialKind,
    delay_frames: f32,
}

#[derive(Clone, Copy)]
enum CarryPhase {
    /// Bound to grabber's bone25/bone29 midpoint (`+100` forward offset in grabber yaw).
    Carried { elapsed: f32, motion_started: bool },
    /// Released outside playable arena floor; falling under perched cliff camera (`slot 72`)
    /// before entering GU native faint/cart settlement (`0x2C17F8` Group 256).
    Dropping {
        origin: [f32; 3],
        yaw: u16,
        elapsed: f32,
    },
}

#[derive(Clone, Copy)]
struct CarryState {
    hunter_actor: u32,
    grabber_actor: u32,
    grabber_spawn:mhgu_sdk::combat::collision::hurt::MonsterSpawn,
    phase: CarryPhase,
    initial_yaw:u16,
    anchor: [f32;3],
}

#[derive(Default)]
struct ReactionHub {
    solar: Option<(u32,u16)>,
    launch: Option<Launch>,
    wind_reports:u8,
    windows: Vec<ActiveWindow>,
    pending: Vec<PendingImpulse>,
    carries: Vec<CarryState>,
    // Wind and tremor must not consume the next roar's window.
    cooldowns: Vec<(u32, f32, bool)>,
    struck_by_roar: Vec<u32>,
    // Hunter, accepted group-64 slot, still in the same monster request.
    resisted: Vec<(u32,u16,bool)>,
    last_frame_stamp:u32,
    downs: Vec<(u32,u16,(u16,u16),bool)>,
    breaths: Vec<Breath>,
    contact_samples: [u8; 8],
    roar: RoarReport,
}

static HUB: Shared<ReactionHub> = Shared::new(ReactionHub::new());

impl ReactionHub {
    const fn new() -> Self {
        Self {
            solar:None, launch:None, wind_reports:0,
            windows: Vec::new(),
            pending: Vec::new(),
            carries: Vec::new(),
            cooldowns: Vec::new(),
            struck_by_roar: Vec::new(),
        resisted: Vec::new(),
            last_frame_stamp:0,
            downs:Vec::new(),
            breaths:Vec::new(),
            contact_samples:[0;8],
            roar: RoarReport::EMPTY,
        }
    }

    fn on_cooldown(&self,hunter_actor:u32,kind:SpecialKind)->bool {
        let roar=kind==SpecialKind::SuperRoar;
        self.cooldowns.iter().any(|&(h,rem,r)|h==hunter_actor && r==roar && rem>0.0)
    }

    fn protected(&mut self,h:Hunter<'_>)->bool {
        let actor=h.actor_address();
        let Some(i)=self.resisted.iter().position(|v|v.0==actor) else {return false};
        let (_,slot,current)=self.resisted[i];
        if current || h.current_action()==(64,slot) {return true;}
        self.resisted.swap_remove(i);
        false
    }

    fn occupied(&mut self,h:Hunter<'_>,kind:SpecialKind)->bool {
        let actor=h.actor_address();
        if self.protected(h) {return true;}
        if self.on_cooldown(actor,kind) {return true;}
        if kind==SpecialKind::SuperRoar && self.struck_by_roar.contains(&actor) {return true;}
        if kind==SpecialKind::SuperRoar {
            self.pending.retain(|p|p.hunter_actor!=actor ||
                !matches!(p.kind,SpecialKind::SuperWind|SpecialKind::SuperTremor));
        }
        self.pending.iter().any(|p|p.hunter_actor==actor)
    }

    fn arm_cooldown(&mut self,hunter_actor:u32,kind:SpecialKind,frames:f32) {
        let roar=kind==SpecialKind::SuperRoar;
        if let Some(entry)=self.cooldowns.iter_mut().find(|e|e.0==hunter_actor && e.2==roar) {
            entry.1 = entry.1.max(frames);
        } else {
            self.cooldowns.push((hunter_actor,frames,roar));
        }
    }
}

// GU 168BE8 creates a new contact serial via 16B920. world.rs:spawn_contact
// calls it once for each successful world spawn. Copy the serial immediately
// on the game thread, never alter the native counter or the SDK contact.
struct Breath {
    owner:u32,
    group:u8,
    serials:Vec<(u32,u16)>,
    struck:Vec<u32>,
}
// 81746F2C -> 81746944 -> 8174695A: wd request 30 (release), before
// the normal reaction jump table. No corresponding held GU voice. Test
// HTS 7/18 without touching pending damage, invincibility or the GU ledger.
pub fn field_contact(ctx:&MonsterContext<'_>,row:u16,mut centers:impl Iterator<Item=[f32;3]>,scale:f32,previous:bool)->bool {
    let Some(h)=(unsafe{Hunter::local()}) else {return false;};
    if !h.is_quest() || h.area()!=1 || !unsafe{h.is_alive()} {return false;}
    let body=hunter_body(h.actor_address());
    let ring=row==crate::port::ATTACK_SDT_14.0;
    let inside=centers.any(|p| if ring {
        touches_body(&body,p,[p[0],p[1]+800.*scale,p[2]],500.*scale)
    }else{touches_body(&body,p,p,900.)});
    if inside && !previous && HUB.with(|hub|{
        if hub.contact_samples[7]>=2 {return false;}
        hub.contact_samples[7]+=1;true
    }) {
        forge::log::prelude::info!("em240 field127 mot={} row={} release only",ctx.character().packed_motion(),row);
    }
    inside
}
pub fn end_breath(owner:u32) {
    HUB.with(|hub| hub.breaths.retain(|b|b.owner!=owner));
}
pub fn record_breath(ctx:&MonsterContext<'_>,group:u8,id:u32,row:u16) {
    let Some(serial)=crate::contact_readback::serial() else{return;};
    let owner=ctx.actor_address();
    crate::contact_readback::remember(ctx,id,row,true,serial);
    HUB.with(|hub| {
        if let Some(b)=hub.breaths.iter_mut().find(|b|b.owner==owner && b.group==group) {
            b.serials.push((id,serial));
        } else {
            let mut b=Breath{owner,group,serials:Vec::new(),struck:Vec::new()};
            b.serials.push((id,serial));
            hub.breaths.push(b);
        }
    });
}
pub fn forget_breath(owner:u32,group:u8,id:u32) {
    HUB.with(|hub|if let Some(b)=hub.breaths.iter_mut().find(|b|b.owner==owner && b.group==group) {
        b.serials.retain(|&(h,_)|h!=id);
    });
}
pub fn retire_empty_breaths(owner:u32) {
    HUB.with(|hub|hub.breaths.retain(|b|b.owner!=owner || !b.serials.is_empty()));
}

// skillData_chS, GU 2F1918 / 2F2874 / 2EE508. Include the compound souls
// and Chameleos Blessing checked by GU. Higher tiers take precedence.
const EARPLUGS: u32 = 11;
const WIND_LOW: u32 = 13;
fn ordinary_slot(h: Hunter<'_>, kind: SpecialKind) -> Option<i32> {
    let has = |id| unsafe { h.has_skill(id) };
    match kind {
        SpecialKind::SuperRoar if [10,276,294,278,296].into_iter().any(has) => Some(12),
        SpecialKind::SuperTremor if has(14) => Some(21),
        SpecialKind::SuperWind if [12,274,292,322].into_iter().any(has) => Some(17),
        _ => None,
    }
}

// Shorten the baked reaction to 70% without advancing the actor's other
// motions. GU 2CD978 leaves group 64:1 when the running layer ends.
unsafe fn shorten_roar(actor:u32) {
    #[cfg(all(target_arch = "arm", target_endian = "little"))]
    unsafe {
        mhgu_sdk::weapon::style::action::set_running_layer_rate(actor, 10.0/7.0, 0.99);
    }
}

// Only while the actor is still in the exact GU action AND custom Layer 0
// that we installed. No writes to evade timer, other knockdowns or get-ups.
fn update_downs() {
    let active=HUB.with(|hub|core::mem::take(&mut hub.downs));
    if active.is_empty() {return;}
    let player=unsafe{*((text_addr()+0x1885B58) as *const u32)};
    for (actor,packed,action,short) in active {
        if !unsafe{Hunter::local()}.is_some_and(|h|h.actor_address()==actor)
            && (player==0 || !(0..4u32).any(|i|unsafe{*((player+28+i*4) as *const u32)==actor})) {continue;}
        let Some(h)=(unsafe{Hunter::from_raw(actor)}) else {continue};
        if !h.is_quest() || !unsafe{h.is_alive()} || h.current_action()!=action
            || h.character().packed_motion()!=packed || h.character().motion_frame().ended {continue;}
        unsafe {release_down(actor);}
        if short { unsafe { shorten_roar(actor); } }
        HUB.with(|hub|hub.downs.push((actor,packed,action,short)));
    }
}

unsafe fn release_down(hunter:u32) {
    unsafe {
        if *((hunter+10058) as *const u8)&1!=0 {
            let vtbl=*(hunter as *const u32);
            if vtbl!=0 {
                let set:unsafe extern "C" fn(u32,u32)=core::mem::transmute(*((vtbl+1132) as *const u32));
                set(hunter,0);
            }
            *((hunter+10058) as *mut u8)&=!1;
        }
        let clear:unsafe extern "C" fn(u32,u32,u32,u32)->u32=core::mem::transmute(text_addr()+0x28321C);
        clear(hunter,0,64,512);
    }
}

#[inline]
fn text_addr() -> usize {
    forge::mem::text_addr() as usize
}

/// Drop only our LMT reference after all carries and hit reactions have ended.
/// GU motion slots retain their own reference through 0x957400.
pub(crate) unsafe fn release_cache() {
    unsafe { REACT_BANKS.release_cached() };
}

/// Resolve player/mot/em240_react/0 directly through GU, with the loose
/// LMT available even before the enemy ARC finishes loading.
pub unsafe fn preload() {
    unsafe {
        REACT_BANKS.preload(0, SLOT_SUPER_ROAR);
    }
}

/// Suppress GU's pending hit-damage and hit-reaction fields populated by `0x178B00`.
unsafe fn clear_gu_pending_hit(hunter: u32, hit: &mut HunterHit<'_>) {
    hit.set_reaction(0);
    hit.set_stun(0);
    unsafe {
        *((hunter + 12768) as *mut u8) = 0;
        *((hunter + 12828) as *mut i16) = 0;
    }
}

/// Apply MHF-Z non-lethal `-10` HP chip damage for `165 / 166 / 167` (clamped at `>= 1 HP`).
unsafe fn apply_non_lethal_chip(hunter: u32, chip: i16) {
    unsafe {
        let hp_ptr = (hunter + 5078) as *mut i16;
        let cur = hp_ptr.read();
        if cur > 1 {
            hp_ptr.write((cur - chip).max(1));
        }
        // Repeat waves are already consumed by the per-hunter cooldown.
        // Do not add a global invulnerability interval to the knockdown.
    }
}

/// Call GU 1.4 `sub_2F22E8(hunter, yaw, slot_front, slot_back, yaw_mode, bypass=1)`.
unsafe fn gu_force_reaction(
    hunter: u32,
    yaw: u16,
    slot_front: i32,
    slot_back: i32,
    yaw_mode: i32,
) {
    let f: unsafe extern "C" fn(u32, u32, i32, i32, i32, i32) =
        unsafe { core::mem::transmute(text_addr() + 0x2F22E8) };
    unsafe {
        f(hunter, u32::from(yaw), slot_front, slot_back, yaw_mode, 1);
    }
}

/// Call GU 1.4 `sub_2A2560(hunter, drawn)` (`drawn = 0` forces weapon sheathe).
unsafe fn gu_force_sheathe(hunter: u32) {
    let f: unsafe extern "C" fn(u32, u32) =
        unsafe { core::mem::transmute(text_addr() + 0x2A2560) };
    unsafe {
        f(hunter, 0);
    }
}

/// Call GU 1.4 `sub_2F70F0(hunter)` to clear native restraint / grab flags.
unsafe fn gu_clear_restraint(hunter: u32) {
    let f: unsafe extern "C" fn(u32) = unsafe { core::mem::transmute(text_addr() + 0x2F70F0) };
    unsafe {
        f(hunter);
    }
}

/// Return hunter cleanly from an active custom-motion Group 64 state back to ground idle (`0x2B6E5C`).
unsafe fn gu_finish_ground_state(hunter: u32) {
    let finish: unsafe extern "C" fn(u32) =
        unsafe { core::mem::transmute(text_addr() + 0x2B6E5C) };
    unsafe {
        finish(hunter);
    }
}

/// Play a `MotionBanks`-encoded `packed: u16` clip directly on hunter Layer 0 via GU `0x954640`
/// (verified exact ARM soft-float -> VFP `s0..s2` ABI bridge matching `0x53A06C -> 0x954640`).
#[cfg(all(target_arch = "arm", target_endian = "little"))]
unsafe fn play_packed_layer0(hunter: u32, packed: u16, start: f32, blend: f32, reset_camera:bool) -> bool {
    unsafe extern "C" {
        fn em240_hunter_layer_motion(
            actor: u32,
            packed: u32,
            blend: u32,
            start: u32,
            entry: usize,
        ) -> u32;
    }
    unsafe {
        if *((hunter + 240) as *const u32) == 0 {
            return false;
        }
        let ok = em240_hunter_layer_motion(
            hunter,
            u32::from(packed),
            blend.to_bits(),
            start.to_bits(),
            text_addr() + 0x954640,
        );
        if ok != 0 {
            *((hunter + 4340) as *mut f32) = blend;
            if reset_camera && start==0. && *((hunter + 5068) as *const u8) & 1 != 0 {
                let cam_mgr = *((text_addr() + 0x184D750) as *const u32);
                if cam_mgr != 0 {
                    let reset: unsafe extern "C" fn(u32) -> u32 =
                        core::mem::transmute(text_addr() + 0x19998);
                    reset(cam_mgr);
                }
            }
            true
        } else {
            false
        }
    }
}

#[cfg(not(all(target_arch = "arm", target_endian = "little")))]
unsafe fn play_packed_layer0(_hunter: u32, _packed: u16, _start: f32, _blend: f32, _reset_camera:bool) -> bool {
    false
}

/// Enter GU `uPlayerQuest` Group 64 `slot 1` (`0x2CBFCC -> 0x2CD978`, which preserves weapon-drawn
/// unless caller sheathed first, blocks player inputs, allows heavy hit interrupts, and exits cleanly
/// via `0x2B6E94` as soon as `0x950BCC(hunter + 1200) == 1`) and immediately bind our baked MHF-Z
/// reaction `slot` onto Layer 0 with native ground `RootTranslation` enabled (`0x282FD8(h, 0, 1, 0)`).
unsafe fn enter_mhfz_hunter_reaction(
    hunter: u32,
    facing_yaw: u16,
    lmt_slot: u8,
    enable_root_move: bool,
    vulnerable: bool,
    fallback_slot_front: i32,
    fallback_slot_back: i32,
    fallback_yaw_mode: i32,
) -> bool {
    unsafe {
        let Some(h)=Hunter::from_raw(hunter) else {return false;};
        let dispatch_g64: unsafe extern "C" fn(u32) =
            core::mem::transmute(text_addr() + 0x2CBFCC);
        let roar=lmt_slot==SLOT_SUPER_ROAR;
        let fallback=|| {
            gu_force_reaction(hunter,facing_yaw,fallback_slot_front,fallback_slot_back,fallback_yaw_mode);
            // 2F285C -> 2831E0. Only enter the group dispatcher after actual acceptance.
            if roar && h.current_action()==(64,15) {
                if *((hunter+5) as *const u8)==0 {dispatch_g64(hunter);}
                if h.current_action()==(64,15) && *((hunter+5) as *const u8)!=0 {
                    apply_non_lethal_chip(hunter,10);
                    HUB.with(|hub|if hub.roar.active {hub.roar.native+=1;});
                }
            }
            false
        };
        let Some(packed) = REACT_BANKS.encode(hunter, 0, lmt_slot) else {
            if roar {HUB.with(|hub|if hub.roar.active {hub.roar.bank_miss+=1;});}
            return fallback();
        };
        gu_force_reaction(hunter, 0, 1, 1, 0);
        if h.current_action()!=(64,1) {
            if roar {HUB.with(|hub|if hub.roar.active {hub.roar.rejected+=1;});}
            return fallback();
        }
        *((hunter + 4076) as *mut u32) = u32::from(facing_yaw);
        *((hunter + 5280) as *mut u32) = u32::from(facing_yaw);

        if *((hunter+5) as *const u8)==0 {dispatch_g64(hunter);}
        if h.current_action()!=(64,1) {return fallback();}
        // 2b. `sub_2CD978` Phase 0 calls `vtable[+1132](hunter, 1)` (`*(u8*)(hunter + 10058) |= 1`)
        // and sets `+9488` bits `(64, 512)`, granting downed invincibility in `0x2A680C` / `0x2F5780`.
        // In MHF-Z, `165 / 166 / 167` keep full hurtbox vulnerability on the ground so follow-up slams hit!

        // 3. Enable native ground RootTranslation movement (`mode=0, motion_move=1`) for non-carried reactions.
        let configure_move: unsafe extern "C" fn(u32, u32, u32, u32) =
            core::mem::transmute(text_addr() + 0x282FD8);
        configure_move(hunter, 0, u32::from(enable_root_move), 0);
        // GU may have rebound the hunter model during group entry.
        let id=if REACT_BANKS.group(hunter,packed)==Some(0) {packed}
            else if let Some(p)=REACT_BANKS.encode(hunter,0,lmt_slot) {p}
            else {return fallback();};
        if !play_packed_layer0(hunter,id,0.,4.,true) || h.character().packed_motion()!=id {
            return fallback();
        }
        let packed=id;
        if vulnerable {
            release_down(hunter);
            let action=h.current_action();
            let short=roar && h.has_skill(EARPLUGS);
            if short { shorten_roar(hunter); }
            HUB.with(|hub|{
                hub.downs.retain(|v|v.0!=hunter);
                hub.downs.push((hunter,packed,action,short));
            });
        }
        true
    }
}

// End the staged fall while the event camera is still looking at the clouds.
// 2C3844..2C38A4: GU terminal landing -> air state 4 -> +1304(10,0).
// 2C22F0 clears HP itself and enters 256:10. 2C3220 initializes 1015,
// the cart timer and quest accounting ONCE. Never switch away after entry.
unsafe fn gu_fatal_drop_cart(hunter:u32,anchor:[f32;3]) {
    use mhgu_sdk::weapon::style::movement;
    unsafe {
        let Some(h)=Hunter::from_raw(hunter) else {return;};
        if h.current_action().0==256 {return;}
        *((hunter+11072) as *mut f32)=0.;
        let landed=movement::recover_airborne(hunter,anchor) ||
            movement::recover_airborne(hunter,stage439::WAYPOINTS[0]);
        if landed {air_state(hunter,4);} else {air_state(hunter,0);}
        let at=*((hunter+64) as *const [f32;3]);
        align_render_root(hunter,at);
        let vt=*(hunter as *const u32);
        let faint:unsafe extern "C" fn(u32,u32,u32)->u32=core::mem::transmute(*((vt+1304) as *const u32));
        if landed {faint(hunter,10,0);}
        if h.current_action().0!=256 {
            // Same normal faint fallback as GU 2C17F8. No second damage.
            let ordinary:unsafe extern "C" fn(u32)->u32=core::mem::transmute(text_addr()+0x2C17F8);
            ordinary(hunter);
        }
        if matches!(h.current_action(),(256,10)|(256,0)) && *((hunter+5) as *const u8)==0 {
            let dispatch:unsafe extern "C" fn(u32)->u32=core::mem::transmute(*((vt+816) as *const u32));
            let cloud=if h.current_action()==(256,10) {crate::camera::cart_view(hunter)} else {None};
            dispatch(hunter);
            if let Some(cam)=cloud {crate::camera::finish_cart_view(cam,hunter);}
        }
        forge::log::prelude::info!("em240 abyss cart floor={} anchor={:?} action={:?} layer={} phase={} timer={}",
            landed,at.map(|v|v as i32),h.current_action(),h.character().packed_motion(),
            *((hunter+5) as *const u8),*((hunter+10144) as *const f32) as i32);
    }
}

// FZ 8180C63A selects plcom 220 before 8180C68E changes to 3:9.
// 817F21CA retains 220/320 in 3:9. Layer 0 can be consumed by 2CD978
// before an external loop wraps. Fold at the source seam without a re-entry.
unsafe fn hold_air_motion(hunter:u32,yaw:u16)->bool {
    unsafe {
        let Some(h)=Hunter::from_raw(hunter) else {return false;};
        if h.current_action().0==256 || !h.is_alive() {return false;}
        if h.current_action()==(64,1)
            && let Some(id)=REACT_BANKS.encode(hunter,0,SLOT_CARRY_STRUGGLE)
            && h.character().packed_motion()==id {
            let key=h.character().motion_frame();
            if !key.ended && key.frame < 40. { return true; }
            let next=(key.frame-40.).max(0.);
            return play_packed_layer0(hunter,id,next,0.,false) && h.character().packed_motion()==id;
        }
        enter_mhfz_hunter_reaction(hunter,yaw,SLOT_CARRY_STRUGGLE,false,false,15,15,0)
    }
}

// 817F34E0 case 9 -> 817F22BC..236A, 817F2418..2444.
// 8183E844 adds acceleration before velocity. Sum whole 30-Hz steps
// analytically and interpolate the next step for fractional GU time.
const DROP_TICKS:f32=150.;
fn drop_point(origin:[f32;3],yaw:u16,t:f32)->[f32;3] {
    let n=(t as u32) as f32;
    let sum=(n+1.)*(0.5*n+(t-n));
    let y=f32::from_bits(0xbf3a2e8c)*sum;
    let z=50.*t-(50./DROP_TICKS)*sum;
    world_offset(origin,Angle::from_units(yaw),[0.,y,z])
}

// Follow GU 29C368's late translation of the rendered root and joint matrices.
// Use the rendered root as baseline, preserving animated rotations and scales.
pub(crate) unsafe fn align_render_root(actor:u32,pos:[f32;3]) {
    unsafe {
        let base=*((actor+1172) as *const u32);
        let count=*((actor+1168) as *const u32);
        if base==0 || count==0 {return;}
        let render=(actor+224) as *mut [f32;3];
        let old=*render;
        if old==pos || !old.iter().all(|v|v.is_finite()) {return;}
        *render=pos;
        for i in 0..count {
            let v=(base+i*160+64) as *mut [f32;3];
            for j in 0..3 {(*v)[j]+=pos[j]-old[j];}
        }
    }
}

/// Write hunter world root position (`actor + 64`) and yaw (`actor + 4076`, `+5280`).
unsafe fn set_hunter_pose(hunter: u32, pos: [f32; 3], yaw: u16, grant_invuln: bool) {
    if !pos.iter().all(|v| v.is_finite()) {
        return;
    }
    unsafe {
        if grant_invuln {
            // uPlayerQuest +768 -> 2A8E08, as in 2E846C.
            if *((hunter+9477) as *const u8)!=2 {
                let air:unsafe extern "C" fn(u32,u32)->u32=core::mem::transmute(text_addr()+0x2A8E08);
                air(hunter,2);
            }
            align_render_root(hunter,pos);
        }
        // 2E7AA0 and 2E846C sweep from +4096. Correct both endpoints
        // as in SDK recover_airborne, without requesting a landing.
        *((hunter+4096) as *mut [f32;3])=pos;
        *((hunter+4112) as *mut [f32;3])=[0.;3];
        *((hunter+4128) as *mut [f32;3])=[0.;3];
        *((hunter + 64) as *mut [f32; 3]) = pos;
        *((hunter + 4076) as *mut u32) = u32::from(yaw);
        *((hunter + 5280) as *mut u32) = u32::from(yaw);
        if grant_invuln {
            // Refresh evade invulnerability (`actor + 11072`) while carried so stray AoE doesn't kill early.
            *((hunter + 11072) as *mut f32) = 12.0;
        }
    }
}

#[derive(Default,Clone,Copy)]
struct RoarReport {
    count: u8, active: bool, tests: u32, overlaps: u32, applied: u32,
    consumed:u32, bank_miss:u32, rejected:u32, native:u32,
    closest: f32, endpoints: [i32; 6], radius: i32, body: [i32; 7],
}
impl RoarReport {
    const EMPTY: Self = Self { count:0, active:false, tests:0, overlaps:0, applied:0, consumed:0, bank_miss:0, rejected:0, native:0,
        closest:f32::MAX, endpoints:[0;6], radius:0, body:[0;7] };
}

pub fn start_jet_report() {
    HUB.with(|hub| {
        if hub.roar.count < 2 {
            hub.roar = RoarReport { count:hub.roar.count+1, active:true, ..RoarReport::EMPTY };
        }
    });
}
pub fn finish_jet_report() {
    let report = HUB.with(|hub| {
        let r = hub.roar;
        hub.roar.active = false;
        r
    });
    if report.active {
        forge::log::prelude::info!(
            "em240 jet tests={} overlaps={} applied={} consumed={} bank_miss={} rejected={} native={} nearest={:?} r={} body={:?}",
            report.tests, report.overlaps, report.applied, report.consumed, report.bank_miss, report.rejected, report.native, report.endpoints, report.radius, report.body);
    }
}

// GU 16ABAC obtains the actual quest hunter body via vtable +876.
// Use the live shape here: the collision manager's index is only valid in its own pass.
// 16BB38 and SDK AttackScene::visit_body_hits use the same two intersection calls.
#[repr(C, align(16))]
struct Volume([f32; 12]);

fn hunter_body(hunter:u32) -> Volume {
    let mut body=Volume([0.;12]);
    unsafe {
        let vtable=*(hunter as *const u32);
        let evaluate:unsafe extern "C" fn(u32,*mut f32)=core::mem::transmute(*((vtable+876) as *const u32));
        evaluate(hunter,body.0.as_mut_ptr());
    }
    body
}

fn touches_body(body:&Volume,a:[f32;3],b:[f32;3],radius:f32) -> bool {
    let [x,y,z]=a;
    let [u,v,w]=b;
    let sphere=a==b;
    let wave=Volume([x,y,z,if sphere {radius} else {0.},u,v,w,0.,radius,0.,0.,0.]);
    let mut point=Volume([0.;12]);
    unsafe {
        let test:unsafe extern "C" fn(*const f32,*const f32,*mut f32)->u32=
            core::mem::transmute(text_addr()+if sphere {0x168198} else {0x167B5C});
        test(wave.0.as_ptr(),body.0.as_ptr(),point.0.as_mut_ptr())!=0
    }
}

pub fn grab_contact(ctx:&MonsterContext<'_>,hunter:u32) -> bool {
    if !mhgu_sdk::service::on_game_thread() || is_hunter_grabbed(hunter) {return false;}
    let Some(h)=(unsafe{Hunter::from_raw(hunter)}) else {return false;};
    if !h.is_quest() || h.area()!=1 || !unsafe{h.is_alive()}
        || unsafe{h.evade_invulnerability_remaining()}>0. {return false;}
    let body=hunter_body(hunter);
    crate::grab40::SHAPES.iter().any(|&(joint,r,a,b)| {
        if joint==0 && a==[0.;3] && a==b {
            let p=ctx.simulation_position();
            return touches_body(&body,p,p,r);
        }
        let Some(m)=ctx.character().joint_transform(joint) else {return false;};
        let world=|p|mhgu_sdk::particle::transform_offset(&m,p);
        touches_body(&body,world(a),world(b),r)
    })
}

// A single request may play 32 -> 5 -> 166 -> 167 -> 168 -> 170,
// restart a clip, or strike twice with 160. Never rearm on those edges.
pub fn new_move() {
    HUB.with(|hub|for entry in &mut hub.resisted { entry.2=false; });
}

fn resist_once(h:Hunter<'_>,slot:u16) {
    if h.current_action()!=(64,slot) {return;}
    HUB.with(|hub|{
        hub.resisted.retain(|v|v.0!=h.actor_address());
        hub.resisted.push((h.actor_address(),slot,true));
    });
}

pub fn new_roar() {
    HUB.with(|hub|hub.struck_by_roar.clear());
}

fn roar_contact(hunter:u32, a:[f32;3], b:[f32;3], radius:f32) -> bool {
    let body=hunter_body(hunter);
    let hit=touches_body(&body,a,b,radius);
    let [x,y,z]=a;
    let [u,v,w]=b;
    HUB.with(|hub| {
        let r = &mut hub.roar;
        if !r.active {return;}
        r.tests += 1;
        r.overlaps += u32::from(hit);
        let p = &body.0;
        let d = (x-(p[0]+p[4])*0.5)*(x-(p[0]+p[4])*0.5)
              + (y-(p[1]+p[5])*0.5)*(y-(p[1]+p[5])*0.5)
              + (z-(p[2]+p[6])*0.5)*(z-(p[2]+p[6])*0.5);
        if d < r.closest {
            r.closest=d;
            r.endpoints=[x,y,z,u,v,w].map(|t| t as i32);
            r.radius=radius as i32;
            r.body=[p[0],p[1],p[2],p[4],p[5],p[6],p[8]].map(|t| t as i32);
        }
    });
    hit
}

/// Directly evaluate a radial MHF-Z special wave (`165` Super Roar / `166` Super Tremor / `167` Super Wind)
/// against live quest hunters in `area`, bypassing GU's native normal Earplugs / Tremor Res / Wind Res
/// and weapon super-armor gates before `0x178B00` while respecting evade invulnerability (`+11072 > 0`),
/// active carry (`is_hunter_grabbed`), `HIT_COOLDOWN_FRAMES`, and airborne immunity for Super Tremor (`+9477 == 2`).
pub fn trigger_radial_wave(
    area: u8,
    wave_origin: [f32; 3],
    monster_pos: [f32; 3],
    radius: f32,
    kind: SpecialKind,
) {
    wave_segment(area,wave_origin,wave_origin,monster_pos,radius,kind,None);
}

// Match the same segment and radius as the SDK swept volume. Reaction and
// HDE share the cooldown, so a native contact cannot apply the chip twice.
pub fn wave_segment(area:u8, wave_origin:[f32;3], end:[f32;3], monster_pos:[f32;3], radius:f32, kind:SpecialKind, jet:Option<(u8,u16)>) {
    if !mhgu_sdk::service::on_game_thread() || radius <= 0.0 {
        return;
    }
    let mut addrs = [0u32; 5];
    let mut count = 0usize;
    unsafe {
        if let Some(loc) = Hunter::local() {
            addrs[count] = loc.actor_address();
            count += 1;
        }
        let s_player = *((text_addr() + 0x1885B58) as *const u32);
        if s_player != 0 {
            for slot in 0..4usize {
                let ptr = *((s_player + 28 + (slot as u32) * 4) as *const u32);
                if ptr != 0 && !addrs[..count].contains(&ptr) && count < addrs.len() {
                    addrs[count] = ptr;
                    count += 1;
                }
            }
        }
    }

    let r2 = radius * radius;
    for &hunter_addr in &addrs[..count] {
        let Some(h) = (unsafe { Hunter::from_raw(hunter_addr) }) else {
            continue;
        };
        if !h.is_quest()
            || !unsafe { h.is_alive() }
            || h.area() != area
            || is_hunter_grabbed(hunter_addr)
        {
            continue;
        }
        if unsafe { h.evade_invulnerability_remaining() } > 0.0 {
            continue;
        }
        if matches!(kind, SpecialKind::SuperTremor)
            && unsafe { *((hunter_addr + 9477) as *const u8) == 2 }
        {
            continue;
        }
        let h_pos = h.character().position();
        let dx = h_pos[0] - wave_origin[0];
        let dy = h_pos[1] - wave_origin[1];
        let dz = h_pos[2] - wave_origin[2];
        let in_range = match kind {
            SpecialKind::SuperTremor => {
                dx * dx + dz * dz <= r2 && (h_pos[1] - monster_pos[1]).abs() <= 480.0
            }
            SpecialKind::SuperRoar => roar_contact(hunter_addr, wave_origin, end, radius),
            SpecialKind::SuperWind => {
                let x=end[0]-wave_origin[0];
                let y=end[1]-wave_origin[1];
                let z=end[2]-wave_origin[2];
                let len=x*x+y*y+z*z;
                let t=if len>0. { ((dx*x+dy*y+dz*z)/len).clamp(0.,1.) } else {0.};
                let (a,b,c)=(dx-x*t,dy-y*t,dz-z*t);
                a*a+b*b+c*c<=r2
            },
            SpecialKind::Solar | SpecialKind::CarryGrab { .. } => false,
        };
        if !in_range {
            continue;
        }
        // 8174888A: incoming + half-turn. Jet axis, never boss-to-hunter
        // steering. Preserve radial waves, and respect GU down immunity.
        if jet.is_some() && unsafe{*((hunter_addr+10058) as *const u8)&1!=0} {continue;}
        let face_monster_yaw = if let Some((_,axis))=jet {axis.wrapping_add(0x8000)} else {
            Bearing::between_xz((h_pos[0], h_pos[2]), (monster_pos[0], monster_pos[2]))
                .yaw
                .units()};
        let away_monster_yaw = face_monster_yaw.wrapping_add(0x8000);
        let hunter_yaw = h.character().model_yaw();
        HUB.with(|hub| {
            if hub.occupied(h,kind)
            {
                return;
            }
            if let Some((source,axis))=jet && hub.roar.active {
                forge::log::prelude::info!("em240 jet sweep sdt={} incoming={} from={:?} to={:?} hunter={:?}",
                    source,axis,wave_origin.map(|v|v as i32),end.map(|v|v as i32),h_pos.map(|v|v as i32));
            }
            let delay_frames = match kind {
                SpecialKind::SuperTremor | SpecialKind::SuperWind => 4.0,
                _ => 0.0,
            };
            if kind!=SpecialKind::SuperRoar {hub.arm_cooldown(hunter_addr,kind,HIT_COOLDOWN_FRAMES);}
            hub.pending.push(PendingImpulse {
                hunter_actor: hunter_addr,
                face_monster_yaw,
                away_monster_yaw,
                hunter_yaw,
                kind,
                delay_frames,
            });
        });
    }
}

/// Register an active special-reaction window for `owner_actor`.
pub fn arm_special(owner_actor: u32, kind: SpecialKind, ttl_frames: f32) {
    HUB.with(|hub| {
        if let Some(existing) = hub
            .windows
            .iter_mut()
            .find(|w| w.owner_actor == owner_actor && w.kind == kind)
        {
            existing.ttl_frames = existing.ttl_frames.max(ttl_frames);
        } else {
            hub.windows.push(ActiveWindow {
                owner_actor,
                kind,
                ttl_frames,
            });
        }
    });
}

/// Check if a specific hunter is currently carried or dropping (`168`).
pub fn is_hunter_grabbed(hunter_actor: u32) -> bool {
    HUB.with(|hub| hub.carries.iter().any(|c| c.hunter_actor == hunter_actor))
}

/// Check if a specific Egyurasu (`grabber_actor`) has successfully grabbed a hunter.
pub fn grabber_has_prey(grabber_actor: u32) -> bool {
    HUB.with(|hub| {
        hub.carries.iter().any(|c| {
            c.grabber_actor == grabber_actor && matches!(c.phase, CarryPhase::Carried { .. })
        })
    })
}

/// Start a zero-damage `168 -> 2:BD` carry directly from an Egyurasu's `clip 62` lunge hitbox
/// (`sub_8108C5FA` Attack Family 154 Row 40: power=0, react=168, radius=500).
pub fn start_grab_carry(ctx:&MonsterContext<'_>, hunter_actor:u32)->bool {
    let grabber_actor=ctx.actor_address();
    if ctx.kind()!=crate::em241_port::SPECIES || !crate::coop::live_carrier(grabber_actor)
        || !ctx.in_active_area() || ctx.health().0<=0 || ctx.character().area()!=1
        || ![25,29].iter().all(|&j|ctx.character().joint_transform(j).is_some())
        || !unsafe{Hunter::local()}.is_some_and(|h|h.actor_address()==hunter_actor && h.is_quest()
            && h.area()==1 && unsafe{h.is_alive()} && h.current_action().0!=256)
        || HUB.with(|hub|hub.carries.iter().any(|c|c.hunter_actor==hunter_actor ||
            (c.grabber_actor==grabber_actor && matches!(c.phase,CarryPhase::Carried{..})))) {
        return false;
    }
    let grabber_spawn=ctx.spawn();
    // Save the hunter's position before the first carry transform. The local
    // st439 arena plane is Y=0. GU will resolve the actual floor at handoff.
    let [x,_,z]=unsafe{*((hunter_actor+64) as *const [f32;3])};
    let anchor=if x.is_finite() && z.is_finite() && stage439::inside_arena_floor(x,z) {
        [x,0.,z]
    }else{stage439::WAYPOINTS[0]};
    // No GU call while borrowing HUB. Only a confirmed 64:1 + packed 220
    // authorizes clip 63 and suspension of ordinary hits.
    unsafe {
        if REACT_BANKS.encode(hunter_actor,0,SLOT_CARRY_STRUGGLE).is_none(){return false;}
        gu_force_sheathe(hunter_actor);
        if !hold_air_motion(hunter_actor,ctx.yaw()) {return false;}
    }
    HUB.with(|hub|{
        hub.pending.retain(|v|v.hunter_actor!=hunter_actor);
        hub.carries.push(CarryState{hunter_actor,grabber_actor,grabber_spawn,anchor,initial_yaw:ctx.yaw(),
            phase:CarryPhase::Carried{elapsed:0.,motion_started:true}});
    });
    true
}

/// Clear all active reaction windows & carries (called on quest end / monster destroy).
fn release_hunter(hunter:u32) {
    if let Some(h)=unsafe{Hunter::local()} && h.actor_address()==hunter && h.is_quest()
        && unsafe{h.is_alive()} && h.current_action().0!=256 {
        unsafe { gu_clear_restraint(hunter); gu_finish_ground_state(hunter); }
    }
}

// A departed carrier may release a live capture, never a fall already in progress.
pub fn release_grabber(actor:u32) {
    let hunter=HUB.with(|hub| {
        let i=hub.carries.iter().position(|c| c.grabber_actor==actor && matches!(c.phase,CarryPhase::Carried{..}))?;
        Some(hub.carries.swap_remove(i).hunter_actor)
    });
    if let Some(h)=hunter {release_hunter(h);}
}

pub fn reset_all() {
    crate::camera::stop_drop_camera();
    if let Some(v)=HUB.with(|h|h.launch.take()) && v.owns() {
        unsafe { air_state(v.actor,0); gu_finish_ground_state(v.actor); }
    }
    let old=HUB.with(|hub|core::mem::take(&mut hub.carries));
    for c in old { release_hunter(c.hunter_actor); }
    HUB.with(|hub| {
        hub.struck_by_roar.clear();
        hub.resisted.clear();
        hub.solar=None;
        hub.wind_reports=0;
        hub.windows.clear();
        hub.pending.clear();
        hub.cooldowns.clear();
        hub.downs.clear();
        hub.breaths.clear();

        hub.contact_samples=[0;8];
        hub.roar = RoarReport::EMPTY;
    });
}

/// Unified `on_hunter_hit` hook for Frontier species using reactions `165–168`.
/// Installed via `MonsterEntity::on_hunter_hit` (no new raw binary hooks).
pub extern "C" fn on_hunter_hit(ctx: &MonsterContext<'_>, hit: &mut HunterHit<'_>) {
    let hunter = hit.hunter();
    if !hunter.is_quest() || !unsafe { hunter.is_alive() } {
        return;
    }
    let hunter_addr = hunter.actor_address();
    if is_hunter_grabbed(hunter_addr) {
        unsafe { clear_gu_pending_hit(hunter_addr, hit) };
        return;
    }

    let owner = ctx.actor_address();
    let hde_rx = hit.hit_reaction();
    let hde_pwr = hit.hit_power();
    // Only the zero-power normal companions (SDT 59/60/61). Never
    // suppress a damaging palm, projectile, grab or the solar launch.
    if hde_pwr==0 && matches!(hde_rx,43|18) && HUB.with(|hub|hub.protected(hunter)) {
        unsafe { clear_gu_pending_hit(hunter_addr,hit); }
        return;
    }
    // Compare accepted GU contacts with the queued player reaction.
    // Bound to two samples per signature per hunt, never a per-frame trace.
    let sample=match (hde_rx,hde_pwr) {
        (0,0)=>Some(0), (2,60)=>Some(1), (2,70)=>Some(2), (2,80)=>Some(3),
        (2,90)=>Some(4), (2|3,100)=>Some(5), _=>None,
    };
    let report=|idx:usize,repeat:bool|{
        if HUB.with(|hub|{
            if hub.contact_samples[idx]>=2 {return false;}
            hub.contact_samples[idx]+=1;
            true
        }) {
            let ch=ctx.character();
            forge::log::prelude::info!("em240 contact mot={} key={} serial={} power={} rx={} queued={} hunter={:?} repeat={}",
                ch.packed_motion(),ch.motion_frame().frame as i32,hit.hit_serial(),hde_pwr,
                hde_rx,hit.reaction(),hit.hunter_action(),repeat);
        }
    };
    // FZ 81169B40 uses a shared attack ID. Match the exact emitted serial,
    // never cancel an unrelated hit with the same HDE reaction and power.
    if hde_rx==2 && matches!(hde_pwr,60|80) {
        let serial=hit.hit_serial();
        let repeat=HUB.with(|hub| {
            let Some(b)=hub.breaths.iter_mut().find(|b|b.owner==owner
                && (b.group==1)==(hde_pwr==80) && b.serials.iter().any(|&(_,n)|n==serial)) else {return false};
            if b.struck.contains(&hunter_addr) {return true;}
            b.struck.push(hunter_addr);
            false
        });
        if repeat {report(6,true);unsafe{clear_gu_pending_hit(hunter_addr,hit)};return;}
    }
    if let Some(idx)=sample {report(idx,false);}
    // Match active special window on this owner OR exclusive Guanzorumu HDE (rx, pwr) rows:
    // - `ATTACK_SDT_5`  (Super Roar   165): hde_rx = 47, hde_pwr = 10
    // - `ATTACK_SDT_7`  (Super Tremor 166): hde_rx = 19, hde_pwr = 10
    // - `ATTACK_SDT_8`  (Super Wind   167): hde_rx =  7, hde_pwr = 10
    // - `ATTACK_SDT_40` (Egy Grab     168): hde_rx =  0, hde_pwr =  0
    let matched = HUB.with(|hub| {
        if hde_pwr==0 && hde_rx==2 && hub.solar==Some((owner,hit.hit_serial())) {
            return Some(SpecialKind::Solar);
        }
        if hde_pwr == 0 && hde_rx == 0 {
            if let Some(w) = hub.windows.iter().find(|w| {
                w.owner_actor == owner && matches!(w.kind, SpecialKind::CarryGrab { .. })
            }) {
                return Some(w.kind);
            }
        }
        if hde_rx == 47 && hde_pwr == 10 {
            return Some(SpecialKind::SuperRoar);
        }
        if hde_rx == 19 && hde_pwr == 10 {
            return Some(SpecialKind::SuperTremor);
        }
        if hde_rx == 7 && hde_pwr == 10 {
            return Some(SpecialKind::SuperWind);
        }
        None
    });

    let Some(kind) = matched else {
        crate::contact_readback::contact(ctx,hit);
        return;
    };

    if kind==SpecialKind::Solar {
        // A successful native 22 contact is mandatory. Do not fabricate a map-wide hit.
        if !unsafe {Hunter::local()}.is_some_and(|h|h.actor_address()==hunter_addr) {
            hit.set_reaction(3);
            return;
        }
        if !HUB.with(|hub|hub.solar.take().is_some()) {return;}
    }
    let incoming=hit.incoming_yaw();
    // Always cancel GU's native hit-damage/reaction record first so residual `WorldAttack` frames
    // or airborne-immune Super Tremor contacts never leak HP drain or standing flinches.
    unsafe { clear_gu_pending_hit(hunter_addr, hit) };

    let m_pos = ctx.simulation_position();
    let h_pos = hit.hunter_position();
    let face_monster_yaw = if kind==SpecialKind::SuperRoar {incoming.wrapping_add(0x8000)} else {
        Bearing::between_xz((h_pos[0], h_pos[2]), (m_pos[0], m_pos[2]))
        .yaw
        .units()};
    let away_monster_yaw = face_monster_yaw.wrapping_add(0x8000);
    let hunter_yaw = hit.hunter_yaw();

    match kind {
        SpecialKind::Solar => {
            HUB.with(|hub|{
                hub.pending.retain(|p|p.hunter_actor!=hunter_addr);
                hub.pending.push(PendingImpulse{hunter_actor:hunter_addr,face_monster_yaw,
                    away_monster_yaw,hunter_yaw,kind,delay_frames:0.});
            });
        }
        SpecialKind::SuperRoar | SpecialKind::SuperWind => {
            HUB.with(|hub| {
                if hub.occupied(hit.hunter(),kind)
                {
                    return;
                }
                if kind==SpecialKind::SuperRoar && hub.roar.active {
                    forge::log::prelude::info!("em240 jet GU serial={} incoming={} hunter={:?}",
                        hit.hit_serial(),incoming,h_pos.map(|v|v as i32));
                }
                let delay_frames = if matches!(kind, SpecialKind::SuperWind) {
                    4.0
                } else {
                    0.0
                };
                if kind!=SpecialKind::SuperRoar {hub.arm_cooldown(hunter_addr,kind,HIT_COOLDOWN_FRAMES);}
                hub.pending.push(PendingImpulse {
                    hunter_actor: hunter_addr,
                    face_monster_yaw,
                    away_monster_yaw,
                    hunter_yaw,
                    kind,
                    delay_frames,
                });
            });
        }
        SpecialKind::SuperTremor => {
            // MHF-Z `sub_8169083C`: airborne hunters (`+9477 == 2`) ignore Super Tremor completely.
            if hit.is_hunter_airborne() {
                return;
            }
            HUB.with(|hub| {
                if hub.occupied(hit.hunter(),kind)
                {
                    return;
                }
                hub.arm_cooldown(hunter_addr,kind,HIT_COOLDOWN_FRAMES);
                hub.pending.push(PendingImpulse {
                    hunter_actor: hunter_addr,
                    face_monster_yaw,
                    away_monster_yaw,
                    hunter_yaw,
                    kind,
                    delay_frames: 4.0,
                });
            });
        }
        SpecialKind::CarryGrab { grabber_actor } => {
            if grabber_actor==ctx.actor_address() && grab_contact(ctx,hunter_addr) {
                start_grab_carry(ctx,hunter_addr);
            }
        }
    }
}

// WorldAttack row 22 shares its zero-power signature with other attacks.
// The SDK assigns the serial synchronously in 168BE8, like record_breath.
pub fn record_solar(owner:u32) {
    let pool=unsafe{*((text_addr()+0x1857830) as *const u32)};
    if pool!=0 {
        let serial=unsafe{core::ptr::read_volatile((pool+8236) as *const u16)};
        HUB.with(|hub|hub.solar=Some((owner,serial)));
    }
}

struct Launch {
    actor:u32, packed:u16, slot:u8, origin:[f32;3],
    horizontal_speed:f32,
    age:f32, blocked_at:Option<f32>,report:bool,
}
impl Launch {
    fn owns(&self)->bool {
        unsafe{Hunter::local()}.is_some_and(|h| h.actor_address()==self.actor && h.is_quest()
            && unsafe{h.is_alive()} && h.area()==1 && h.current_action()==(64,1)
            && h.character().packed_motion()==self.packed && !h.character().motion_frame().ended)
    }
    // FZ 8183E844 adds acceleration before moving. Interpolate between
    // adjacent integer ticks, never store the velocity of a fractional step.
    fn height(&self,t:f32)->f32 {
        let tri=|x:f32|{let n=(x as u32) as f32; (n+1.)*(x-0.5*n)};
        if self.slot==5 {18.*t-(4./11.)*tri(t)}
        else {15.*t-tri(t)-9.*self.blocked_at.map_or(0.,|b|tri((t-b).max(0.)))}
    }
}
unsafe fn air_state(actor:u32,state:u32) {
    unsafe {
        let f:unsafe extern "C" fn(u32,u32)->u32=core::mem::transmute(text_addr()+0x2A8E08);
        f(actor,state);
    }
}
unsafe fn start_launch(actor:u32,slot:u8) {
    let Some(h)=(unsafe{Hunter::local()}) else {return;};
    if h.actor_address()!=actor {return;}
    let mut v=Launch{actor,slot,origin:h.character().position(),packed:h.character().packed_motion(),
        horizontal_speed:if slot==5 {0.} else if unsafe{h.has_skill(WIND_LOW)} {63.} else {90.},
        age:0.,blocked_at:None,report:false};
    if !v.owns(){return;}
    unsafe {air_state(actor,2);}
    v.report=HUB.with(|h|{
        if slot==5 {return true;}
        if h.wind_reports>=3 {return false;}
        h.wind_reports+=1;true
    });
    if v.report {forge::log::prelude::info!("em240 launch slot={} origin={:?}",slot,v.origin);}
    HUB.with(|h|h.launch=Some(v));
}

fn update_launch(dt:f32) {
    use mhgu_sdk::weapon::style::movement;
    let Some(mut v)=HUB.with(|h|h.launch.take()) else{return;};
    if !v.owns() {return;}
    let actor=v.actor;
    let solar=v.slot==5;
    let old=v.age;
    let end=if solar {95.}else{29.};
    v.age=(old+dt*0.5).min(end);
    let sign=if v.slot==SLOT_SUPER_WIND_FRONT {-1.}else{1.};
    let forward=if solar || v.blocked_at.is_some(){0.}else{sign*v.horizontal_speed*(v.age-old)};
    unsafe {
        // 817FF37A: +4 HP loss per ascending source tick from SD146[22]+20.
        // Keep the same nonlethal floor as other special reactions in this pack.
        if solar {
            let n=(v.age as i16).min(49)-(old as i16).min(49);
            if n>0 {apply_non_lethal_chip(actor,4*n);}
        }
        if *((actor+9477) as *const u8)!=2 {air_state(actor,2);}
        let pos=*((actor+64) as *const [f32;3]);
        let dy=v.origin[1]+v.height(v.age)-pos[1];
        let tolerance=if solar {63.}else{0.};
        let step=movement::advance_airborne(actor,[0.;3],[0.;3],[forward,dy],
            if v.age>=if solar {50.}else{15.} {Some(tolerance)}else{None});
        if step.blocked && !solar && v.blocked_at.is_none() {
            v.blocked_at=Some((v.age as u32).max(1) as f32);
        }
        let mut at=*((actor+64) as *const [f32;3]);
        if !stage439::inside_arena_floor(at[0],at[2]) {
            // Do not teleport through a solid perimeter during a long frame.
            at[0]=pos[0];at[2]=pos[2];
            *((actor+64) as *mut [f32;3])=at;
            if v.blocked_at.is_none(){v.blocked_at=Some(v.age);}
        }
        if !step.landed && v.age<end {
            align_render_root(actor,at);
            HUB.with(|h|h.launch=Some(v));
            return;
        }
        if !step.landed {
            let ground=*((actor+4336) as *const f32);
            at[1]=if ground.is_finite(){ground}else{v.origin[1]};
            if !movement::recover_airborne(actor,at) {air_state(actor,0);}
        }
        align_render_root(actor,*((actor+64) as *const [f32;3]));
        if !solar {
            // LMT 2/3 contain 81 GU frames of flight then 1183/1186.
            // Seek the roll on actual contact, then return root movement to GU.
            play_packed_layer0(actor,v.packed,81.,2.,false);
        }
        let configure:unsafe extern "C" fn(u32,u32,u32,u32)=core::mem::transmute(text_addr()+0x282FD8);
        configure(actor,0,1,0);
        if v.report {forge::log::prelude::info!("em240 landed slot={} tick={} wall={} native={}",
            v.slot,v.age as u32,v.blocked_at.is_some(),step.landed);}
    }
}

/// Advance all special reactions and carry-drop state machines once per game frame.
/// Single owner is the local em240 action tick.
pub fn tick_reactions(dt: f32, frame_stamp: u32) {
    if !mhgu_sdk::service::on_game_thread() || dt <= 0.0 || !dt.is_finite() {
        return;
    }

    crate::camera::service_cart(dt);
    update_downs();
    update_launch(dt);
    let (impulses, carries) = HUB.with(|hub| {
        if hub.last_frame_stamp == frame_stamp {
            return (Vec::new(), Vec::new());
        }
        hub.last_frame_stamp = frame_stamp;
        hub.windows.retain_mut(|w| {
            w.ttl_frames -= dt;
            w.ttl_frames > 0.0
        });
        hub.cooldowns.retain_mut(|c| {
            c.1 -= dt;
            c.1 > 0.0
        });
        let mut impulses = Vec::new();
        let mut i = 0;
        while i < hub.pending.len() {
            if hub.pending[i].delay_frames > dt {
                hub.pending[i].delay_frames -= dt;
                i += 1;
            } else {
                impulses.push(hub.pending.swap_remove(i));
            }
        }
        let carries = core::mem::take(&mut hub.carries);
        (impulses, carries)
    });

    // 1. Dispatch queued Super Roar / Super Tremor / Super Wind authentic MHF-Z skeletal reactions.
    for imp in impulses {
        let Some(h) = (unsafe { Hunter::from_raw(imp.hunter_actor) }) else {
            continue;
        };
        if !h.is_quest() || !unsafe {h.is_alive()} || h.area()!=1
            || carries.iter().any(|c|c.hunter_actor==imp.hunter_actor) {
            continue;
        }
        // Physical damage blowback priority: if GU's native WorldAttack collision ALREADY blew the hunter
        // away during the 4-frame window (setting `+10058` bit 0 downed-invuln or `+11072` evade/hit invuln),
        // do NOT overwrite real physical slam damage/knockback with a 0-damage tremor/wind reaction!
        if !matches!(imp.kind, SpecialKind::SuperRoar | SpecialKind::Solar)
            && unsafe {
                (*((imp.hunter_actor + 10058) as *const u8) & 1 != 0)
                    || (*((imp.hunter_actor + 11072) as *const f32) > 0.0)
            }
        {
            continue;
        }
        if matches!(imp.kind,SpecialKind::SuperRoar|SpecialKind::SuperWind|SpecialKind::SuperTremor)
            && HUB.with(|hub|hub.protected(h)) {continue;}
        // Both the swept geometry and SDK hit callback converge here.
        // Use GU 64:12 (roar 43), 64:21 (tremor 18), 64:17 (wind 6).
        // Do not feed the ordinary response back through the immunity test.
        if let Some(slot)=ordinary_slot(h,imp.kind) {
            if imp.kind==SpecialKind::SuperRoar {
                HUB.with(|hub| {
                    hub.arm_cooldown(imp.hunter_actor,imp.kind,HIT_COOLDOWN_FRAMES);
                    hub.struck_by_roar.push(imp.hunter_actor);
                });
            }
            unsafe {
                gu_force_reaction(imp.hunter_actor,imp.face_monster_yaw,slot,slot,0);
                resist_once(h,slot as u16);
                // Wind normally faces the source via pending-hit yaw. Direct
                // waves have no pending record, so align only an accepted slot.
                if slot==17 && h.current_action()==(64,17) {
                    let yaw=u32::from(imp.face_monster_yaw);
                    *((imp.hunter_actor+4076) as *mut u32)=yaw;
                    *((imp.hunter_actor+5280) as *mut u32)=yaw;
                }
            }
            continue;
        }
        unsafe {
            match imp.kind {
                // `165` Super Roar (`2:B9`, `Slot 0` = `1179 -> loop -> 1180`):
                // Faces into the received attack, keeps weapon drawn, `-10` non-lethal HP chip, collapses onto
                // ground covering ears, writhes on floor, pushes back up.
                SpecialKind::SuperRoar => {
                    HUB.with(|hub|if hub.roar.active {hub.roar.consumed+=1;});
                    let started = enter_mhfz_hunter_reaction(
                        imp.hunter_actor,
                        imp.face_monster_yaw,
                        SLOT_SUPER_ROAR,
                        true,
                        true,
                        15,
                        15,
                        0,
                    );
                    if started {
                        if h.has_skill(EARPLUGS) {resist_once(h,1);}
                        apply_non_lethal_chip(imp.hunter_actor,10);
                        HUB.with(|hub| {
                            hub.arm_cooldown(imp.hunter_actor,imp.kind,HIT_COOLDOWN_FRAMES);
                            if hub.roar.active {hub.roar.applied+=1;}
                            if !hub.struck_by_roar.contains(&imp.hunter_actor) {hub.struck_by_roar.push(imp.hunter_actor);}
                        });
                    } else {
                        // GU slot 15 fallback already issued. Suppress repeats only in this wave.
                        HUB.with(|hub|hub.struck_by_roar.push(imp.hunter_actor));
                    }
                }
                // `166` Super Tremor (`2:BA`, `Slot 1` = `1177 -> loop -> 1178`):
                // Forces weapon sheathe, `-10` non-lethal HP chip, bounces 167.4 cm up off the ground,
                // crashes flat, scrambles back up.
                SpecialKind::SuperTremor => {
                    apply_non_lethal_chip(imp.hunter_actor, 10);
                    gu_force_sheathe(imp.hunter_actor);
                    enter_mhfz_hunter_reaction(
                        imp.hunter_actor,
                        imp.hunter_yaw,
                        SLOT_SUPER_TREMOR,
                        true,
                        true,
                        22,
                        22,
                        0,
                    );
                }
                // `167` Super Wind (`2:BB` Front `1181->1183` / `2:BC` Back `1184->1186`):
                // Forces sheathe, `-10` non-lethal HP chip, launches ~10.5 m outward away from monster.
                SpecialKind::Solar => {
                    gu_force_sheathe(imp.hunter_actor);
                    if enter_mhfz_hunter_reaction(imp.hunter_actor,imp.away_monster_yaw,5,false,false,6,7,1) {
                        start_launch(imp.hunter_actor,5);
                    } else {forge::log::prelude::info!("em240 solar GU fallback");}
                }
                SpecialKind::SuperWind => {
                    gu_force_sheathe(imp.hunter_actor);
                    let facing_into_wind = (imp.hunter_yaw.wrapping_sub(imp.face_monster_yaw)
                        as i16)
                        .unsigned_abs()
                        <= 0x4000;
                    let (yaw, slot) = if facing_into_wind {
                        (imp.face_monster_yaw, SLOT_SUPER_WIND_FRONT)
                    } else {
                        (imp.away_monster_yaw, SLOT_SUPER_WIND_BACK)
                    };
                    let local=Hunter::local().is_some_and(|h|h.actor_address()==imp.hunter_actor);
                    if enter_mhfz_hunter_reaction(imp.hunter_actor,yaw,slot,!local,true,6,7,1) {
                        if h.has_skill(WIND_LOW) {resist_once(h,1);}
                        apply_non_lethal_chip(imp.hunter_actor,10);
                        if local {start_launch(imp.hunter_actor,slot);}
                    }
                }
                SpecialKind::CarryGrab { .. } => {}
            }
        }
    }

    // 2. Advance active Carry-and-Drop (`168` -> `2:BD` `plcom 220` -> `3:9`) instances.
    let mut survivors = Vec::new();
    for mut carry in carries {
        let Some(h) = (unsafe { Hunter::local() }).filter(|v|v.actor_address()==carry.hunter_actor) else {
            crate::camera::stop_drop_for(carry.hunter_actor);
            continue;
        };
        if !h.is_quest() || h.area()!=1 {
            crate::camera::stop_drop_for(carry.hunter_actor);
            continue;
        }
        let is_local = unsafe { Hunter::local() }
            .is_some_and(|local| local.actor_address() == carry.hunter_actor);
        let in_faint_group = unsafe { *((carry.hunter_actor + 9478) as *const u16) == 256 };
        if in_faint_group {
            if is_local {
                crate::camera::stop_drop_camera();
            }
            continue;
        }
        match carry.phase {
            CarryPhase::Carried {
                mut elapsed,
                mut motion_started,
            } => {
                if !unsafe { h.is_alive() } {
                    continue;
                }
                elapsed += dt;
                let grabber = crate::coop::live_carrier(carry.grabber_actor)
                    .then(||unsafe {MonsterContext::from_raw(carry.grabber_actor)}).flatten()
                    .filter(|g|g.spawn()==carry.grabber_spawn);
                let Some(g) = grabber else {
                    unsafe {
                        gu_clear_restraint(carry.hunter_actor);
                        gu_finish_ground_state(carry.hunter_actor);
                    }
                    continue;
                };
                // Loss of the carrier only releases a hunter still in its claws.
                if g.kind()!=crate::em241_port::SPECIES || !g.in_active_area()
                    || g.character().area()!=1 || h.area()!=1 || g.health().0==0 {
                    unsafe {
                        gu_clear_restraint(carry.hunter_actor);
                        gu_finish_ground_state(carry.hunter_actor);
                    }
                    continue;
                }

                // MHF-Z `sub_8108C5FA` / `2:BD`: bind hunter to `lerp(bone25, bone29, 0.5) + rot_yaw(0, 0, 100)`.
                let base_pos = match (
                    g.character().joint_transform(25),
                    g.character().joint_transform(29),
                ) {
                    (Some(m25), Some(m29)) => [
                        0.5 * (m25[12] + m29[12]),
                        0.5 * (m25[13] + m29[13]),
                        0.5 * (m25[14] + m29[14]),
                    ],
                    _ => {
                        unsafe {
                            gu_clear_restraint(carry.hunter_actor);
                            gu_finish_ground_state(carry.hunter_actor);
                        }
                        continue;
                    }
                };
                let yaw = g.yaw();
                let bind_pos = world_offset(base_pos, Angle::from_units(yaw), [0.0, 0.0, 100.0]);
                unsafe {
                    if !motion_started { gu_force_sheathe(carry.hunter_actor); }
                    motion_started=hold_air_motion(carry.hunter_actor,carry.initial_yaw);
                    if !motion_started {
                        release_hunter(carry.hunter_actor);
                        continue;
                    }
                    set_hunter_pose(carry.hunter_actor, bind_pos, carry.initial_yaw, true);
                }

                // Exact MHF-Z `sub_8169FB54 == 0` equivalent: crossed outside `st439` playable floor!
                if !stage439::inside_arena_floor(bind_pos[0], bind_pos[2]) {
                    unsafe {
                        gu_clear_restraint(carry.hunter_actor);
                        motion_started=hold_air_motion(carry.hunter_actor,carry.initial_yaw);
                    }
                    if is_local {
                        let cam=crate::camera::follow_drop(carry.hunter_actor,bind_pos,yaw,0.);
                        forge::log::prelude::info!("em240 abyss release={:?} yaw={} camera={:?} falling={} layer={}",
                            bind_pos.map(|v|v as i32),yaw,cam,motion_started,h.character().packed_motion());
                    }
                    carry.phase=CarryPhase::Dropping{origin:bind_pos,yaw,elapsed:0.};
                } else {
                    carry.phase = CarryPhase::Carried {
                        elapsed,
                        motion_started,
                    };
                }
                survivors.push(carry);
            }
            CarryPhase::Dropping {origin,yaw,mut elapsed} => {
                let previous=elapsed;
                elapsed+=dt;
                if elapsed < DROP_TICKS*2. {
                    let tick=elapsed*0.5;
                    let pos=drop_point(origin,yaw,tick);
                    let actual=h.character().position();
                    unsafe {
                        hold_air_motion(carry.hunter_actor,carry.initial_yaw);
                        set_hunter_pose(carry.hunter_actor,pos,carry.initial_yaw,true);
                    }
                    if is_local {
                        let cam=crate::camera::follow_drop(carry.hunter_actor,origin,yaw,tick);
                        if [60.,180.,280.].iter().any(|&t|previous<t && elapsed>=t) {
                            forge::log::prelude::info!("em240 abyss tick={} root_before={:?} target={:?} camera={:?} action={:?} layer={} frame={}",
                                tick as i32,actual.map(|v|v as i32),pos.map(|v|v as i32),cam,h.current_action(),h.character().packed_motion(),h.character().motion_frame().frame as i32);
                        }
                    }
                    carry.phase=CarryPhase::Dropping{origin,yaw,elapsed};
                    survivors.push(carry);
                } else {
                    // Only continue an owned shot. Cart progression is entirely native.
                    if is_local {crate::camera::follow_drop(carry.hunter_actor,origin,yaw,150.);}
                    // Retire the capture now. GU owns the rest of the cart.
                    unsafe {gu_fatal_drop_cart(carry.hunter_actor,carry.anchor);}
                    crate::camera::service_cart(0.);
                }
            }
        }
    }

    if !survivors.is_empty() {
        HUB.with(|hub| hub.carries.extend(survivors));
    }
}
