//! Monster world contacts initialized with GU's shell damage format.
use super::{next_id, owner_is_live};
use crate::{
    combat::collision::{Contact, hurt::MonsterSpawn},
    memory::{Field, Object, entry, singleton},
    monster::context::MonsterContext,
    service,
    sync::Shared,
};
use alloc::{boxed::Box, vec::Vec};
use core::cell::UnsafeCell;

#[repr(C)]
pub struct WorldShellAttack {
    /// GU HDS row. The native constructor copies the fields it consumes.
    pub row: [u8; 56],
    pub hts: u32,
    pub group: u8,
    pub targets: u8,
    /// Receiver reaction for monsters. 255 uses the HDS reaction for all targets.
    pub monster_reaction: u8,
}

#[repr(C)]
#[derive(Clone, Copy)]
pub struct WorldCapsuleSweep {
    pub previous: [f32; 3],
    pub current: [f32; 3],
    pub radius: f32,
    pub duration: f32,
    pub power: u16,
    pub amount: u16,
    pub status_flags: u32,
}

#[repr(C)]
struct SweepService {
    spawn: unsafe extern "C" fn(u32, &WorldShellAttack) -> u32,
    sweep: extern "C" fn(u32, u32, &WorldCapsuleSweep) -> bool,
    contact: extern "C" fn(u32, u32) -> i32,
}

const SERVICE: service::Endpoint<SweepService> =
    service::Endpoint::new(c"mhgu::MonsterWorldAttack::Sweep", *b"MWS1");

impl MonsterContext<'_> {
    /// Create a world attack using GU's HDS damage and owner attribution.
    /// Cancel it with `cancel_world_attack` when no longer needed.
    ///
    /// # Safety
    /// `attack.hts` must be a live, loaded GU HTS resource for the call.
    /// GU retains a reference. The selected group must contain a single shape.
    pub unsafe fn spawn_world_shell_attack(&self, attack: &WorldShellAttack) -> Option<u32> {
        let service = unsafe { SERVICE.find_on_game_thread() }?;
        let id = unsafe { (service.spawn)(self.actor_address(), attack) };
        (id != 0).then_some(id)
    }

    /// Replace the capsule and damage values to use in the next GU scan.
    /// Each update is consumed once. The contact keeps its native hit serial.
    pub fn sweep_world_attack(&self, id: u32, sweep: &WorldCapsuleSweep) -> bool {
        unsafe { SERVICE.find_on_game_thread() }
            .is_some_and(|s| (s.sweep)(self.actor_address(), id, sweep))
    }

    /// Contact byte from the last completed GU scan for this world shell attack.
    /// 255 means a submitted capsule did not hit. None means it was absent.
    pub fn world_attack_contact(&self, id: u32) -> Option<u8> {
        let service = unsafe { SERVICE.find_on_game_thread() }?;
        u8::try_from((service.contact)(self.actor_address(), id)).ok()
    }
}

// Preserve the GU shell's source class, attribution and native hit direction.
// Only the shape expansion is supplied as a world-space capsule.
#[repr(C, align(16))]
struct ShellBytes(UnsafeCell<[u8; 0x15d0]>);

struct Shell(Box<ShellBytes>);

impl Shell {
    unsafe fn new(owner: u32, attack: &WorldShellAttack) -> Self {
        let shell = Self(Box::new(ShellBytes(UnsafeCell::new([0; 0x15d0]))));
        let address = shell.object().addr();
        let construct: unsafe extern "C" fn(u32) = unsafe { core::mem::transmute(entry(0x43b3f8)) };
        let init: unsafe extern "C" fn(u32, u32, u32, *const u8, u32, u32, u32, u32) =
            unsafe { core::mem::transmute(entry(0x168e98)) };
        let contact = shell.contact();
        unsafe {
            construct(address);
            init(
                contact.as_raw(),
                2,
                address,
                attack.row.as_ptr(),
                attack.hts,
                u32::from(attack.group),
                u32::from(attack.targets),
                2,
            );
        }
        contact.0.set(Field::at(110), 1u8);
        contact.0.set(Field::at(112), owner);
        contact.disable();
        shell
    }

    fn object(&self) -> Object<'_> {
        Object::from_cell(&self.0.0)
    }

    fn contact(&self) -> Contact<'_> {
        Contact(unsafe { self.object().embedded(0x13a8) })
    }
}

impl Drop for Shell {
    fn drop(&mut self) {
        let destroy: unsafe extern "C" fn(u32) = unsafe { core::mem::transmute(entry(0x43b488)) };
        unsafe { destroy(self.object().addr()) };
    }
}

struct Slot {
    id: u32,
    owner: u32,
    spawn: MonsterSpawn,
    area: u8,
    manager: u32,
    shell: Shell,
    monster_reaction: u8,
    cancelled: bool,
    pending: Option<WorldCapsuleSweep>,
    submitted: bool,
    result: Option<u8>,
}

static SLOTS: Shared<Vec<Slot>> = Shared::new(Vec::new());

