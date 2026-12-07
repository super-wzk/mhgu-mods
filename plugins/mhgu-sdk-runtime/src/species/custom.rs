//! Extra GU dense rows for content-defined large monsters.
use super::{DEFINITIONS, MonsterKind};
use alloc::{boxed::Box, ffi::CString};
use core::{
    ffi::{CStr, c_char, c_void},
    ptr,
    sync::atomic::{AtomicBool, AtomicU32, Ordering},
};
use mhgu_sdk::monster::species::{OnCreate, ResourceKeys};

pub(super) const FIRST: usize = 137;
// The actor's cached row is a byte. 255 remains GU's invalid row.
const ROWS: usize = 255;
const PREFIX: u32 = 0x40000000;
const TYPES: [u32; 51] = [
    0x58a15856, 0x58a15856, 0x58a15856, 0x7cd0e77e, 0x76820d81, 0x76820d81, 0x76820d81, 0x76820d81,
    0x76820d81, 0x76820d81, 0x76820d81, 0x39c52040, 0x10ebe843, 0x1bcc4966, 0x4541367c, 0x4541367c,
    0x5a525c16, 0x5a525c16, 0x254309c9, 0x254309c9, 0x254309c9, 0x254309c9, 0x254309c9, 0x254309c9,
    0x254309c9, 0x73850d05, 0x70bb64ba, 0x70bb64ba, 0x5653c1b0, 0x5653c1b0, 0x1ac7b52d, 0x1ac7b52d,
    0x59d9c3da, 0x48e8ac29, 0x1bbc291e, 0x496f8f22, 0, 0x3aabba02, 0x1f149aec, 0x1f149aec,
    0x4bf84f6f, 0x56d892d0, 0x197e4d7a, 0x15e98d21, 0x0947f3c8, 0x76820d81, 0x33a84e14, 0x33a84e14,
    0x33a84e14, 0x33a84e14, 0x33a84e14,
];

#[derive(PartialEq, Eq)]
pub(super) struct Data {
    pub keys: ResourceKeys,
    name: CString,
    pub(super) icon: u32,
    pub(super) texture: Option<&'static CStr>,
    points: u16,
    alerts_hunters: bool,
}

pub(super) unsafe extern "C" fn register(
    id: MonsterKind,
    init: Option<OnCreate>,
    keys: *const ResourceKeys,
    name: *const c_char,
    icon: u32,
    points: u16,
    texture: *const c_char,
    alerts_hunters: bool,
) -> i32 {
    if !mhgu_sdk::service::on_game_thread() || name.is_null() || keys.is_null() {
        return 2;
    }
    let name = unsafe { CStr::from_ptr(name) };
    let keys = unsafe { &*keys };
    if name.is_empty()
        || name.to_str().is_err()
        || keys.present[0] & 1 == 0
        || keys.present[1] & !((1 << 19) - 1) != 0
        || keys.present[1] & (1 << 4) != 0
    {
        return 2;
    }
    let texture = if texture.is_null() {
        if icon >= 196 {
            return 2;
        }
        None
    } else {
        let path = unsafe { CStr::from_ptr(texture) };
        let bytes = path.to_bytes();
        if !(196..=254).contains(&icon)
            || !(1..64).contains(&bytes.len())
            || !bytes.is_ascii()
            || bytes.contains(&b'/')
        {
            return 2;
        }
        Some(path)
    };
    let data = Data {
        keys: keys.clone(),
        name: name.into(),
        icon,
        texture,
        points,
        alerts_hunters,
    };
    super::register(id, super::Source::Custom(data), init)
}

pub(super) fn next_row(count: usize) -> Option<u32> {
    (FIRST + count < ROWS).then_some((FIRST + count) as u32)
}

static DIRECTORY: AtomicU32 = AtomicU32::new(0);

pub(super) fn publish_row(layout: u32, keys: &ResourceKeys) {
    let base = forge::mem::text_addr();
    let mut root = DIRECTORY.load(Ordering::Acquire);
    let first = root == 0;
    if first {
        let mut table = Box::new([0u32; ROWS]);
        let source = unsafe { *((base + 0x1839618) as *const *const u32) };
        table[..FIRST].copy_from_slice(unsafe { core::slice::from_raw_parts(source, FIRST) });
        root = Box::leak(table).as_mut_ptr() as u32;
    }
    let row = Box::new(core::array::from_fn::<_, 51, _>(|i| {
        if keys.present[i / 32] & (1 << (i % 32)) != 0 {
            PREFIX | (layout << 8) | i as u32
        } else {
            u32::MAX
        }
    }));
    unsafe {
        AtomicU32::from_ptr((root as *mut u32).add(layout as usize))
            .store(Box::leak(row).as_ptr() as u32, Ordering::Release);
    }
    if first {
        DIRECTORY.store(root, Ordering::Release);
        unsafe {
            AtomicU32::from_ptr((base + 0x1839618) as *mut u32).store(root, Ordering::Release);
        }
    }
}

fn for_kind<T>(raw: u32, read: impl FnOnce(&Data) -> T) -> Option<T> {
    let kind = MonsterKind(raw.try_into().ok()?);
    DEFINITIONS.with(|defs| Some(read(defs.get(&kind)?.custom.as_ref()?)))
}
fn for_row<T>(row: u32, read: impl FnOnce(&Data) -> T) -> Option<T> {
    if row < FIRST as u32 {
        return None;
    }
    DEFINITIONS.with(|defs| {
        Some(read(
            defs.values().find(|d| d.layout == row)?.custom.as_ref()?,
        ))
    })
}

