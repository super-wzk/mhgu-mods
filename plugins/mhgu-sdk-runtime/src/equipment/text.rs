//! Localized GMD string lookup hook (`0xB84114`) for extended native weapons,
//! armor series, and amulets.

use super::{manifest::LocalizedText, tables::WEAPON_TABLES};
use alloc::collections::BTreeMap;
use core::ffi::{CStr, c_char};
use mhgu_sdk::{stage::LANGUAGE_SLOTS, sync::Shared};

#[derive(Clone, Default)]
pub(super) struct WeaponTextSet {
    pub base_name: LocalizedText,
    pub base_desc: LocalizedText,
    pub final_name: LocalizedText,
    pub final_desc: LocalizedText,
    pub limit_name: LocalizedText,
    pub limit_desc: LocalizedText,
}

#[derive(Clone, Default)]
pub(super) struct ArmorTextSet {
    pub names: [LocalizedText; 5],
    pub descriptions: [LocalizedText; 5],
}

#[derive(Clone, Default)]
pub(super) struct AmuletTextSet {
    pub name: LocalizedText,
    pub description: LocalizedText,
}

#[derive(Default)]
struct TextStore {
    weapons: BTreeMap<(u8, u32), WeaponTextSet>,
    armor: BTreeMap<u32, ArmorTextSet>,
    amulets: BTreeMap<u32, AmuletTextSet>,
}

static TEXTS: Shared<TextStore> = Shared::new(TextStore {
    weapons: BTreeMap::new(),
    armor: BTreeMap::new(),
    amulets: BTreeMap::new(),
});

pub(super) unsafe fn c_slots_from_raw(raw: &[*const c_char; LANGUAGE_SLOTS]) -> Option<LocalizedText> {
    let mut langs = core::array::from_fn(|_| None);
    for (dst, &ptr) in langs.iter_mut().zip(raw.iter()) {
        if !ptr.is_null() {
            let cs = unsafe { CStr::from_ptr(ptr) };
            if cs.to_str().is_err() {
                return None;
            }
            *dst = Some(cs.into());
        }
    }
    Some(LocalizedText {
        default: None,
        langs,
    })
}

fn current_language(base: u32) -> usize {
    let sys = unsafe { *((base + 0x188CA48) as *const u32) };
    if sys == 0 {
        1
    } else {
        unsafe { *((sys + 165) as *const u8) as usize }
    }
}

pub(super) fn set_weapon_text(kind: u8, m_index: u32, text: WeaponTextSet) {
    TEXTS.with(|t| {
        t.weapons.insert((kind, m_index), text);
    });
}

pub(super) fn set_armor_text(series_index: u32, text: ArmorTextSet) {
    TEXTS.with(|t| {
        t.armor.insert(series_index, text);
    });
}

pub(super) fn set_amulet_text(tier_index: u32, text: AmuletTextSet) {
    TEXTS.with(|t| {
        t.amulets.insert(tier_index, text);
    });
}

#[forge::hook(offset = 0xB84114)]
unsafe fn get_message(gmd: u32, index: u32) -> u32 {
    if gmd != 0 {
        let base = forge::mem::text_addr();
        let lang = current_language(base);
        let read_global = |off: u32| unsafe { *((base + off) as *const u32) };

        if gmd == read_global(0x1856B1C) {
            let series = index / 10;
            let slot = (index % 10) as usize;
            if let Some(ptr) = TEXTS.with(|t| {
                let entry = t.armor.get(&series)?;
                if slot < 5 {
                    entry.names[slot]
                        .pick(lang)
                        .or_else(|| entry.descriptions[slot].pick(lang))
                } else {
                    entry.descriptions[slot - 5].pick(lang)
                }
                .map(|c| c.as_ptr() as u32)
            }) {
                return ptr;
            }
        } else if gmd == read_global(0x1856B68) {
            let tier = index / 2;
            let is_desc = index & 1 != 0;
            if let Some(ptr) = TEXTS.with(|t| {
                let entry = t.amulets.get(&tier)?;
                if is_desc {
                    entry.description.pick(lang)
                } else {
                    entry.name.pick(lang)
                }
                .map(|c| c.as_ptr() as u32)
            }) {
                return ptr;
            }
        } else if gmd == read_global(0x18583AC) {
            if let Some(ptr) = crate::item::lookup_gmd(index, lang) {
                return ptr;
            }
        } else if let Some(desc) = WEAPON_TABLES.iter().find(|t| read_global(t.gmd_global) == gmd) {
            let m_index = index / 6;
            let sub = index % 6;
            if let Some(ptr) = TEXTS.with(|t| {
                let entry = t.weapons.get(&(desc.kind, m_index))?;
                match sub {
                    0 => entry.base_name.pick(lang),
                    1 => entry.base_desc.pick(lang),
                    2 => entry
                        .final_name
                        .pick(lang)
                        .or_else(|| entry.base_name.pick(lang)),
                    3 => entry
                        .final_desc
                        .pick(lang)
                        .or_else(|| entry.base_desc.pick(lang)),
                    4 => entry
                        .limit_name
                        .pick(lang)
                        .or_else(|| entry.final_name.pick(lang))
                        .or_else(|| entry.base_name.pick(lang)),
                    _ => entry
                        .limit_desc
                        .pick(lang)
                        .or_else(|| entry.final_desc.pick(lang))
                        .or_else(|| entry.base_desc.pick(lang)),
                }
                .map(|c| c.as_ptr() as u32)
            }) {
                return ptr;
            }
        }
    }
    original!(gmd, index)
}

static GMD_HOOK_INSTALLED: core::sync::atomic::AtomicBool =
    core::sync::atomic::AtomicBool::new(false);

pub(crate) fn ensure_installed(base: u32) {
    if !GMD_HOOK_INSTALLED.swap(true, core::sync::atomic::Ordering::AcqRel) {
        forge::install_hook!(base, get_message);
    }
}

pub(super) fn install(base: u32) {
    ensure_installed(base);
}
