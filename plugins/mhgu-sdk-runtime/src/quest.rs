//! GU 1.4 quest-counter query and unlock hook (`0x3d7e90`).
use alloc::{ffi::CString, format, vec::Vec};
use core::{
    ffi::{CStr, c_char},
    sync::atomic::{AtomicBool, AtomicU32, Ordering},
};
use mhgu_sdk::{
    quest::{self, QuestGroup, UnlockCallback, UnlockDecision},
    sync::Shared,
};

static UNLOCK_CALLBACKS: Shared<Vec<UnlockCallback>> = Shared::new(Vec::new());
static GROUPS: Shared<Vec<QuestGroup>> = Shared::new(Vec::new());
static HOOK_INSTALLED: AtomicBool = AtomicBool::new(false);
static GROUP_HOOK_INSTALLED: AtomicBool = AtomicBool::new(false);
static BYPASS_HOOK: AtomicBool = AtomicBool::new(false);
static ACTIVE_SCRIPT: AtomicU32 = AtomicU32::new(0);

const QUEST_GROUP_ENTRY_SIZE: usize = 12;
const C_QUEST_GROUP_VTABLE_OFFSET: u32 = 0x17530d0;

// The GU counter asks its unlock script about the quest ID. Registered plugins
// may override a quest's availability or fall back to GU's native check.
#[forge::hook(offset = 0x3d7e90)]
unsafe fn quest_open(script: u32, answer: u32, number: u32) -> u32 {
    if BYPASS_HOOK.load(Ordering::Acquire) {
        return original!(script, answer, number);
    }
    let previous = ACTIVE_SCRIPT.swap(script, Ordering::AcqRel);
    let decision = UNLOCK_CALLBACKS.with(|callbacks| {
        callbacks
            .iter()
            .map(|cb| cb(number))
            .find(|decision| !matches!(decision, UnlockDecision::Native))
            .unwrap_or(UnlockDecision::Native)
    });
    ACTIVE_SCRIPT.store(previous, Ordering::Release);
    match decision {
        UnlockDecision::Native => original!(script, answer, number),
        UnlockDecision::Unlocked => {
            unsafe {
                *(answer as *mut u8) = 1;
            }
            0
        }
        UnlockDecision::Locked => {
            unsafe {
                *(answer as *mut u8) = 0;
            }
            0
        }
    }
}

unsafe extern "C" fn register_unlock(callback: UnlockCallback) -> i32 {
    if !mhgu_sdk::service::on_game_thread() {
        return 1;
    }
    UNLOCK_CALLBACKS.with(|callbacks| {
        if !callbacks
            .iter()
            .any(|&existing| existing as usize == callback as usize)
        {
            callbacks.push(callback);
        }
    });
    if !HOOK_INSTALLED.swap(true, Ordering::AcqRel) {
        forge::install_hook!(forge::mem::text_addr(), quest_open);
    }
    0
}

unsafe extern "C" fn is_unlocked(number: u32) -> i32 {
    if !mhgu_sdk::service::on_game_thread() {
        return -1;
    }
    let base = forge::mem::text_addr();
    let script = match ACTIVE_SCRIPT.load(Ordering::Acquire) {
        0 => unsafe { *((base + 0x188c4c8) as *const u32) },
        active => active,
    };
    if script == 0 {
        return -1;
    }
    let mut answer: u8 = 0;
    let prev = BYPASS_HOOK.swap(true, Ordering::AcqRel);
    let query: unsafe extern "C" fn(u32, u32, u32) -> u32 =
        unsafe { core::mem::transmute(base + 0x3d7e90) };
    unsafe { query(script, &mut answer as *mut u8 as u32, number) };
    BYPASS_HOOK.store(prev, Ordering::Release);
    i32::from(answer != 0)
}

