//! Unified custom monster battle BGM service (`mhgu::BattleBgm`, tag `BGM1`).
//!
//! Installs GU 1.4's battle BGM selector (`0x4E60D4`) and `rSoundStreamRequest` lookup
//! (`0xB6D72C`) lazily on the first plugin registration. `.stqr` resources are loaded and
//! retained on GU's game thread and published into a lock-free atomic table so `0xB6D72C`
//! serves audio-thread lookups with zero mutexes, allocations, or game-object queries.

use alloc::{collections::BTreeMap, ffi::CString, vec::Vec};
use core::{
    ffi::{CStr, c_char},
    sync::atomic::{AtomicBool, AtomicU32, Ordering},
};
use mhgu_sdk::{
    monster::MonsterKind,
    sound::bgm::{
        self, BattleBgmDecision, FIRST_VIRTUAL_SEQUENCE, MAX_TRACKS, Selector, Service,
        TrackHandle, TrackRegistration,
    },
    sync::Shared,
};

const RVA_SRESOURCE_SINGLETON: u32 = 0x2126a64;
const RVA_RSTQR_DTI: u32 = 0x2125d40;
const RVA_RESOURCE_RELEASE: u32 = 0x887660;

const LOAD_SYNC: u32 = 1;
const LOAD_ASYNC: u32 = 2;
const RES_READY: u32 = 1;
const RES_FAILED_OR_CANCELED: u32 = 0x50;
const VIRTUAL_SEQ_BASE: u32 = FIRST_VIRTUAL_SEQUENCE as u32;
const VIRTUAL_SEQ_END: u32 = VIRTUAL_SEQ_BASE + MAX_TRACKS as u32;

struct TrackEntry {
    path: CString,
    sequence_id: u16,
    cached_res: u32,
}

#[derive(Clone, Copy)]
enum SpeciesRule {
    Static(TrackHandle),
    Dynamic(Selector),
}

impl PartialEq for SpeciesRule {
    fn eq(&self, other: &Self) -> bool {
        match (*self, *other) {
            (Self::Static(a), Self::Static(b)) => a == b,
            (Self::Dynamic(a), Self::Dynamic(b)) => core::ptr::fn_addr_eq(a, b),
            _ => false,
        }
    }
}

impl Eq for SpeciesRule {}

struct Registry {
    tracks: Vec<TrackEntry>,
    species: BTreeMap<MonsterKind, SpeciesRule>,
}

impl Registry {
    const fn new() -> Self {
        Self {
            tracks: Vec::new(),
            species: BTreeMap::new(),
        }
    }
}

static REGISTRY: Shared<Registry> = Shared::new(Registry::new());
static INSTALLED: AtomicBool = AtomicBool::new(false);

// Lock-free mirror read by `0xB6D72C` on both game and audio threads.
// Game thread writes `AUDIO_INNER[idx]` before publishing `AUDIO_RES[idx]` with `Release`.
static AUDIO_RES: [AtomicU32; MAX_TRACKS] = [const { AtomicU32::new(0) }; MAX_TRACKS];
static AUDIO_INNER: [AtomicU32; MAX_TRACKS] = [const { AtomicU32::new(0) }; MAX_TRACKS];

fn ensure_hooks() {
    if !INSTALLED.swap(true, Ordering::AcqRel) {
        let base = forge::mem::text_addr();
        forge::install_hook!(base, select_battle_bgm);
        forge::install_hook!(base, lookup_stream_sequence);
    }
}

unsafe fn res_flags(resource: u32) -> u32 {
    if resource == 0 {
        return 0;
    }
    unsafe { AtomicU32::from_ptr((resource + 80) as *mut u32) }.load(Ordering::Acquire)
}

unsafe fn res_ready(resource: u32) -> bool {
    resource != 0
        && (unsafe { res_flags(resource) } & (RES_READY | RES_FAILED_OR_CANCELED) == RES_READY)
}

unsafe fn release_resource(resource: u32) {
    if resource == 0 {
        return;
    }
    let release: unsafe extern "C" fn(u32) =
        unsafe { core::mem::transmute(forge::mem::text_addr() + RVA_RESOURCE_RELEASE) };
    unsafe { release(resource) };
}

unsafe fn request_stqr(path: &CStr, mode: u32) -> u32 {
    let base = forge::mem::text_addr();
    let mgr = unsafe { *((base + RVA_SRESOURCE_SINGLETON) as *const u32) };
    if mgr < 0x10000 {
        return 0;
    }
    let vt = unsafe { *(mgr as *const *const u32) };
    if vt.is_null() {
        return 0;
    }
    let load: unsafe extern "C" fn(u32, u32, *const c_char, u32) -> u32 =
        unsafe { core::mem::transmute(*vt.add(12)) };
    unsafe { load(mgr, base + RVA_RSTQR_DTI, path.as_ptr(), mode) }
}

