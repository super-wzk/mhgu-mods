//! Data-driven quest group and unlock registrar for Frontier quests in MHGU.
#![no_std]
extern crate alloc;

use alloc::vec::Vec;
use core::sync::atomic::{AtomicBool, Ordering};
use mhgu_sdk::{
    monster::{MonsterKind, species::SpeciesManager},
    quest::{QuestGroup, QuestManager, UnlockDecision},
    sync::Shared,
};

const MANIFEST_PATH: &core::ffi::CStr = c"nativeNX/loc/frontier/quests.bin";
const MAGIC: &[u8; 4] = b"MFZQ";
const VERSION: u16 = 1;
const ENTRY_SIZE: usize = 16;

#[derive(Clone, Copy)]
struct QuestEntry {
    quest_id: u32,
    group: [u8; 3],
    unlock_kind: u8,
    unlock_arg: u32,
    required_species: u16,
}

static QUESTS: Shared<Vec<QuestEntry>> = Shared::new(Vec::new());
static READY: AtomicBool = AtomicBool::new(false);

fn parse_manifest(bytes: &[u8]) -> Option<Vec<QuestEntry>> {
    if bytes.len() < 8 || &bytes[0..4] != MAGIC {
        return None;
    }
    let version = u16::from_le_bytes([bytes[4], bytes[5]]);
    let count = u16::from_le_bytes([bytes[6], bytes[7]]) as usize;
    if version != VERSION || bytes.len() != 8 + count * ENTRY_SIZE {
        return None;
    }
    let mut entries = Vec::with_capacity(count);
    for chunk in bytes[8..].chunks_exact(ENTRY_SIZE) {
        entries.push(QuestEntry {
            quest_id: u32::from_le_bytes([chunk[0], chunk[1], chunk[2], chunk[3]]),
            group: [chunk[4], chunk[5], chunk[6]],
            unlock_kind: chunk[7],
            unlock_arg: u32::from_le_bytes([chunk[8], chunk[9], chunk[10], chunk[11]]),
            required_species: u16::from_le_bytes([chunk[12], chunk[13]]),
        });
    }
    Some(entries)
}

extern "C" fn quest_unlock(number: u32) -> UnlockDecision {
    let entry = QUESTS.with(|quests| quests.iter().find(|q| q.quest_id == number).copied());
    let Some(entry) = entry else {
        return UnlockDecision::Native;
    };
    if !READY.load(Ordering::Acquire) {
        return UnlockDecision::Locked;
    }
    if entry.required_species != 0 {
        let species_ready = SpeciesManager::current()
            .is_some_and(|s| s.is_registered(MonsterKind::new(entry.required_species)));
        if !species_ready {
            return UnlockDecision::Locked;
        }
    }
    match entry.unlock_kind {
        0 => UnlockDecision::Unlocked,
        1 => {
            if QuestManager::current().and_then(|q| q.is_unlocked(entry.unlock_arg)) == Some(true) {
                UnlockDecision::Unlocked
            } else {
                UnlockDecision::Locked
            }
        }
        _ => UnlockDecision::Locked,
    }
}

extern "C" fn bind() {
    if READY.load(Ordering::Acquire) {
        return;
    }
    let Some(quest) = QuestManager::current() else {
        forge::log::prelude::error!("mhfz-quest: quest service unavailable");
        return;
    };
    let bytes = match quest.read_romfs(MANIFEST_PATH) {
        Ok(Some(bytes)) => bytes,
        Ok(None) => return,
        Err(error) => {
            forge::log::prelude::error!("mhfz-quest: failed to read manifest: {error:?}");
            return;
        }
    };
    let Some(entries) = parse_manifest(&bytes) else {
        forge::log::prelude::error!("mhfz-quest: invalid manifest format");
        return;
    };
    for entry in &entries {
        if let Err(error) = quest.register_group(QuestGroup {
            quest_id: entry.quest_id,
            group: entry.group,
        }) {
            forge::log::prelude::error!("mhfz-quest: register_group failed: {error:?}");
            return;
        }
    }
    QUESTS.with(|quests| *quests = entries);
    if let Err(error) = quest.register_unlock(quest_unlock) {
        forge::log::prelude::error!("mhfz-quest: register_unlock failed: {error:?}");
        return;
    }
    READY.store(true, Ordering::Release);
}

#[allow(clippy::not_unsafe_ptr_arg_deref)]
#[forge::entry]
fn start() {
    mhgu_sdk::monster::species::when_ready(bind);
}
