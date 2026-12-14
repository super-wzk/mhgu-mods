//! Unified water monster battle & event BGM registration via official SDK `BGM1`.
//!
//! Replaces the retired `mhgu-water-runtime` mid-hooks at `0x4E60DC`, `0xB6D73C`, and
//! `0xB6D770`. All 7 tracks across the 3 loose `.stqr` files (`romfs/nativeNX/sound/bgm/battle/`):
//! - `bgm_em046_02`: `0x09E2` (Abyssal Lagiacrus battle)
//! - `bgm_ceadeus`:  `0x09E3` (Ceadeus/Goldbeard Area 1/2), `0x09E4` (Area 3),
//!                   `0x09E5` (intro/cutscene), `0x09E6` (scene 50/62 movie)
//! - `bgm_miralis`:  `0x09E7` (Dire Miralis battle), `0x09E8` (de067 intro cutscene)

use core::{
    ffi::CStr,
    sync::atomic::{AtomicBool, AtomicU16, Ordering},
};
use mhgu_sdk::{
    monster::MonsterKind,
    sound::bgm::{self, BattleBgmDecision, BgmManager, BgmTrack, RawDecision, TrackHandle},
};

const ABYSSAL: MonsterKind = MonsterKind(0x022e);
const CEADEUS: MonsterKind = MonsterKind(0x043a);
const GOLDBEARD: MonsterKind = MonsterKind(0x053a);
const DIRE: MonsterKind = MonsterKind(0x050d);

const PATH_ABYSSAL: &CStr = c"sound\\bgm\\battle\\bgm_em046_02";
const PATH_CEADEUS: &CStr = c"sound\\bgm\\battle\\bgm_ceadeus";
const PATH_DIRE: &CStr = c"sound\\bgm\\battle\\bgm_miralis";

static VSEQ_09E2: AtomicU16 = AtomicU16::new(0);
static VSEQ_09E3: AtomicU16 = AtomicU16::new(0);
static VSEQ_09E4: AtomicU16 = AtomicU16::new(0);
static VSEQ_09E5: AtomicU16 = AtomicU16::new(0);
static VSEQ_09E6: AtomicU16 = AtomicU16::new(0);
static VSEQ_09E7: AtomicU16 = AtomicU16::new(0);
static VSEQ_09E8: AtomicU16 = AtomicU16::new(0);

static BOUND: AtomicBool = AtomicBool::new(false);

unsafe extern "C" {
    fn ce_theme(kind: u32) -> u32;
}

fn slot_for_raw(raw_id: u32) -> Option<&'static AtomicU16> {
    match raw_id {
        0x09e2 => Some(&VSEQ_09E2),
        0x09e3 => Some(&VSEQ_09E3),
        0x09e4 => Some(&VSEQ_09E4),
        0x09e5 => Some(&VSEQ_09E5),
        0x09e6 => Some(&VSEQ_09E6),
        0x09e7 => Some(&VSEQ_09E7),
        0x09e8 => Some(&VSEQ_09E8),
        _ => None,
    }
}

fn handle_for_raw(raw_id: u32) -> Option<TrackHandle> {
    let raw = slot_for_raw(raw_id)?.load(Ordering::Acquire);
    TrackHandle::from_raw(raw)
}

extern "C" fn select_ceadeus_bgm(kind: MonsterKind, _slot: u16) -> RawDecision {
    let raw = unsafe { ce_theme(u32::from(kind.0)) };
    match raw {
        0x09e3 | 0x09e4 => handle_for_raw(raw)
            .map_or(BattleBgmDecision::Native, BattleBgmDecision::Track)
            .to_raw(),
        _ => BattleBgmDecision::Native.to_raw(),
    }
}

fn preload_ids(ids: &[u32]) {
    let Some(mgr) = BgmManager::current() else {
        return;
    };
    for &id in ids {
        if let Some(handle) = handle_for_raw(id) {
            mgr.preload(handle);
        }
    }
}

pub(super) fn preload_abyssal() {
    preload_ids(&[0x09e2]);
}

pub(super) fn preload_ceadeus() {
    preload_ids(&[0x09e3, 0x09e4, 0x09e5, 0x09e6]);
}

pub(super) fn preload_dire() {
    preload_ids(&[0x09e7, 0x09e8]);
}

/// Game-thread C bridge for Ceadeus (`ce_music_sync`) and Dire Miralis (`runtime_intro_audio_start`).
/// Ensures the track's `.stqr` is preloaded/published in SDK BGM1 and returns its virtual sequence ID.
#[unsafe(no_mangle)]
pub extern "C" fn water_bgm_resolve_vseq(raw_id: u32) -> u32 {
    let Some(handle) = handle_for_raw(raw_id) else {
        return 0;
    };
    if let Some(mgr) = BgmManager::current() {
        mgr.preload(handle);
    }
    u32::from(handle.virtual_sequence())
}

extern "C" fn bind_all() {
    if BOUND.swap(true, Ordering::AcqRel) {
        return;
    }
    let Some(mgr) = BgmManager::current() else {
        BOUND.store(false, Ordering::Release);
        forge::log::prelude::error!("water-bgm: SDK BGM1 service unavailable");
        return;
    };

    // 1. Abyssal Lagiacrus (0x022E -> 0x09E2 static)
    match mgr.register_species(ABYSSAL, BgmTrack::new(PATH_ABYSSAL, 0x09e2)) {
        Ok(h) => VSEQ_09E2.store(h.virtual_sequence(), Ordering::Release),
        Err(e) => forge::log::prelude::error!("water-bgm: abyssal 0x09e2 failed: {e:?}"),
    }

    // 2. Ceadeus & Goldbeard (0x043A / 0x053A -> dynamic selector 0x09E3/0x09E4 + event 0x09E5/0x09E6)
    let ce_tracks = [
        (0x09e3u16, &VSEQ_09E3),
        (0x09e4u16, &VSEQ_09E4),
        (0x09e5u16, &VSEQ_09E5),
        (0x09e6u16, &VSEQ_09E6),
    ];
    let mut ce_ok = true;
    for (seq, slot) in ce_tracks {
        match mgr.register_track(BgmTrack::new(PATH_CEADEUS, seq)) {
            Ok(h) => slot.store(h.virtual_sequence(), Ordering::Release),
            Err(e) => {
                ce_ok = false;
                forge::log::prelude::error!("water-bgm: ceadeus {seq:#06x} failed: {e:?}");
            }
        }
    }
    if ce_ok {
        for species in [CEADEUS, GOLDBEARD] {
            if let Err(e) = mgr.register_selector(species, select_ceadeus_bgm) {
                forge::log::prelude::error!(
                    "water-bgm: ceadeus selector {:#06x} failed: {e:?}",
                    species.0
                );
            }
        }
    }

    // 3. Dire Miralis (0x050D -> 0x09E7 static + de067 intro 0x09E8)
    match mgr.register_species(DIRE, BgmTrack::new(PATH_DIRE, 0x09e7)) {
        Ok(h) => VSEQ_09E7.store(h.virtual_sequence(), Ordering::Release),
        Err(e) => forge::log::prelude::error!("water-bgm: dire 0x09e7 failed: {e:?}"),
    }
    match mgr.register_track(BgmTrack::new(PATH_DIRE, 0x09e8)) {
        Ok(h) => VSEQ_09E8.store(h.virtual_sequence(), Ordering::Release),
        Err(e) => forge::log::prelude::error!("water-bgm: dire 0x09e8 failed: {e:?}"),
    }
}

pub(super) fn start() {
    bgm::when_ready(bind_all);
}
