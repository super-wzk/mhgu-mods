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

// Recover hunter parts (both quest and lobby/town, including roaming peers)
// when GU's 288D10 -> 152960 lookup returned 0 during a rapid scene transition
// or peer actor rebuild (leaving state=1, pending!=MAX).
#[derive(Clone, Copy)]
struct RecoverySlot {
    pending: u32,
    stage: u8,
    attempts: u8,
    wait: u8,
}

impl RecoverySlot {
    const EMPTY: Self = Self {
        pending: u32::MAX,
        stage: 0,
        attempts: 0,
        wait: 0,
    };
}

#[derive(Clone, Copy)]
struct ActorRecovery {
    actor: u32,
    last_used: u32,
    slots: [RecoverySlot; 9],
}

impl ActorRecovery {
    const EMPTY: Self = Self {
        actor: 0,
        last_used: 0,
        slots: [RecoverySlot::EMPTY; 9],
    };
}

struct RecoveryTable {
    tick: u32,
    entries: [ActorRecovery; 8],
}

impl RecoveryTable {
    const EMPTY: Self = Self {
        tick: 0,
        entries: [ActorRecovery::EMPTY; 8],
    };

    fn entry_mut(&mut self, actor: u32) -> &mut ActorRecovery {
        self.tick = self.tick.wrapping_add(1);
        let tick = self.tick;
        if let Some(idx) = self.entries.iter().position(|e| e.actor == actor) {
            self.entries[idx].last_used = tick;
            return &mut self.entries[idx];
        }
        let idx = self
            .entries
            .iter()
            .position(|e| e.actor == 0)
            .unwrap_or_else(|| {
                self.entries
                    .iter()
                    .enumerate()
                    .min_by_key(|(_, e)| e.last_used)
                    .map_or(0, |(i, _)| i)
            });
        self.entries[idx] = ActorRecovery {
            actor,
            last_used: tick,
            slots: [RecoverySlot::EMPTY; 9],
        };
        &mut self.entries[idx]
    }
}

static PART_RECOVERY: Shared<RecoveryTable> = Shared::new(RecoveryTable::EMPTY);
const MAX_RECOVERY_ATTEMPTS: u8 = 3;

pub(crate) fn forget_actor(actor: u32) {
    if actor == 0 {
        return;
    }
    PART_RECOVERY.with(|table| {
        for entry in &mut table.entries {
            if entry.actor == actor {
                *entry = ActorRecovery::EMPTY;
            }
        }
    });
}

unsafe fn native_model_key(actor: u32, slot: usize, model_id: u32) -> u32 {
    unsafe {
        if slot <= 6 {
            if slot <= 4 && model_id >= u32::from(mhgu_sdk::armor::NATIVE_ARMOR_MODEL_LIMIT) {
                return 0;
            }
            let get_gender: unsafe extern "C" fn(u32) -> u32 =
                core::mem::transmute(read(read(actor) + 356));
            let gender = get_gender(actor);
            gu!(0x286658, actor, gender, slot as u32, model_id)
        } else {
            let equip = read(actor + 5060);
            if equip == 0 {
                return 0;
            }
            let kind = *((equip + 1236) as *const u8);
            let native_limit = mhgu_sdk::weapon::WeaponKind::from_gu(kind)
                .map_or(200, |k| u32::from(mhgu_sdk::weapon::native::native_model_limit(k)));
            if model_id >= native_limit {
                return 0;
            }
            gu!(0x286ac0, actor, u32::from(kind), (slot - 7) as u32, model_id)
        }
    }
}

unsafe fn release_ticket(res_mgr: u32, actor: u32, ticket: u32) {
    unsafe {
        let arc = read(actor + 9796 + 4 * ticket);
        if arc != 0 {
            gu!(0x152f6c, res_mgr, arc, actor);
            set(actor, 9796 + 4 * ticket, 0u32);
        }
    }
}

