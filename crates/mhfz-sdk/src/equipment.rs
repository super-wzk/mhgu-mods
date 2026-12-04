//! Data-driven Frontier equipment and trade manifest loader (`MFZE` v1).

use alloc::{boxed::Box, ffi::CString, vec::Vec};
use core::ffi::CStr;
use mhgu_sdk::{
    quest::QuestManager,
    weapon::{
        Element, EquipmentId, EquipmentLevel, EquipmentModel, WeaponEquipment, WeaponId,
        WeaponKind,
        registry::WeaponRegistry,
        style::RegisterError,
        trade::{self, Material, Recipe},
    },
};

const MAGIC: &[u8; 4] = b"MFZE";
const VERSION: u16 = 1;
const HEADER_SIZE: usize = 8;
const ITEM_HEADER_SIZE: usize = 44;
const LEVEL_ENTRY_SIZE: usize = 44;

const FLAG_PURCHASE: u8 = 1 << 0;
const FLAG_FORGE: u8 = 1 << 1;
const FLAG_MODEL: u8 = 1 << 2;

struct Cursor<'a> {
    bytes: &'a [u8],
    pos: usize,
}

impl<'a> Cursor<'a> {
    fn new(bytes: &'a [u8]) -> Self {
        Self { bytes, pos: 0 }
    }

    fn take(&mut self, n: usize) -> Option<&'a [u8]> {
        let end = self.pos.checked_add(n)?;
        let slice = self.bytes.get(self.pos..end)?;
        self.pos = end;
        Some(slice)
    }

    fn u8(&mut self) -> Option<u8> {
        Some(self.take(1)?[0])
    }

    fn i8(&mut self) -> Option<i8> {
        Some(self.u8()? as i8)
    }

    fn u16(&mut self) -> Option<u16> {
        let b = self.take(2)?;
        Some(u16::from_le_bytes([b[0], b[1]]))
    }

    fn i16(&mut self) -> Option<i16> {
        let b = self.take(2)?;
        Some(i16::from_le_bytes([b[0], b[1]]))
    }

    fn u32(&mut self) -> Option<u32> {
        let b = self.take(4)?;
        Some(u32::from_le_bytes([b[0], b[1], b[2], b[3]]))
    }

    fn recipe(&mut self) -> Option<Recipe> {
        let zenny = self.u32()?;
        let mut materials = [Material::EMPTY; 4];
        for slot in &mut materials {
            slot.item = self.u16()?;
            slot.quantity = self.u16()?;
        }
        Some(Recipe { zenny, materials })
    }

    fn cstr(&mut self, len: usize) -> Option<&'static CStr> {
        let raw = self.take(len)?;
        let cstr = CString::new(raw).ok()?;
        Some(Box::leak(cstr.into_boxed_c_str()))
    }
}

/// Read an `MFZE` v1 manifest from RomFS and register all equipment, levels,
/// recipes, upgrades, sale prices, and native badge rows.
pub fn register_manifest(
    manifest_path: &CStr,
    weapon: WeaponId,
    archive: &'static CStr,
    registry: &WeaponRegistry,
) -> Result<(), RegisterError> {
    let bytes = QuestManager::current()
        .ok_or(RegisterError::Invalid)?
        .read_romfs(manifest_path)
        .map_err(|_| RegisterError::Invalid)?
        .ok_or(RegisterError::Invalid)?;
    register_manifest_bytes(&bytes, weapon, archive, registry)
}

