//! Bind the equipment's rModel at GU's weapon-part construction boundary.
use super::{gu, guild, inventory, profile, resource, set};
use crate::weapon::records;
use core::sync::atomic::{AtomicU16, Ordering};
use mhgu_sdk::weapon::EquipmentModel;
use mhgu_sdk::weapon::style::hunter;

mod part_motion;
mod title;

static PREVIEW: AtomicU16 = AtomicU16::new(0);

pub(super) fn preview(equipment: u16) {
    PREVIEW.store(equipment, Ordering::Relaxed);
}

unsafe fn read(addr: u32) -> u32 {
    unsafe { (addr as *const u32).read_unaligned() }
}

pub(super) fn mesh(model: EquipmentModel) -> Option<u32> {
    match request_mesh(model) {
        resource::Load::Ready(mesh) => Some(mesh),
        _ => None,
    }
}

fn request_mesh(model: EquipmentModel) -> resource::Load {
    match resource::request(0x2124df0, model.archive) {
        resource::Load::Ready(_) => resource::request(0x21251c8, model.model),
        status => status,
    }
}

unsafe fn equipment(manager: u32, actor: u32) -> Option<inventory::RegisteredEquipment> {
    unsafe {
        let equipment = read(actor + 5060);
        if equipment == manager + 13884 {
            guild::preview_equipment(manager, actor).map(|weapon| weapon.definition)
        } else if equipment == manager + 12508 || actor == read(manager + 44) {
            inventory::definition(PREVIEW.load(Ordering::Relaxed))
                .map(|(_, e)| e)
                .or_else(|| records::display(equipment).map(|w| w.definition))
        } else {
            records::display(equipment)
                .or_else(|| profile::peer_model(actor, equipment))
                .map(|weapon| weapon.definition)
        }
    }
}

// GU reapplies the copied equipment while constructing its preview hunter.
#[forge::hook(offset = 0x276478)]
unsafe fn apply_preview_equipment(kind: u32, actor: u32, source: u32) -> u32 {
    unsafe {
        let manager = read(forge::mem::text_addr() + 0x1885b58);
        if manager == 0 || source != manager + 12508 || actor != read(manager + 44) {
            return original!(kind, actor, source);
        }
        let Some(weapon) = records::copied(source) else {
            return original!(kind, actor, source);
        };
        let result = title::during_apply(actor, weapon.title_model(), || original!(kind, actor, source));
        // An unavailable retail row is replaced from a temporary record by
        // 26E964. Keep the save slot's weapon identity through that rebuild.
        records::store(source + 24, Some(weapon));
        result
    }
}

// uPlParts' weapon vtable uses 3077F0 as its update entry.
#[forge::hook(offset = 0x3077f0)]
unsafe fn update_preview_weapon(part: u32) -> u32 {
    unsafe {
        let actor = read(part + 48);
        let manager = read(forge::mem::text_addr() + 0x1885b58);
        if actor == 0
            || manager == 0
            || read(actor + 5060) != manager + 13884
            || read(actor + 9120) != part
            || !mhgu_sdk::service::on_game_thread()
        {
            return original!(part);
        }
        let Some(model) = equipment(manager, actor).and_then(|w| w.model) else {
            return original!(part);
        };
        // 289670 binds once. The archive and its rModel can finish loading
        // on different frames; retry on the live primary part until it owns the mesh.
        if let Some(ready) = mesh(model)
            && read(part + 240) != ready
        {
            let args = [
                0,
                read(part + 5104),
                read(part + 5108),
                read(part + 5112),
                ready,
                0,
                0,
                0,
                0,
                0,
            ];
            gu!(0x307f18, part, args.as_ptr() as u32);
        }
        original!(part)
    }
}

#[forge::hook(offset = 0x307f18)]
unsafe fn bind(part: u32, args: *const [u32; 10]) -> u32 {
    unsafe {
        let manager = read(forge::mem::text_addr() + 0x1885b58);
        let actor = read(part + 48);
        if manager == 0 || actor == 0 || args.is_null() || !mhgu_sdk::service::on_game_thread() {
            return original!(part, args);
        }
        let Some(definition) = equipment(manager, actor) else {
            return original!(part, args);
        };
        let Some(model) = definition.model.and_then(mesh) else {
            return original!(part, args);
        };
        // 289670 builds ten words for this call. 939DA4 (virtual +88)
        // retains the mesh and rebinds the skeleton. The single model owns
        // all its moving parts. Its tracks are chosen during the part update.
        let mut binding = *args;
        binding[4] = if binding[0] == 0 { model } else { 0 };
        binding[5..].fill(0);
        let result = original!(part, &binding);
        if binding[0] == 0 && part_motion::registered(definition).is_some() {
            // The registered track runs after 3078B8. Skip the fallback
            // weapon's track and visual effects in the rest of 3077F0.
            set(part, 5080, 0u16);
        }
        result
    }
}

#[forge::hook(offset = 0x53aad8)]
unsafe fn hit_joint(actor: u32, joint: i32) -> u32 {
    if !(0x4000..0x40ff).contains(&joint) {
        return original!(actor, joint);
    }
    unsafe {
        // HTS primary weapon joints are in a separate namespace from the
        // hunter skeleton. Only the geometry lookup changes owners.
        if actor == 0 || !hunter::is_quest(actor) {
            return 0;
        }
        let part = read(actor + 9120);
        if part == 0 || read(part + 48) != actor || read(part + 240) == 0 {
            return 0;
        }
        mhgu_sdk::weapon::style::particle::joint_matrix(part, joint as u32 & 0xff).unwrap_or(0)
    }
}

pub(super) fn install(base: u32) {
    forge::install_hook!(base, bind);
    forge::install_hook!(base, apply_preview_equipment);
    forge::install_hook!(base, update_preview_weapon);
    forge::install_hook!(base, hit_joint);
    title::install(base);
    part_motion::install(base);
}
