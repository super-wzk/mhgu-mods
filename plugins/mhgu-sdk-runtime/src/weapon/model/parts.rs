//! Supply registered meshes at GU's weapon-part preparation stage.
use super::inventory::RegisteredEquipment;
use super::{equipment, gu, mesh, read, records, request_mesh, resource, set};
use mhgu_sdk::sync::Shared;
use resource::Load;

// During 276478 the retail rebuild can temporarily clear the weapon record.
static APPLYING: Shared<(u32, Option<RegisteredEquipment>)> = Shared::new((0, None));
pub(super) fn during_apply<T>(
    actor: u32,
    model: Option<RegisteredEquipment>,
    apply: impl FnOnce() -> T,
) -> T {
    let previous = APPLYING.with(|saved| core::mem::replace(saved, (actor, model)));
    let result = apply();
    APPLYING.with(|saved| *saved = previous);
    result
}

// Only the current preview hunter owns these two native part slots.
static REQUESTS: Shared<[Option<(u32, u32)>; 2]> = Shared::new([None; 2]);

unsafe fn selection(actor: u32) -> Option<RegisteredEquipment> {
    let manager = unsafe { read(forge::mem::text_addr() + 0x1885b58) };
    if manager == 0
        || unsafe { actor != read(manager + 44) || read(actor + 5060) != manager + 12508 }
    {
        return None;
    }
    APPLYING
        .with(|saved| (saved.0 == actor).then_some(saved.1).flatten())
        .or_else(|| records::copied(manager + 12508)?.title_equipment())
}

unsafe fn supply(part: u32, mesh: u32) {
    // 289670 consumes +4996 and releases the pending reference after binding.
    // A zero mesh detaches the previous part for single-model weapons.
    unsafe {
        gu!(0x3071f8, part, mesh);
        gu!(0x307238, part, 0);
        gu!(0x307278, part, 0);
        for track in 0..4 {
            gu!(0x3072b8, part, 0, track);
        }
        gu!(0x3072f8, part, 0);
        if mesh != 0 {
            gu!(0x306e98, part, 4);
        } else {
            set(part, 4988, u32::MAX);
            gu!(0x306e98, part, 5);
        }
    }
}

#[forge::hook(offset = 0x2875c0)]
unsafe fn request(actor: u32, slot: u32, number: u32) -> u32 {
    if !(7..=8).contains(&slot) || unsafe { read(actor + 5064) } != 2 {
        return original!(actor, slot, number);
    }
    let index = (slot - 7) as usize;
    let part = unsafe { read(actor + 9092 + 4 * slot) };
    let custom = number != u32::MAX
        && part != 0
        && unsafe { selection(actor) }
            .and_then(|w| w.part_model(index).or(w.model))
            .is_some_and(|model| !matches!(request_mesh(model), Load::Missing));
    REQUESTS.with(|jobs| jobs[index] = custom.then_some((actor, part)));
    if custom {
        // 2899FC already accepted the request. 288954 still waits for the
        // body (and for the main part before the offhand) before preparation.
        0
    } else {
        original!(actor, slot, number)
    }
}

