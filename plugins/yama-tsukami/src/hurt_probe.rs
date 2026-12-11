//! Bounded read-only samples for the seven-area quest's ordinary weapon path.
use forge::log::prelude::info;

#[derive(Default)]
struct Probe {
    actor: u32,
    area_updates: u8,
    attempts: u8,
    hp: u32,
    hp_changes: u8,
}

static mut PROBE: Probe = Probe {
    actor: 0,
    area_updates: 0,
    attempts: 0,
    hp: 0,
    hp_changes: 0,
};

// Construction, try-hit, bone update and teardown all run on the game thread.
pub(super) fn created(actor: u32) {
    unsafe { PROBE = Probe { actor, ..Probe::default() } };
}

pub(super) unsafe fn destroyed(actor: u32) {
    if unsafe { PROBE.actor } == actor {
        unsafe { PROBE = Probe::default() };
    }
}

unsafe fn read<T: Copy>(address: u32) -> T {
    unsafe { (address as *const T).read() }
}

pub(super) unsafe fn after_bones(actor: u32, base: u32) {
    unsafe {
        if actor != PROBE.actor {
            return;
        }
        let hunter_manager = read::<u32>(base + 0x2126f48);
        if hunter_manager == 0 {
            return;
        }
        let hunter = read::<u32>(hunter_manager + 0x58);
        if hunter == 0 || read::<u8>(hunter + 0x1054) != 7 || read::<u8>(actor + 0x1054) != 7 {
            return;
        }
        let body = read::<u32>(actor + 0x1428);
        if body == 0 {
            return;
        }
        let hp = read::<u32>(body + 0x370);
        if PROBE.area_updates < 8 {
            PROBE.area_updates += 1;
            PROBE.hp = hp;
            if PROBE.area_updates == 8 {
                let manager = read::<u32>(base + 0x1857830);
                let resource = read::<u32>(actor + 0x75cc);
                let data = if resource != 0 { read::<u32>(resource + 0x64) } else { 0 };
                let rows = if data != 0 && read::<u32>(data) == 0x0044_4442 {
                    read::<u32>(data + 8)
                } else {
                    0
                };
                let (start, total, expanded) = cache_rows(manager, body, rows);
                let registered = read::<u8>(actor + 0xb5f9);
                let loaded = read::<u8>(actor + 0x7652);
                let enabled = read::<u8>(body + 0x1a0);
                let blocked = read::<u8>(body + 0x5ac);
                let flags = read::<u8>(actor + 0x1404);
                info!("yama-tsukami: hurt resource rows={rows} cache={start}/{total} shapes={expanded} hp={hp} active={registered}/{loaded}/{enabled} blocked={blocked} flags={flags:x}");
            }
        } else if PROBE.hp != hp && PROBE.hp_changes < 6 {
            let old = PROBE.hp;
            PROBE.hp = hp;
            PROBE.hp_changes += 1;
            info!("yama-tsukami: native HP {old} -> {hp}");
        }
    }
}

unsafe fn cache_rows(manager: u32, body: u32, rows: u32) -> (u32, u32, u32) {
    unsafe {
        let start = read::<u32>(body + 0x500);
        if manager == 0 {
            return (start, 0, 0);
        }
        let total = read::<u32>(manager + 0x201c).min(255);
        let end = start.saturating_add(rows).min(total);
        let expanded = (start..end)
            .filter(|&slot| matches!(read::<u8>(manager + 0x1c + 32 * slot), 1 | 2))
            .count() as u32;
        (start, total, expanded)
    }
}

pub(super) struct Contact {
    body: u32,
    pending: u8,
    accumulated: u32,
    serial: u16,
    volumes: u32,
}

pub(super) unsafe fn before_contact(
    manager: u32,
    attack: u32,
    actor: u32,
    base: u32,
) -> Option<Contact> {
    unsafe {
        if actor != PROBE.actor || PROBE.attempts >= 12 {
            return None;
        }
        let hunter_manager = read::<u32>(base + 0x2126f48);
        if hunter_manager == 0 {
            return None;
        }
        let hunter = read::<u32>(hunter_manager + 0x58);
        if hunter == 0 || (read::<u32>(attack + 0x0c) != hunter
            && read::<u32>(attack + 0x70) != hunter)
        {
            return None;
        }
        let body = read::<u32>(actor + 0x1428);
        if body == 0 {
            return None;
        }
        let serial = read::<u16>(attack + 0x34);
        let (_, _, volumes) = cache_rows(manager, body, 38);
        Some(Contact {
            body,
            pending: read(body + 0x444),
            accumulated: part_damage(body),
            serial,
            volumes,
        })
    }
}

pub(super) unsafe fn after_contact(before: Contact, attack: u32, actor: u32) {
    unsafe {
        if read::<u32>(actor + 0x1428) != before.body {
            return;
        }
        PROBE.attempts += 1;
        let kind = read::<u8>(attack + 0x3a);
        let pending = read::<u8>(before.body + 0x444);
        let damage = part_damage(before.body);
        info!("yama-tsukami: native weapon check serial={} kind={kind} shapes={} pending={}->{pending} part damage={}->{damage}",
            before.serial, before.volumes, before.pending, before.accumulated);
    }
}

unsafe fn part_damage(body: u32) -> u32 {
    (0..8).map(|part| unsafe { u32::from(read::<u16>(body + 0x488 + 2 * part)) }).sum()
}