/// Pure read-only mirror of GU `0xB6D72C` used on the game thread to verify that a newly
/// loaded `.stqr` actually contains `seq_id` before advertising a virtual sequence handle.
unsafe fn stqr_contains_sequence(res: u32, seq_id: u32) -> bool {
    if res < 0x10000 {
        return false;
    }
    let index_table = unsafe { *((res + 0xb4) as *const u32) };
    if index_table != 0 {
        let len = unsafe { *((res + 0xb8) as *const u16) } as u32;
        if seq_id >= len {
            return false;
        }
        let slot = unsafe { *((index_table + seq_id * 2) as *const u16) };
        return slot != 0xffff;
    }
    let count = unsafe { *((res + 0x68) as *const u32) };
    let entries = unsafe { *((res + 0x6c) as *const u32) };
    if count == 0 || entries < 0x10000 {
        return false;
    }
    for i in 0..count {
        let id = unsafe { *((entries + i * 0x8c) as *const u16) } as u32;
        if id == seq_id {
            return true;
        }
    }
    false
}

/// Ensure track `idx` has a ready, verified `.stqr` published in `AUDIO_RES[idx]`.
/// Must only run on GU's game thread.
fn prepare_track(idx: usize, mode: u32) -> bool {
    if idx >= MAX_TRACKS {
        return false;
    }
    if AUDIO_RES[idx].load(Ordering::Acquire) != 0 {
        return true;
    }

    let (path, seq_id, cached, failed_to_release) = REGISTRY.with(|reg| {
        let Some(track) = reg.tracks.get_mut(idx) else {
            return (None, 0u16, 0u32, 0u32);
        };
        let mut release_old = 0u32;
        if track.cached_res != 0
            && (unsafe { res_flags(track.cached_res) } & RES_FAILED_OR_CANCELED != 0)
        {
            release_old = core::mem::take(&mut track.cached_res);
        }
        (
            Some(track.path.clone()),
            track.sequence_id,
            track.cached_res,
            release_old,
        )
    });

    if failed_to_release != 0 {
        unsafe { release_resource(failed_to_release) };
    }
    let Some(path) = path else {
        return false;
    };

    let res = if cached != 0 {
        if mode == LOAD_SYNC && !unsafe { res_ready(cached) } {
            let synced = unsafe { request_stqr(&path, LOAD_SYNC) };
            if synced != 0 {
                unsafe { release_resource(synced) };
            }
        }
        cached
    } else {
        let loaded = unsafe { request_stqr(&path, mode) };
        if loaded == 0 {
            return false;
        }
        let kept = REGISTRY.with(|reg| {
            let Some(track) = reg.tracks.get_mut(idx) else {
                return false;
            };
            if track.cached_res == 0 {
                track.cached_res = loaded;
                true
            } else {
                false
            }
        });
        if !kept {
            unsafe { release_resource(loaded) };
            REGISTRY.with(|reg| reg.tracks.get(idx).map_or(0, |t| t.cached_res))
        } else {
            loaded
        }
    };

    if !unsafe { res_ready(res) } {
        return false;
    }
    if !unsafe { stqr_contains_sequence(res, u32::from(seq_id)) } {
        return false;
    }

    AUDIO_INNER[idx].store(u32::from(seq_id), Ordering::Relaxed);
    AUDIO_RES[idx].store(res, Ordering::Release);
    true
}

#[forge::hook(offset = 0x4e60d4)]
unsafe fn select_battle_bgm(mgr: u32, slot: u32, out_kind: u32, out_seq: u32) {
    if slot >= 0x10000 && out_kind >= 0x10000 && out_seq >= 0x10000 {
        let kind = MonsterKind(unsafe { *(slot as *const u16) });
        let slot_index = unsafe { *((slot + 6) as *const u16) };
        let rule = REGISTRY.with(|reg| reg.species.get(&kind).copied());
        if let Some(rule) = rule {
            let decision = match rule {
                SpeciesRule::Static(handle) => BattleBgmDecision::Track(handle),
                SpeciesRule::Dynamic(selector) => {
                    BattleBgmDecision::from_raw(selector(kind, slot_index))
                        .unwrap_or(BattleBgmDecision::Native)
                }
            };
            match decision {
                BattleBgmDecision::Native => {}
                BattleBgmDecision::Track(handle) => {
                    let idx = usize::from(handle.virtual_sequence() - FIRST_VIRTUAL_SEQUENCE);
                    if prepare_track(idx, LOAD_SYNC) {
                        unsafe {
                            *(out_kind as *mut u8) = 1;
                            *(out_seq as *mut u32) = u32::from(handle.virtual_sequence());
                        }
                        return;
                    }
                }
                BattleBgmDecision::NativeSequence(seq) => {
                    unsafe {
                        *(out_kind as *mut u8) = 1;
                        *(out_seq as *mut u32) = u32::from(seq);
                    }
                    return;
                }
            }
        }
    }
    unsafe { original!(mgr, slot, out_kind, out_seq) }
}