#[forge::hook(offset = 0x288d10)]
unsafe fn prepare(actor: u32, slot: u32, part: u32) -> u32 {
    if slot <= 4 {
        if let Some(res) = unsafe { crate::equipment::prepare_native_part(actor, slot, part) } {
            return res;
        }
        return original!(actor, slot, part);
    }
    if !(7..=8).contains(&slot) {
        return original!(actor, slot, part);
    }
    let index = (slot - 7) as usize;
    let role = unsafe { read(actor + 5064) };
    if role == 0 {
        let manager = unsafe { read(forge::mem::text_addr() + 0x1885b58) };
        if manager != 0 && unsafe { read(part + 4988) } != u32::MAX
            && let Some(weapon) = unsafe { equipment(manager, actor) }
            && let Some(model) = weapon.part_model(index)
        {
            let mesh = match request_mesh(model) {
                Load::Ready(mesh) => mesh,
                Load::Pending => return 0,
                Load::Missing => {
                    return unsafe { crate::equipment::prepare_native_part(actor, slot, part) }
                        .unwrap_or_else(|| original!(actor, slot, part));
                }
            };
            // The Great Sword template requests only its primary slot. Wait
            // for both models before 289670 binds the primary and adds the
            // registered offhand. The original resource request stays intact
            // so GU can still fall back if the custom mesh is unavailable.
            if index == 0 && let Some(offhand) = weapon.part_model(1)
                && matches!(request_mesh(offhand), Load::Pending)
            {
                return 0;
            }
            unsafe { supply(part, mesh) };
            return 0;
        }
        return unsafe { crate::equipment::prepare_native_part(actor, slot, part) }
            .unwrap_or_else(|| original!(actor, slot, part));
    }
    if role != 2 {
        return unsafe { crate::equipment::prepare_native_part(actor, slot, part) }
            .unwrap_or_else(|| original!(actor, slot, part));
    }
    if REQUESTS.with(|jobs| jobs[index]) != Some((actor, part)) {
        return unsafe { crate::equipment::prepare_native_part(actor, slot, part) }
            .unwrap_or_else(|| original!(actor, slot, part));
    }
    let state = unsafe { selection(actor) }.map_or(Load::Missing, |w| {
        if let Some(model) = w.part_model(index) {
            request_mesh(model)
        } else if w.model.is_some() {
            Load::Ready(0)
        } else {
            Load::Missing
        }
    });
    if matches!(state, Load::Pending) {
        return 0;
    }
    REQUESTS.with(|jobs| jobs[index] = None);
    if let Load::Ready(mesh) = state {
        unsafe { supply(part, mesh) };
    } else {
        // Request the retail resources if the expanded request failed or the
        // displayed slot changed. Stage 2 waits for those tickets as usual.
        unsafe {
            gu!(0x306e98, part, 2);
            gu!(0x2875c0, actor, slot, read(part + 4988));
        }
    }
    0
}

// 27B9C8 continues to update the lobby hunter even if 288954 completed the
// retail request without a mesh. Repair an idle part through its native bind.
#[forge::hook(offset = 0x288954)]
unsafe fn update_parts(actor: u32) -> u32 {
    let result = original!(actor);
    unsafe {
        if read(actor + 5064) != 1 || !mhgu_sdk::service::on_game_thread() {
            return result;
        }
        let manager = read(forge::mem::text_addr() + 0x1885b58);
        if manager == 0
            || !(0..4).any(|slot| read(manager + 28 + slot * 4) == actor)
            || read(actor + 9344) & 1 != 0
        {
            return result;
        }
        let part = read(actor + 9120);
        if part == 0 || read(part + 48) != actor || read(part + 4984) != 1 {
            return result;
        }
        // A failed retail lookup keeps the pending model number. After a
        // successful bind GU moves it to the installed field instead.
        let pending = read(part + 4988);
        let number = if pending == u32::MAX {
            read(part + 4992)
        } else {
            pending
        };
        if number == u32::MAX {
            return result;
        }
        let Some(weapon) = equipment(manager, actor) else {
            return result;
        };
        let Some(ready) = weapon.part_model(0).and_then(mesh) else {
            return result;
        };
        let other = read(actor + 9124);
        let offhand_ready = || {
            weapon.part_model(1).and_then(mesh).is_some_and(|ready| {
                other == 0 || read(other + 4984) == 1 && read(other + 240) != ready
            })
        };
        if read(part + 240) != ready || offhand_ready() {
            // Consume the ready mesh in this update. A later equipment change
            // can submit its own native request without an old mesh queued.
            set(part, 4988, number);
            supply(part, ready);
            gu!(0x289670, actor, 7, part);
        }
    }
    result
}

pub(super) fn install(base: u32) {
    forge::install_hook!(base, request);
    forge::install_hook!(base, prepare);
    forge::install_hook!(base, update_parts);
}
