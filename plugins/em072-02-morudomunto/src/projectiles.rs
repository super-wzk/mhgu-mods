//! SDK-driven projectile visuals (`effect\pel\moru\projectiles`) and MWS1 swept hitboxes
//! (`shell\em\moru\sh00_hitsize`, `sh01_hitsize`, `sh11_hitsize`), replacing all three
//! Shagaru shell classes (`uShellEmBase00` / `01` / `11`) with zero global shell hooks.
use core::{
    ffi::CStr,
    sync::atomic::{AtomicU32, Ordering},
};
use mhgu_sdk::{
    monster::{
        context::MonsterContext,
        world::{WorldCapsuleSweep, WorldShellAttack},
    },
    weapon::style::particle::{self, Anchor, Bank},
};

// Routes in `effect\pel\moru\projectiles` (List 1):
//   0: PEL 1    (Black Rain spear impact burst)
//   1: PEL 90   (Stage-0 Black-Fluid tar pool)
//   2: PEL 91   (Stage-1 standing 3D Black Spikes)
//   3: PEL 121  (Falling 3D Black Rain spear)
//   4: PEL 210  (Chest-claw upward sky fountain)
//   5: PEL 2303 (Standing spike exit fragments)
const ROUTES: [u8; 24] = [
    1, 0, 1, 0,
    90, 0, 1, 0,
    91, 0, 1, 0,
    121, 0, 1, 0,
    210, 0, 1, 0,
    0xff, 0x08, 1, 0,
];

static PROJ_BANK: Bank = Bank::new(c"effect\\pel\\moru\\projectiles", &ROUTES);

static SH00_HDS: &[u8] = include_bytes!("sh00.hds");
static SH01_HDS: &[u8] = include_bytes!("sh01.hds");
static SH11_HDS: &[u8] = include_bytes!("sh11.hds");

const HTS_PATHS: [&CStr; 3] = [
    c"shell\\em\\moru\\sh00_hitsize",
    c"shell\\em\\moru\\sh01_hitsize",
    c"shell\\em\\moru\\sh11_hitsize",
];
const HTS_GROUPS: [u8; 3] = [2, 3, 0];
static HTS_CACHE: [AtomicU32; 3] = [AtomicU32::new(0), AtomicU32::new(0), AtomicU32::new(0)];

const RVA_SRESOURCE: u32 = 0x2126a64;
const RVA_HTS_DTI: u32 = 0x1857810;
const RVA_HTS_VT: u32 = 0x173ebb8;

unsafe fn request_hts(kind: usize) -> u32 {
    if kind >= 3 {
        return 0;
    }
    let base = forge::mem::text_addr();
    let cached = HTS_CACHE[kind].load(Ordering::Acquire);
    let res = if cached != 0 {
        cached
    } else {
        let mgr = unsafe { ((base + RVA_SRESOURCE) as *const u32).read() };
        if mgr < 0x10000 {
            return 0;
        }
        let vt = unsafe { (mgr as *const u32).read() };
        if vt < 0x10000 {
            return 0;
        }
        let get_res: unsafe extern "C" fn(u32, u32, *const i8, u32) -> u32 =
            unsafe { core::mem::transmute(((vt + 0x30) as *const u32).read()) };
        let handle = unsafe { get_res(mgr, base + RVA_HTS_DTI, HTS_PATHS[kind].as_ptr().cast(), 1) };
        if handle < 0x10000 {
            return 0;
        }
        HTS_CACHE[kind].store(handle, Ordering::Release);
        handle
    };
    let vt = unsafe { (res as *const u32).read() };
    let flags = unsafe { ((res + 0x50) as *const u8).read_volatile() };
    if vt != base + RVA_HTS_VT || (flags & 0x50) != 0 || (flags & 1) == 0 {
        return 0;
    }
    res
}

fn hds_row(kind: usize) -> Option<[u8; 56]> {
    let slice = match kind {
        0 => SH00_HDS.get(2 * 56..3 * 56)?,
        1 => SH01_HDS.get(3 * 56..4 * 56)?,
        2 => SH11_HDS.get(0..56)?,
        _ => return None,
    };
    let mut row = [0u8; 56];
    row.copy_from_slice(slice);
    Some(row)
}

pub fn preload() {
    unsafe {
        PROJ_BANK.preload();
        for kind in 0..3 {
            let _ = request_hts(kind);
        }
    }
}