/// Parse an `MFZE` v1 manifest buffer and register all entries.
pub fn register_manifest_bytes(
    bytes: &[u8],
    weapon: WeaponId,
    archive: &'static CStr,
    registry: &WeaponRegistry,
) -> Result<(), RegisterError> {
    if bytes.len() < HEADER_SIZE || &bytes[0..4] != MAGIC {
        return Err(RegisterError::Invalid);
    }
    let mut cur = Cursor::new(bytes);
    let _ = cur.take(4);
    let version = cur.u16().ok_or(RegisterError::Invalid)?;
    let count = cur.u16().ok_or(RegisterError::Invalid)? as usize;
    if version != VERSION {
        return Err(RegisterError::Invalid);
    }

    for _ in 0..count {
        if cur.bytes.len().saturating_sub(cur.pos) < ITEM_HEADER_SIZE {
            return Err(RegisterError::Invalid);
        }
        let id_raw = cur.u16().ok_or(RegisterError::Invalid)?;
        let id = EquipmentId::new(id_raw).ok_or(RegisterError::Invalid)?;
        let rarity = cur.u8().ok_or(RegisterError::Invalid)?;
        let flags = cur.u8().ok_or(RegisterError::Invalid)?;
        let elem0 = Element::from_raw(cur.u8().ok_or(RegisterError::Invalid)?);
        let elem1 = Element::from_raw(cur.u8().ok_or(RegisterError::Invalid)?);
        let special_skill = u8::try_from(cur.u16().ok_or(RegisterError::Invalid)?)
            .map_err(|_| RegisterError::Invalid)?;
        let sound_material = u8::try_from(cur.u16().ok_or(RegisterError::Invalid)?)
            .map_err(|_| RegisterError::Invalid)?;
        let sound_request = cur.u16().ok_or(RegisterError::Invalid)?;
        let purchase_price = cur.u32().ok_or(RegisterError::Invalid)?;
        let forge_recipe = cur.recipe().ok_or(RegisterError::Invalid)?;
        let level_count = cur.u16().ok_or(RegisterError::Invalid)? as usize;
        let name_len = cur.u16().ok_or(RegisterError::Invalid)? as usize;
        let details_len = cur.u16().ok_or(RegisterError::Invalid)? as usize;
        let model_len = cur.u16().ok_or(RegisterError::Invalid)? as usize;

        let name = cur.cstr(name_len).ok_or(RegisterError::Invalid)?;
        let details = cur.cstr(details_len).ok_or(RegisterError::Invalid)?;
        let model = if flags & FLAG_MODEL != 0 {
            let model_path = cur.cstr(model_len).ok_or(RegisterError::Invalid)?;
            Some(EquipmentModel {
                archive,
                model: model_path,
            })
        } else {
            let _ = cur.take(model_len).ok_or(RegisterError::Invalid)?;
            None
        };

        let mut levels = Vec::with_capacity(level_count);
        let mut upgrades = Vec::new();
        let mut sales = Vec::new();
        let mut native_rows = Vec::new();

        for idx in 0..level_count {
            if cur.bytes.len().saturating_sub(cur.pos) < LEVEL_ENTRY_SIZE {
                return Err(RegisterError::Invalid);
            }
            let attack = cur.i16().ok_or(RegisterError::Invalid)?;
            let sharpness_type = cur.u8().ok_or(RegisterError::Invalid)?;
            let sharpness_level = cur.u8().ok_or(RegisterError::Invalid)?;
            let slots = cur.u8().ok_or(RegisterError::Invalid)?;
            let defense = cur.u8().ok_or(RegisterError::Invalid)?;
            let affinity = cur.i8().ok_or(RegisterError::Invalid)?;
            let has_upgrade = cur.u8().ok_or(RegisterError::Invalid)? != 0;
            let elem_v0 = cur.u8().ok_or(RegisterError::Invalid)?;
            let elem_v1 = cur.u8().ok_or(RegisterError::Invalid)?;
            let has_sale = cur.u8().ok_or(RegisterError::Invalid)? != 0;
            let has_native = cur.u8().ok_or(RegisterError::Invalid)? != 0;
            let sale_price = cur.u32().ok_or(RegisterError::Invalid)?;
            let native_kind = cur.u8().ok_or(RegisterError::Invalid)?;
            let native_series = cur.u8().ok_or(RegisterError::Invalid)?;
            let native_level = cur.u8().ok_or(RegisterError::Invalid)?;
            let _pad = cur.u8().ok_or(RegisterError::Invalid)?;
            let upgrade_recipe = cur.recipe().ok_or(RegisterError::Invalid)?;

            levels.push(EquipmentLevel {
                attack,
                sharpness_type,
                sharpness_level,
                slots,
                defense,
                affinity,
                element_values: [i16::from(elem_v0), i16::from(elem_v1)],
            });
            if has_upgrade {
                upgrades.push((idx as u16, upgrade_recipe));
            }
            if has_sale {
                sales.push((idx as u16, sale_price));
            }
            if has_native {
                let kind = WeaponKind::from_gu(native_kind).ok_or(RegisterError::Invalid)?;
                native_rows.push((idx as u16, kind, native_series, native_level));
            }
        }

        let equipment = Box::leak(Box::new(WeaponEquipment {
            id,
            weapon,
            rarity,
            elements: [elem0, elem1],
            special_skill,
            sound_material,
            sound_request,
        }));
        let levels_static: &'static [EquipmentLevel] = Box::leak(levels.into_boxed_slice());
        registry.register_equipment(equipment, levels_static, name, details, model)?;

        for (lvl, kind, series, native_lvl) in native_rows {
            trade::register_native_level(id, lvl, kind, u16::from(series), native_lvl)?;
        }
        if flags & FLAG_PURCHASE != 0 {
            trade::register_purchase(id, purchase_price)?;
        }
        if flags & FLAG_FORGE != 0 {
            trade::register_recipe(id, forge_recipe)?;
        }
        for (lvl, recipe) in upgrades {
            trade::register_upgrade(id, lvl, recipe)?;
        }
        for (lvl, price) in sales {
            trade::register_sale_price(id, lvl, price)?;
        }
    }

    if cur.pos != cur.bytes.len() {
        return Err(RegisterError::Invalid);
    }
    Ok(())
}