unsafe extern "C" fn spawn(owner: u32, attack: &WorldShellAttack) -> u32 {
    let Some(ctx) = (unsafe { MonsterContext::from_raw(owner) }) else {
        return 0;
    };
    if !ctx.locally_owned() || ctx.health().0 == 0 || attack.hts == 0 {
        return 0;
    }
    let Some(manager) = (unsafe { singleton(0x1857830) }) else {
        return 0;
    };
    let get_group: unsafe extern "C" fn(u32, u32) -> u32 =
        unsafe { core::mem::transmute(entry(0x16a4e4)) };
    let Some(group) = (unsafe { Object::at(get_group(attack.hts, u32::from(attack.group))) })
    else {
        return 0;
    };
    let rows: u32 = group.get(Field::at(8));
    if group.get::<u32>(Field::at(4)) != 1
        || rows == 0
        || unsafe { (rows as *const u32).read() } == 0
    {
        return 0;
    }
    let id = next_id();
    let slot = Slot {
        id,
        owner,
        spawn: ctx.spawn(),
        area: ctx.area(),
        manager: manager.addr(),
        shell: unsafe { Shell::new(owner, attack) },
        monster_reaction: attack.monster_reaction,
        cancelled: false,
        pending: None,
        submitted: false,
        result: None,
    };
    SLOTS.with(|slots| slots.push(slot));
    id
}

extern "C" fn sweep(owner: u32, id: u32, capsule: &WorldCapsuleSweep) -> bool {
    if !capsule
        .previous
        .iter()
        .chain(&capsule.current)
        .all(|v| v.is_finite())
        || !capsule.radius.is_finite()
        || capsule.radius <= 0.
        || !capsule.duration.is_finite()
        || capsule.duration <= 0.
        || capsule.power > i16::MAX as u16
        || capsule.amount > i16::MAX as u16
    {
        return false;
    }
    SLOTS.with(|slots| {
        let Some(slot) = slots
            .iter_mut()
            .find(|s| s.owner == owner && s.id == id && !s.cancelled)
        else {
            return false;
        };
        slot.pending = Some(*capsule);
        true
    })
}

extern "C" fn contact(owner: u32, id: u32) -> i32 {
    SLOTS.with(|slots| {
        slots
            .iter()
            .find(|s| s.owner == owner && s.id == id && !s.cancelled)
            .and_then(|s| s.result)
            .map_or(-1, i32::from)
    })
}

fn stop(slot: &mut Slot) {
    slot.cancelled = true;
    slot.pending = None;
    slot.submitted = false;
    slot.shell.contact().disable();
}

pub(super) fn cancel(owner: u32, id: u32) {
    SLOTS.with(|slots| {
        if let Some(slot) = slots.iter_mut().find(|s| s.owner == owner && s.id == id) {
            stop(slot);
        }
    });
}

pub(super) fn retire(owner: u32) {
    SLOTS.with(|slots| {
        for slot in slots.iter_mut().filter(|s| s.owner == owner) {
            stop(slot);
        }
    });
}

/// Submit world capsules after GU's native expansion and before 16B15C resolves them.
///
/// # Safety
/// `manager` must be the live collision manager on the game thread.
pub unsafe fn prepare_sweeps(manager: u32) -> bool {
    let Some(scene) = (unsafe { singleton(0x1857830) }).filter(|scene| scene.addr() == manager)
    else {
        return false;
    };
    SLOTS.with(|slots| {
        let mut needs_override = false;
        slots.retain_mut(|slot| {
            slot.result = None;
            if slot.manager != manager || !owner_is_live(slot.owner, slot.spawn, slot.area) {
                stop(slot);
            }
            let hit = slot.shell.contact();
            if slot.cancelled {
                return unsafe { hit.is_enqueued(manager) };
            }
            let Some(capsule) = slot.pending.take() else {
                return true;
            };
            if scene.get::<u32>(Field::at(10288)) >= 64 || unsafe { hit.is_enqueued(manager) } {
                return true;
            }
            // GU's 1001 shell expansion writes current at the first endpoint.
            if !unsafe {
                hit.submit_world_capsule([capsule.current, capsule.previous], capsule.radius)
            } {
                return true;
            }
            slot.shell.object().set(Field::at(64), capsule.current);
            slot.shell.object().set(Field::at(4180), slot.area);
            hit.0.set(Field::at(7), slot.area);
            hit.0.set(Field::at(56), capsule.power);
            hit.0.set(Field::at(72), capsule.status_flags);
            hit.0.set(Field::at(80), capsule.amount);
            hit.set_window(0., capsule.duration);
            hit.0.set(Field::at(6), 255u8);
            hit.0.set(Field::at(5), 1u8);
            unsafe { hit.enqueue(manager) };
            slot.submitted = true;
            needs_override |= slot.monster_reaction != 255;
            true
        });
        needs_override
    })
}

/// Snapshot native results and disable the one-scan contacts before the next update.
///
/// # Safety
/// Run on the game thread immediately after the prepared manager's GU scan.
pub unsafe fn finish_sweeps(manager: u32) {
    SLOTS.with(|slots| {
        for slot in slots
            .iter_mut()
            .filter(|s| s.manager == manager && s.submitted)
        {
            let hit = slot.shell.contact();
            slot.result = Some(hit.0.get(Field::at(6)));
            hit.disable();
            slot.submitted = false;
        }
    });
}

/// Only the active world shell's monster receiver may override its HDS reaction.
pub fn sweep_monster_reaction(raw: u32) -> Option<u8> {
    SLOTS.with(|slots| {
        slots
            .iter()
            .find(|s| s.submitted && s.monster_reaction != 255 && s.shell.contact().as_raw() == raw)
            .map(|s| s.monster_reaction)
    })
}

pub(super) unsafe fn publish() {
    static API: SweepService = SweepService {
        spawn,
        sweep,
        contact,
    };
    unsafe { SERVICE.publish(&API) };
}