#[forge::hook(offset = 0xb6d72c)]
unsafe fn lookup_stream_sequence(res: u32, seq_id: u32) -> u32 {
    if (VIRTUAL_SEQ_BASE..VIRTUAL_SEQ_END).contains(&seq_id) {
        let idx = (seq_id - VIRTUAL_SEQ_BASE) as usize;
        let custom_res = AUDIO_RES[idx].load(Ordering::Acquire);
        if custom_res != 0 {
            let inner_seq = AUDIO_INNER[idx].load(Ordering::Acquire);
            let entry = unsafe { original!(custom_res, inner_seq) };
            if entry != 0 {
                return entry;
            }
        }
    }
    unsafe { original!(res, seq_id) }
}

unsafe extern "C" fn register_track(raw: *const TrackRegistration, out_handle: *mut u16) -> i32 {
    if !mhgu_sdk::service::on_game_thread() || raw.is_null() || out_handle.is_null() {
        return 2;
    }
    let reg = unsafe { &*raw };
    if reg.path.is_null() {
        return 2;
    }
    let path = unsafe { CStr::from_ptr(reg.path) };
    let bytes = path.to_bytes();
    if bytes.is_empty() || bytes.len() > 255 {
        return 2;
    }
    let Ok(owned) = CString::new(bytes) else {
        return 2;
    };

    let result = REGISTRY.with(|state| {
        if let Some(pos) = state
            .tracks
            .iter()
            .position(|t| t.path.as_c_str() == owned.as_c_str() && t.sequence_id == reg.sequence_id)
        {
            return Ok(FIRST_VIRTUAL_SEQUENCE + pos as u16);
        }
        if state.tracks.len() >= MAX_TRACKS {
            return Err(3);
        }
        let idx = state.tracks.len();
        state.tracks.push(TrackEntry {
            path: owned,
            sequence_id: reg.sequence_id,
            cached_res: 0,
        });
        Ok(FIRST_VIRTUAL_SEQUENCE + idx as u16)
    });

    match result {
        Ok(handle) => {
            ensure_hooks();
            let _ = prepare_track(usize::from(handle - FIRST_VIRTUAL_SEQUENCE), LOAD_ASYNC);
            unsafe { *out_handle = handle };
            0
        }
        Err(code) => code,
    }
}

extern "C" fn bind_species(species: MonsterKind, raw_handle: u16) -> i32 {
    if !mhgu_sdk::service::on_game_thread() || !species.is_valid_large() {
        return 2;
    }
    let Some(handle) = TrackHandle::from_raw(raw_handle) else {
        return 2;
    };
    let idx = usize::from(handle.virtual_sequence() - FIRST_VIRTUAL_SEQUENCE);
    let rule = SpeciesRule::Static(handle);
    let rc = REGISTRY.with(|state| {
        if idx >= state.tracks.len() {
            return 2;
        }
        match state.species.get(&species) {
            Some(&existing) if existing == rule => 0,
            Some(_) => 1,
            None => {
                state.species.insert(species, rule);
                0
            }
        }
    });
    if rc == 0 {
        ensure_hooks();
    }
    rc
}

extern "C" fn bind_selector(species: MonsterKind, selector: Selector) -> i32 {
    if !mhgu_sdk::service::on_game_thread() || !species.is_valid_large() {
        return 2;
    }
    let rule = SpeciesRule::Dynamic(selector);
    let rc = REGISTRY.with(|state| match state.species.get(&species) {
        Some(&existing) if existing == rule => 0,
        Some(_) => 1,
        None => {
            state.species.insert(species, rule);
            0
        }
    });
    if rc == 0 {
        ensure_hooks();
    }
    rc
}

extern "C" fn preload_track(raw_handle: u16) {
    if !mhgu_sdk::service::on_game_thread() {
        return;
    }
    let Some(handle) = TrackHandle::from_raw(raw_handle) else {
        return;
    };
    let _ = prepare_track(usize::from(handle.virtual_sequence() - FIRST_VIRTUAL_SEQUENCE), LOAD_ASYNC);
}

static SERVICE: Service = Service {
    register_track,
    bind_species,
    bind_selector,
    preload_track,
};

pub fn install() {
    unsafe {
        bgm::publish(&SERVICE);
    }
}