// Extend rQuestGroup (`0x39bb30`) in memory with registered quest-group entries
// so plugins do not need to overwrite `loc/arc/village/common.arc`.
#[forge::hook(offset = 0x39bb30)]
unsafe fn r_quest_group_load(this: u32, stream: u32) -> u32 {
    let ok = original!(this, stream);
    if ok == 0 {
        return 0;
    }
    let old_count = unsafe { *((this + 100) as *const u32) } as usize;
    let old_ptr = unsafe { *((this + 108) as *const u32) } as usize;
    if old_ptr == 0 {
        return ok;
    }
    let pending: Vec<QuestGroup> = GROUPS.with(|groups| {
        if groups.is_empty() {
            return Vec::new();
        }
        let existing = unsafe {
            core::slice::from_raw_parts(old_ptr as *const u8, old_count * QUEST_GROUP_ENTRY_SIZE)
        };
        let has_id = |id: u32| -> bool {
            existing.chunks_exact(QUEST_GROUP_ENTRY_SIZE).any(|chunk| {
                u32::from_le_bytes([chunk[4], chunk[5], chunk[6], chunk[7]]) == id
            })
        };
        let mut out = Vec::new();
        for &entry in groups.iter() {
            if has_id(entry.quest_id) || out.iter().any(|g: &QuestGroup| g.quest_id == entry.quest_id)
            {
                continue;
            }
            out.push(entry);
        }
        out
    });
    if pending.is_empty() {
        return ok;
    }
    let new_count = old_count + pending.len();
    let byte_len = QUEST_GROUP_ENTRY_SIZE * new_count + 8;
    let base = forge::mem::text_addr();
    let vtable = base as u32 + C_QUEST_GROUP_VTABLE_OFFSET;
    let alloc: unsafe extern "C" fn(u32, u32) -> u32 =
        unsafe { core::mem::transmute(base + 0x37a5ec) };
    let free: unsafe extern "C" fn(u32) -> u32 =
        unsafe { core::mem::transmute(base + 0x37a628) };
    let new_hdr = unsafe { alloc(byte_len as u32, 16) };
    if new_hdr == 0 {
        return ok;
    }
    unsafe {
        *(new_hdr as *mut u32) = QUEST_GROUP_ENTRY_SIZE as u32;
        *((new_hdr + 4) as *mut u32) = new_count as u32;
        let new_ptr = (new_hdr + 8) as *mut u8;
        core::ptr::copy_nonoverlapping(
            old_ptr as *const u8,
            new_ptr,
            old_count * QUEST_GROUP_ENTRY_SIZE,
        );
        for (i, entry) in pending.into_iter().enumerate() {
            let dst = new_ptr.add((old_count + i) * QUEST_GROUP_ENTRY_SIZE);
            let mut bytes = [0u8; QUEST_GROUP_ENTRY_SIZE];
            bytes[0..4].copy_from_slice(&vtable.to_le_bytes());
            bytes[4..8].copy_from_slice(&entry.quest_id.to_le_bytes());
            bytes[8..11].copy_from_slice(&entry.group);
            core::ptr::copy_nonoverlapping(bytes.as_ptr(), dst, QUEST_GROUP_ENTRY_SIZE);
        }
        free((old_ptr - 8) as u32);
        *((this + 108) as *mut u32) = new_ptr as u32;
        *((this + 100) as *mut u32) = new_count as u32;
    }
    ok
}

unsafe extern "C" fn register_group(entry: *const QuestGroup) -> i32 {
    if entry.is_null() || !mhgu_sdk::service::on_game_thread() {
        return 1;
    }
    let entry = unsafe { *entry };
    GROUPS.with(|groups| {
        if let Some(existing) = groups.iter_mut().find(|g| g.quest_id == entry.quest_id) {
            existing.group = entry.group;
        } else {
            groups.push(entry);
        }
    });
    if !GROUP_HOOK_INSTALLED.swap(true, Ordering::AcqRel) {
        forge::install_hook!(forge::mem::text_addr(), r_quest_group_load);
    }
    0
}

unsafe extern "C" fn read_romfs(
    relative_path: *const c_char,
    buf: *mut u8,
    capacity: usize,
    out_len: *mut usize,
) -> i32 {
    if relative_path.is_null() || out_len.is_null() || !mhgu_sdk::service::on_game_thread() {
        return -1;
    }
    let Ok(rel) = unsafe { CStr::from_ptr(relative_path) }.to_str() else {
        return -1;
    };
    let mount = forge::fs::romfs::mount_point();
    let Ok(full) = CString::new(format!("{mount}:/{rel}")) else {
        return -1;
    };
    match crate::save::fs::read(&full, 1024 * 1024) {
        Ok(None) => 1,
        Ok(Some(bytes)) => {
            unsafe { *out_len = bytes.len() };
            if buf.is_null() || bytes.len() > capacity {
                return 2;
            }
            unsafe { core::ptr::copy_nonoverlapping(bytes.as_ptr(), buf, bytes.len()) };
            0
        }
        Err(_) => -1,
    }
}

pub(crate) fn install() {
    static SERVICE: quest::Service = quest::Service {
        register_unlock,
        is_unlocked,
        register_group,
        read_romfs,
    };
    unsafe {
        quest::publish(&SERVICE);
    }
}
