//! Generic per-instance customization, stat resolution, and detail-panel hooks for independent weapons.
use super::{inventory, records};
use crate::save::CHARACTER;
use alloc::{collections::BTreeMap, vec::Vec};
use mhgu_sdk::{
    service::on_game_thread,
    sync::Shared,
    weapon::{
        Element, EquipmentLevel, WeaponId,
        customization::{
            CustomParams, CustomizationOption, CustomizationProvider, EffectiveWeaponStats,
            MAX_OPTIONS, PanelInfo, Service, publish,
        },
    },
};

static PROVIDERS: Shared<BTreeMap<u16, &'static CustomizationProvider>> =
    Shared::new(BTreeMap::new());

unsafe extern "C" fn bind(weapon_id: u16, provider: *const CustomizationProvider) -> u32 {
    if !on_game_thread() || provider.is_null() {
        return 1;
    }
    let Some(id) = WeaponId::new(weapon_id) else {
        return 1;
    };
    if !inventory::is_weapon_type_registered(id) {
        return 1;
    }
    let provider = unsafe { &*provider };
    PROVIDERS.with(|map| match map.entry(weapon_id) {
        alloc::collections::btree_map::Entry::Vacant(slot) => {
            slot.insert(provider);
            0
        }
        alloc::collections::btree_map::Entry::Occupied(_) => 2,
    })
}

unsafe extern "C" fn params_for_actor(actor: u32, out: *mut CustomParams) -> bool {
    if !on_game_thread() || actor == 0 || out.is_null() {
        return false;
    }
    let equip = unsafe { inventory::actor_equipment(actor) };
    let weapon = if equip != 0 {
        unsafe { records::for_record(equip + 24) }
    } else {
        None
    };
    let Some(weapon) = weapon.filter(|w| w.definition.native.is_none()) else {
        return false;
    };
    unsafe { out.write(weapon.custom_bytes()) };
    true
}

unsafe extern "C" fn params_for_instance(instance_id: u32, out: *mut CustomParams) -> bool {
    if !on_game_thread() || out.is_null() {
        return false;
    }
    let stored = CHARACTER.with(|save| {
        let id = if instance_id == 0 {
            save.equipment_box.equipped?
        } else {
            instance_id
        };
        save.equipment_box.weapon(id).copied()
    });
    let Some(stored) = stored else {
        return false;
    };
    if inventory::definition(stored.equipment).is_none_or(|d| d.native.is_some()) {
        return false;
    }
    let bytes = stored
        .parameters
        .and_then(crate::equipment::inventory::WeaponParameters::custom)
        .unwrap_or([0; 8]);
    unsafe { out.write(bytes) };
    true
}

fn provider_for(w: records::DisplayEquipment) -> Option<&'static CustomizationProvider> {
    if w.definition.native.is_some() {
        return None;
    }
    let weapon_id = w.definition.equipment.weapon.get();
    PROVIDERS.with(|map| map.get(&weapon_id).copied())
}

#[derive(Clone, Copy)]
pub(crate) struct ResolvedStats {
    pub level: EquipmentLevel,
    pub elements: [Element; 2],
    pub sharpness: Option<[u16; 7]>,
}

fn valid_sharpness_curve(curve: &[u16; 7]) -> bool {
    curve[6] == 450 && curve.windows(2).all(|w| w[0] <= w[1])
}

pub(crate) fn resolve_stats(w: records::DisplayEquipment) -> ResolvedStats {
    let base_level = w.definition.levels[usize::from(w.upgrade)];
    let base_elements = w.definition.equipment.elements;
    let base_sharpness = w
        .definition
        .sharpness
        .get(usize::from(w.upgrade))
        .copied()
        .flatten();
    let Some(f) = provider_for(w).and_then(|p| p.resolve_stats) else {
        return ResolvedStats {
            level: base_level,
            elements: base_elements,
            sharpness: base_sharpness,
        };
    };
    let mut stats = EffectiveWeaponStats {
        attack: base_level.attack,
        element_values: base_level.element_values,
        elements: base_elements,
        defense: base_level.defense,
        affinity: base_level.affinity,
        slots: base_level.slots,
        sharpness_type: base_level.sharpness_type,
        sharpness_level: base_level.sharpness_level,
        use_custom_sharpness: base_sharpness.is_some(),
        sharpness: base_sharpness.unwrap_or([0; 7]),
    };
    let params = w.custom_bytes();
    unsafe {
        f(
            w.definition.equipment.id.get(),
            w.upgrade,
            &params,
            &mut stats,
        );
    }
    let elements = stats
        .elements
        .map(|el| if el.id() <= 9 { el } else { Element::NONE });
    let element_values = [0, 1].map(|i| {
        if elements[i].id() == 0 {
            0
        } else {
            stats.element_values[i].max(0)
        }
    });
    let sharpness_type = if stats.sharpness_type < 164 {
        stats.sharpness_type
    } else {
        base_level.sharpness_type
    };
    let sharpness = if stats.use_custom_sharpness && valid_sharpness_curve(&stats.sharpness) {
        Some(stats.sharpness)
    } else if sharpness_type != base_level.sharpness_type {
        None
    } else {
        base_sharpness
    };
    ResolvedStats {
        level: EquipmentLevel {
            attack: stats.attack.max(0),
            element_values,
            defense: stats.defense,
            affinity: stats.affinity.clamp(-100, 100),
            slots: stats.slots.min(3),
            sharpness_type,
            sharpness_level: stats.sharpness_level.min(12),
        },
        elements,
        sharpness,
    }
}

pub(crate) fn panel_info(w: records::DisplayEquipment) -> Option<PanelInfo> {
    let f = provider_for(w)?.panel?;
    let params = w.custom_bytes();
    let mut info = PanelInfo::EMPTY;
    unsafe { f(w.definition.equipment.id.get(), w.upgrade, &params, &mut info) }.then_some(info)
}

pub(crate) fn options(w: records::DisplayEquipment) -> Vec<CustomizationOption> {
    let Some(f) = provider_for(w).and_then(|p| p.list_options) else {
        return Vec::new();
    };
    let params = w.custom_bytes();
    let mut buf = [CustomizationOption::EMPTY; MAX_OPTIONS];
    let count = unsafe {
        f(
            w.definition.equipment.id.get(),
            w.upgrade,
            &params,
            buf.as_mut_ptr(),
            buf.len(),
        )
    }
    .min(buf.len());
    buf[..count].to_vec()
}

pub(crate) fn has_options(w: records::DisplayEquipment) -> bool {
    !options(w).is_empty()
}

pub(super) fn install() {
    static API: Service = Service {
        bind,
        params_for_actor,
        params_for_instance,
    };
    unsafe { publish(&API) };
}