#[unsafe(no_mangle)]
unsafe extern "C" fn moru_proj_emit(
    route: u32,
    pos: *const [f32; 3],
    angles: *const [u16; 3],
    scale_bits: u32,
) -> u32 {
    if pos.is_null() || angles.is_null() || route >= 6 {
        return 0;
    }
    let position = unsafe { *pos };
    let ang = unsafe { *angles };
    let scale = f32::from_bits(scale_bits);
    if !position.iter().all(|v| v.is_finite()) || !scale.is_finite() || scale <= 0.0 {
        return 0;
    }
    let anchor = if (scale - 1.0).abs() > 0.001 {
        Anchor::ScaledWorld { position, angles: ang, scale }
    } else {
        Anchor::RotatedWorld(position, ang)
    };
    let mut out = 0u32;
    unsafe {
        PROJ_BANK.emit_tracked(route as usize, anchor, |unit| {
            out = unit;
        });
    }
    out
}

#[unsafe(no_mangle)]
unsafe extern "C" fn moru_proj_move(unit: u32, pos: *const [f32; 3]) {
    if unit == 0 || pos.is_null() {
        return;
    }
    let position = unsafe { *pos };
    if position.iter().all(|v| v.is_finite()) {
        unsafe { particle::move_world_unit(unit, position) };
    }
}

#[unsafe(no_mangle)]
unsafe extern "C" fn moru_proj_stop(unit: u32) {
    if unit != 0 {
        unsafe { particle::stop_unit(unit) };
    }
}

#[unsafe(no_mangle)]
unsafe extern "C" fn moru_proj_spawn_hit(owner: u32, kind: u32, serial: u32) -> u32 {
    let kind = kind as usize;
    let Some(row) = hds_row(kind) else { return 0; };
    let hts = unsafe { request_hts(kind) };
    if hts == 0 {
        return 0;
    }
    let Some(ctx) = (unsafe { MonsterContext::from_raw(owner) }) else {
        return 0;
    };
    let attack = WorldShellAttack {
        row,
        hts,
        group: HTS_GROUPS[kind],
        targets: 31,
        monster_reaction: 255,
    };
    let ser = (serial & 0xffff) as u16;
    if ser == u16::MAX {
        unsafe { ctx.spawn_world_shell_attack(&attack) }.unwrap_or(0)
    } else {
        unsafe { ctx.spawn_world_shell_group(&attack, 1, ser) }
            .or_else(|| unsafe { ctx.spawn_world_shell_attack(&attack) })
            .unwrap_or(0)
    }
}

#[unsafe(no_mangle)]
unsafe extern "C" fn moru_proj_sweep_hit(
    owner: u32,
    id: u32,
    kind: u32,
    prev: *const [f32; 3],
    curr: *const [f32; 3],
    radius_bits: u32,
    duration_bits: u32,
) -> i32 {
    if id == 0 || prev.is_null() || curr.is_null() {
        return 0;
    }
    let Some(row) = hds_row(kind as usize) else { return 0; };
    let Some(ctx) = (unsafe { MonsterContext::from_raw(owner) }) else {
        return 0;
    };
    let power = u16::from_le_bytes([row[4], row[5]]);
    let status_flags = u32::from_le_bytes([row[16], row[17], row[18], row[19]]);
    let amount = u16::from(row[24]);
    let sweep = WorldCapsuleSweep {
        previous: unsafe { *prev },
        current: unsafe { *curr },
        radius: f32::from_bits(radius_bits),
        duration: f32::from_bits(duration_bits),
        power,
        amount,
        status_flags,
    };
    i32::from(ctx.sweep_world_attack(id, &sweep))
}

#[unsafe(no_mangle)]
unsafe extern "C" fn moru_proj_contact(owner: u32, id: u32) -> i32 {
    if id == 0 {
        return -1;
    }
    unsafe { MonsterContext::from_raw(owner) }
        .and_then(|ctx| ctx.world_attack_contact(id))
        .map_or(-1, i32::from)
}

#[unsafe(no_mangle)]
unsafe extern "C" fn moru_proj_cancel(owner: u32, id: u32) {
    if id != 0
        && let Some(ctx) = unsafe { MonsterContext::from_raw(owner) }
    {
        ctx.cancel_world_attack(id);
    }
}

