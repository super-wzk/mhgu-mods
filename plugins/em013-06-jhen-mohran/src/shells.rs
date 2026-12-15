//! SDK MWS1 monster shell attack bridge for Jhen Mohran (replaces hooks #65/#66/#67/#69).
use core::sync::atomic::{AtomicBool, Ordering};
use mhgu_sdk::{
    combat::collision::HitShape,
    monster::{
        context::MonsterContext,
        world::{WorldCapsuleSweep, WorldShellAttack},
    },
};

const JHEN_SHELL_HTS_PATH: &core::ffi::CStr = c"jhen\\shell\\shl_hitsize";

static ERROR_LOGGED: AtomicBool = AtomicBool::new(false);

fn report(msg: &str) {
    if !ERROR_LOGGED.swap(true, Ordering::Relaxed) {
        forge::log::prelude::error!("jhen mws1: {msg}");
    }
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn jhen_mws_preload() -> u8 {
    u8::from(unsafe { HitShape::load(JHEN_SHELL_HTS_PATH) }.is_some())
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn jhen_mws_spawn_one(
    actor: u32,
    hds_row: *const u8,
    hts_grp: u8,
    serial: u16,
) -> u32 {
    unsafe { spawn_shell(actor,hds_row,hts_grp,serial,JHEN_SHELL_HTS_PATH,31) }
}

unsafe fn spawn_shell(actor:u32,hds_row:*const u8,hts_grp:u8,serial:u16,
                      path:&'static core::ffi::CStr,targets:u8) -> u32 {
    if hds_row.is_null() {
        return 0;
    }
    let Some(ctx) = (unsafe { MonsterContext::from_raw(actor) }) else {
        return 0;
    };
    if !ctx.locally_owned() || ctx.health().0 == 0 {
        return 0;
    }
    let Some(shape) = (unsafe { HitShape::load(path) }) else {
        report("shell hitsize unavailable");
        return 0;
    };
    let mut row = [0u8; 56];
    unsafe { core::ptr::copy_nonoverlapping(hds_row, row.as_mut_ptr(), 56) };
    let attack = WorldShellAttack {
        row,
        hts: shape.as_raw(),
        group: hts_grp,
        targets,
        monster_reaction: 255,
    };
    match unsafe { ctx.spawn_world_shell_group(&attack, 1, serial) } {
        Some(id) => id,
        None => {
            report("MWS1 spawn_world_shell_group rejected");
            0
        }
    }
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn jhen_mws_sweep_one(
    actor: u32,
    id: u32,
    shape: *const WorldCapsuleSweep,
) -> u8 {
    if id == 0 || shape.is_null() {
        return 0;
    }
    let Some(ctx) = (unsafe { MonsterContext::from_raw(actor) }) else {
        return 0;
    };
    if !ctx.locally_owned() || ctx.health().0 == 0 {
        ctx.cancel_world_attack(id);
        return 0;
    }
    let sweep = unsafe { &*shape };
    u8::from(ctx.sweep_world_attack(id, sweep))
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn jhen_mws_cancel(actor: u32, id: u32) {
    if id == 0 {
        return;
    }
    if let Some(ctx) = unsafe { MonsterContext::from_raw(actor) } {
        ctx.cancel_world_attack(id);
    }
}

// Private MH4U uShell012/2 and uShell020. The common release observer
// services all three species. Only the flight model uses a draw adapter.
use alloc::vec::Vec;
use mhgu_sdk::{particle::{self, Anchor, Bank, DrawModel, ModelRenderer}, sync::Shared};
const DH_HTS:&core::ffi::CStr=c"dh068\\shell\\hitsize";
static ROCK:Bank=Bank::new(c"effect\\pel\\dh068\\rock",&[5,0,1,0,6,0,1,0,0,0,1,0,7,0,1,0,10,0,1,0,12,0,1,0,33,0,1,0,40,0,1,0,41,0,1,0,17,0,1,0,1,0,1,0,2,0,1,0,3,0,1,0,42,0,1,0]);
// Only publish milestone bits from the drawing thread. All logging is on
// the owning monster's update thread.
use core::sync::atomic::AtomicU32;
static FLIGHT_DRAW:AtomicU32=AtomicU32::new(0);
#[unsafe(no_mangle)]
extern "C" fn dh_flight_draw_state()->u32 { FLIGHT_DRAW.load(Ordering::Relaxed) }

static BOUND:AtomicBool=AtomicBool::new(false);
static TRACKED:AtomicBool=AtomicBool::new(false);
static LIVE:Shared<Vec<(u32,u32,[f32;3])>>=Shared::new(Vec::new());

pub(super) fn released(unit:u32) {
    if !TRACKED.load(Ordering::Acquire) {return}
    LIVE.with(|live|{
        if let Some(index)=live.iter().position(|v|v.0==unit) {
            live.swap_remove(index);
            TRACKED.store(!live.is_empty(),Ordering::Release);
        }
    });
}
unsafe extern "C" fn flight_model(params:u32)->bool {
    unsafe { particle::model_path_starts_with(params,b"effect\\base\\em\\dh068\\rk_dh068\0") ||
        particle::model_path_starts_with(params,b"effect\\base\\em\\dh068\\pl_dh068\0") }
}
unsafe extern "C" fn draw_rock(native:DrawModel,generator:u32,params:u32,context:u32,gain:u32)->u32 {
    // Shen Test-008. Never treat the emitter as an old uMhEffectEfl.
    unsafe {
        let mut state=1u32;
        let child=((generator+8) as *const u32).read_unaligned();
        if child!=0 {
            let sample=LIVE.with(|v| v.iter().find(|&&(unit,_,_)|
                ((unit+0x150) as *const u32).read_unaligned()==child ||
                ((unit+0x154) as *const u32).read_unaligned()==child).map(|v|v.2));
            if let Some([x,y,z])=sample {
                state|=2;
                let p=((generator+0xb0) as *const u32).read_unaligned();
                if p!=0 && ((p+4) as *const u32).read_unaligned()==0 &&
                    ((generator+0xd0) as *const u16).read_unaligned()==1 {
                    state|=4;
                    for offset in [0x20,0x30] {
                        ((p+offset) as *mut [f32;4]).write_unaligned([x,y,z,0.]);
                    }
                }
            }
        }
        if particle::model_path_starts_with(params,b"effect\\base\\em\\dh068\\pl_dh068\0") {
            state <<= 3;
        }
        if FLIGHT_DRAW.load(Ordering::Relaxed)&state!=state {
            FLIGHT_DRAW.fetch_or(state,Ordering::Relaxed);
        }
        native(generator,context,gain)
    }
}
static MODEL:ModelRenderer=ModelRenderer{matches:flight_model,draw:draw_rock};

#[unsafe(no_mangle)]
unsafe extern "C" fn dh_rock_preload(){
    super::ensure_fx_observer();
    if !BOUND.load(Ordering::Acquire) && particle::bind_model(&MODEL) {
        BOUND.store(true,Ordering::Release);
    }
    unsafe {ROCK.preload();let _=HitShape::load(DH_HTS);}
}
// 835594 reattaches the three type-28 slots. Bank owns the joint
// transform and the release observer removes each expired handle.
#[unsafe(no_mangle)]
unsafe extern "C" fn dh_board_mark(actor:u32,key:u32,bone:u32,offset:&[f32;3])->u32 {
    if !super::FX_OBSERVER_READY.load(Ordering::Acquire) { return 0 }
    if let Some(unit)=LIVE.with(|v|v.iter().find(|e|e.1==key).map(|e|e.0)) { return unit }
    let Some(ctx) = (unsafe {MonsterContext::from_raw(actor)}) else {return 0};
    let Some(parent) = ctx.character().particle_parent() else {return 0};
    let mut unit=0;
    unsafe {
        ROCK.emit_tracked(13,Anchor::JointPose{parent,joint:bone as i16,offset:Some(*offset)},|u|{
            LIVE.with(|v|{v.push((u,key,*offset));TRACKED.store(true,Ordering::Release);});
            unit=u;
        });
    }
    unit
}
// MH4U 82E460. Selector 17 is EFL 021. The native attachment
// resolves the joint ID through the parent's map (4 -> ordinal 6).
#[unsafe(no_mangle)]
unsafe extern "C" fn dh_siege_dust(actor:u32,early:u32) {
    let Some(ctx) = (unsafe {MonsterContext::from_raw(actor)}) else {return};
    let Some(parent) = ctx.character().particle_parent() else {return};
    if !super::FX_OBSERVER_READY.load(Ordering::Acquire) {return}
    // FD0B94[27] = 55/1, 1B2FE4 converts source joint 255 to -1.
    let (route,joint,key)=if early!=0 {(10,-1,u32::MAX-1)} else {(9,4,u32::MAX)};
    unsafe {
        ROCK.emit_tracked(route,Anchor::JointPose{parent,joint,offset:None},|unit|{
            LIVE.with(|v|{v.push((unit,key,[0.;3]));TRACKED.store(true,Ordering::Release);});
        });
    }
}
#[unsafe(no_mangle)]
unsafe extern "C" fn dh_rock_attack(actor:u32,row:*const u8,grp:u8,serial:u16)->u32{
    // C736E4 uses one owner for both sides. MWS1 and our independent
    // GU receiver have distinct owners, so 16B15C cannot reject self.
    // Exclude receiver mask 8 from the outgoing pillar sweep only.
    let targets=if grp==0 {31 & !8} else {31};
    unsafe {spawn_shell(actor,row,grp,serial,DH_HTS,targets)}
}
#[unsafe(no_mangle)]
unsafe extern "C" fn dh_rock_contact(actor:u32,id:u32)->i32 {
    unsafe {MonsterContext::from_raw(actor)}.and_then(|ctx|ctx.world_attack_contact(id))
        .map_or(-1,i32::from)
}
#[unsafe(no_mangle)]
unsafe extern "C" fn dh_rock_pose(key:u32,route:u32,pos:&[f32;3],angles:&[u16;3])->u32 {
    if !super::FX_OBSERVER_READY.load(Ordering::Acquire) { return 0 }
    let existing=LIVE.with(|v|v.iter_mut().find(|e|e.1==key).map(|v|{v.2=*pos;v.0}));
    if let Some(unit)=existing {
        unsafe {
            if route>=7 || route==2 { particle::pose_world_unit(unit,*pos,*angles); }
            else { particle::move_world_unit(unit,*pos); }
        }
        return unit
    }
    // Moving a live siege emitter must never recreate an expired particle.
    if route==u32::MAX { return 0 }
    let mut unit=0;
    unsafe {
        // C62588 writes a world pose and an explicit uniform scale.
        // Unlike flight, the burst has no next tick to publish its pose.
        let anchor=if route==1 {
            Anchor::ScaledWorld{position:*pos,angles:*angles,scale:1.0}
        } else { Anchor::RotatedWorld(*pos,*angles) };
        ROCK.emit_tracked(route as usize,anchor,|u|{
            if route==1 { particle::pose_world_unit(u,*pos,*angles); }
            LIVE.with(|v|{v.push((u,key,*pos));TRACKED.store(true,Ordering::Release);});
            unit=u;
        });
    }
    unit
}
#[unsafe(no_mangle)]
unsafe extern "C" fn dh_rock_stop(key:u32) {
    let unit=LIVE.with(|v|v.iter().find(|e|e.1==key).map(|v|v.0));
    if let Some(unit)=unit {
        released(unit);
        unsafe {particle::stop_unit(unit)};
    }
}
#[unsafe(no_mangle)]
unsafe extern "C" fn dh_rock_clear() {
    FLIGHT_DRAW.store(0,Ordering::Relaxed);
    let pending=LIVE.with(core::mem::take);
    TRACKED.store(false,Ordering::Release);
    for (unit,_,_) in pending {unsafe{particle::stop_unit(unit)}}
}
