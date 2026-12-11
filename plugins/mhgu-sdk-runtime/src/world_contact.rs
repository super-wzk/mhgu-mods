use core::sync::atomic::{AtomicBool, Ordering};
use mhgu_sdk::{combat::collision::Contact, monster::world};

#[forge::hook(offset = 0x1696fc)]
unsafe fn expand(hit: u32) -> u32 {
    if let Some(count) = unsafe { world::expand(hit) } {
        return count;
    }
    if let Some(contact) = unsafe { Contact::from_raw(hit) } {
        let shapes =
            unsafe { crate::weapon::style::expand_world_contact(contact.owner_address(), hit) };
        if shapes != 0 {
            return shapes;
        }
    }
    original!(hit)
}

static MONSTER_RECEIVE_INSTALLED: AtomicBool = AtomicBool::new(false);

pub(super) unsafe fn prepare_sweeps(manager: u32) {
    if unsafe { world::prepare_sweeps(manager) }
        && !MONSTER_RECEIVE_INSTALLED.swap(true, Ordering::AcqRel)
    {
        forge::install_hook!(forge::mem::text_addr(), monster_receive);
    }
}

#[forge::hook(offset = 0x172bf0)]
unsafe fn monster_receive(
    manager: u32,
    attack: u32,
    target: u32,
    point: u32,
    from: u32,
    to: u32,
    part: u32,
) -> u32 {
    if target == 0 {
        return original!(manager, attack, target, point, from, to, part);
    }
    let Some(reaction) = world::sweep_monster_reaction(attack) else {
        return original!(manager, attack, target, point, from, to, part);
    };
    let field = (attack + 58) as *mut u8;
    let original_reaction = unsafe { field.replace(reaction) };
    let result = original!(manager, attack, target, point, from, to, part);
    unsafe { field.write(original_reaction) };
    result
}

pub(super) fn install(base: u32) {
    unsafe { world::publish() };
    forge::install_hook!(base, expand);
}