#[forge::hook(offset = 0x152960)]
unsafe fn resource(manager: u32, key: u32) -> u32 {
    if key & 0xffff0000 != PREFIX {
        if let Some(resolved) = crate::stage::resolve_resource(key) {
            return resolved;
        }
        if let Some(resolved) = crate::equipment::resolve_resource(key) {
            return resolved;
        }
        return original!(manager, key);
    }
    let row = (key >> 8) & 255;
    let slot = (key & 255) as usize;
    let Some(&kind) = TYPES.get(slot) else {
        return original!(manager, key);
    };
    let Some(Some(hash)) = for_row(row, |d| {
        (d.keys.present[slot / 32] & (1 << (slot % 32)) != 0).then_some(d.keys.paths[slot])
    }) else {
        return original!(manager, key);
    };
    let cache = unsafe { *((forge::mem::text_addr() + 0x2126a64) as *const u32) };
    if cache == 0 {
        return 0;
    }
    let lookup = unsafe { *(*(cache as *const *const u32)).add(14) };
    let lookup_fn: unsafe extern "C" fn(u32, u32, u32, u32) -> u32 =
        unsafe { core::mem::transmute(lookup) };
    unsafe { lookup_fn(cache, lookup, hash, kind) }
}

// No retail CRO accompanies a plugin-backed actor.
#[forge::hook(offset = 0x4ed10)]
unsafe fn module_name(id: u32) -> u32 {
    if for_kind(id, |_| ()).is_some() {
        c"".as_ptr() as u32
    } else {
        original!(id)
    }
}
macro_rules! resident {
    ($name:ident,$pc:literal) => {
        #[forge::hook(offset=$pc)]
        unsafe fn $name(id: u32) -> u32 {
            if for_kind(id, |_| ()).is_some() {
                1
            } else {
                original!(id)
            }
        }
    };
}
resident!(module_ready, 0x4ed48);
resident!(module_load, 0x4ed9c);
resident!(module_unload, 0x4edec);

#[forge::hook(offset = 0x560ca4)]
unsafe fn icon(manager: u32, id: u32) -> u32 {
    for_kind(id, |d| d.icon).unwrap_or_else(|| original!(manager, id))
}
#[forge::hook(offset = 0x6b3fc)]
unsafe fn species_flags(manager: u32, id: u32) -> u32 {
    for_kind(id, |d| u32::from(d.alerts_hunters)).unwrap_or_else(|| original!(manager, id))
}
#[forge::hook(offset = 0x264240)]
unsafe fn rank_points(manager: u32, row: u32) -> u32 {
    for_row(row, |d| u32::from(d.points)).unwrap_or_else(|| original!(manager, row))
}
#[forge::hook(offset = 0x55bc4c)]
unsafe fn display(manager: u32, group: u32, row: u32) -> u32 {
    if group == 3
        && let Some(name) = for_row(row, |d| d.name.as_ptr() as u32)
    {
        return name;
    }
    original!(manager, group, row)
}
#[forge::hook(offset = 0x55bac0)]
unsafe fn message(manager: u32, bank: u32, group: u32, row: u32) -> u32 {
    if bank == 0
        && group == 3
        && let Some(name) = for_row(row, |d| d.name.as_ptr() as u32)
    {
        return name;
    }
    original!(manager, bank, group, row)
}
#[forge::hook(offset = 0x551e1c)]
unsafe fn card_bit(row: u32, word: *mut u32, mask: *mut u32) -> u32 {
    if for_row(row, |_| ()).is_some() {
        unsafe {
            word.write(0);
            mask.write(0)
        };
        return 0;
    }
    original!(row, word, mask)
}

// Only the branch for a missing explicit quest setting reaches ACB1C. Leave
// explicit settings alone. Row zero is the native first/default parameter entry.
#[unsafe(naked)]
unsafe extern "C" fn default_parameter() {
    core::arch::naked_asm!("push {{r0,r1,r3,ip}}","mov r0,r4","bl {select}","mov r2,r0","mov lr,r1","pop {{r0,r1,r3,ip}}","bx lr",select=sym parameter);
}
unsafe extern "C" fn parameter(actor: u32) -> u64 {
    let row = unsafe { *((actor + 46582) as *const u8) } as u32;
    let custom = row >= FIRST as u32 && {
        let kind = unsafe { *((actor + 46576) as *const u32) };
        for_kind(kind, |_| ()).is_some()
    };
    let index = if custom { 0 } else { row + 1 };
    (u64::from(forge::mem::text_addr() + 0xacb28) << 32) | u64::from(index)
}

static RESOURCE_HOOK_INSTALLED: AtomicBool = AtomicBool::new(false);

pub(crate) fn install_resource_hook() {
    if !RESOURCE_HOOK_INSTALLED.swap(true, Ordering::AcqRel) {
        forge::install_hook!(forge::mem::text_addr(), resource);
    }
}

pub(super) fn install() {
    let base = forge::mem::text_addr();
    install_resource_hook();
    forge::install_hook!(base, module_name);
    forge::install_hook!(base, module_ready);
    forge::install_hook!(base, module_load);
    forge::install_hook!(base, module_unload);
    forge::install_hook!(base, icon);
    forge::install_hook!(base, species_flags);
    forge::install_hook!(base, rank_points);
    forge::install_hook!(base, display);
    forge::install_hook!(base, message);
    forge::install_hook!(base, card_bit);
    unsafe {
        forge::sys::hook::forge_hook_create(
            (base + 0xacb1c) as *const c_void,
            default_parameter as *const c_void,
            ptr::null_mut(),
        );
    }
}