unsafe fn recover_failed_parts(manager: u32, actor: u32) {
    unsafe {
        if (read(actor + 5068) & 8) != 0 || read(actor + 9344) != 0 {
            return;
        }
        let base = forge::mem::text_addr();
        let res_mgr = read(base + 0x18571e8);
        if res_mgr == 0 {
            return;
        }
        let is_extended_weapon = manager != 0 && equipment(manager, actor).is_some();
        let mut actions: [(u8, u32, u32); 9] = [(0, 0, 0); 9]; // (action: 1=probe/rebind, 2=rerequest, part, pending)
        PART_RECOVERY.with(|table| {
            let entry = table.entry_mut(actor);
            for slot in 0..9usize {
                if slot >= 7 && is_extended_weapon {
                    entry.slots[slot] = RecoverySlot::EMPTY;
                    continue;
                }
                let part = read(actor + 9092 + 4 * slot as u32);
                if part == 0 || read(part + 48) != actor {
                    entry.slots[slot] = RecoverySlot::EMPTY;
                    continue;
                }
                let state = read(part + 4984);
                let pending = read(part + 4988);
                let st = &mut entry.slots[slot];
                if pending == u32::MAX {
                    *st = RecoverySlot::EMPTY;
                    continue;
                }
                if state != 1 {
                    continue;
                }
                if st.pending != pending {
                    *st = RecoverySlot {
                        pending,
                        stage: 0,
                        attempts: 0,
                        wait: 2,
                    };
                }
                if st.wait > 0 {
                    st.wait -= 1;
                    continue;
                }
                if st.stage == 1 {
                    st.stage = 0;
                    st.wait = 10;
                    actions[slot] = (2, part, pending);
                } else if st.attempts < MAX_RECOVERY_ATTEMPTS {
                    st.attempts += 1;
                    actions[slot] = (1, part, pending);
                }
            }
        });
        for (slot, (action, part, pending)) in actions.into_iter().enumerate() {
            if action == 1 {
                let key = native_model_key(actor, slot, pending);
                let found = if key != 0 {
                    gu!(0x152960, res_mgr, key)
                } else {
                    0
                };
                if found != 0 {
                    gu!(0x887660, found);
                    gu!(0x306e98, part, 3);
                    PART_RECOVERY.with(|table| {
                        if let Some(entry) = table.entries.iter_mut().find(|e| e.actor == actor) {
                            entry.slots[slot].wait = 10;
                        }
                    });
                } else {
                    // The rArchive is cached with flags&1==1 while its child rModel is gone.
                    // Release the stale ticket and re-request via native 2899FC after 2 frames.
                    let ticket = if slot <= 6 {
                        16 + slot as u32
                    } else if slot == 7 {
                        23
                    } else {
                        24
                    };
                    release_ticket(res_mgr, actor, ticket);
                    PART_RECOVERY.with(|table| {
                        if let Some(entry) = table.entries.iter_mut().find(|e| e.actor == actor) {
                            let st = &mut entry.slots[slot];
                            st.stage = 1;
                            st.wait = 2;
                        }
                    });
                }
            } else if action == 2 {
                gu!(0x2899fc, actor, slot as u32, pending);
            }
        }
    }
}

// 27B9C8 continues to update the hunter even if 288954 completed the retail
// request without a mesh. Repair an idle part through its native bind.
#[forge::hook(offset = 0x288954)]
unsafe fn update_parts(actor: u32) -> u32 {
    let result = original!(actor);
    unsafe {
        if mhgu_sdk::service::on_game_thread() {
            crate::weapon::style::archive::poll_pending();
        } else {
            return result;
        }
        let role = read(actor + 5064);
        if role != 0 && role != 1 {
            return result;
        }
        let manager = read(forge::mem::text_addr() + 0x1885b58);
        recover_failed_parts(manager, actor);
        if role != 1 || manager == 0 {
            return result;
        }
        if !(0..4).any(|slot| read(manager + 28 + slot * 4) == actor) {
            return result;
        }
        if read(actor + 9344) & 1 != 0 {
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
