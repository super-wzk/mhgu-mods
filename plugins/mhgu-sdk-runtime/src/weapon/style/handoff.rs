use super::{hunter, local_hunter, multiplayer::packet_action};
use alloc::vec::Vec;
use core::{ptr, sync::atomic::{AtomicBool, Ordering}};
use mhgu_sdk::{
    sync::Shared,
    weapon::style::{action, handoff::{self, Handler, Service}, remote::{PLAYER_COUNT, Roster}},
};

#[derive(Clone, Copy)]
pub(super) struct Claim {
    pub handler: &'static Handler,
    actor: u32,
    pub active: bool,
    pub previous_action: (u16, u16),
}

static HANDLERS: Shared<Vec<&'static Handler>> = Shared::new(Vec::new());
static REGISTERED: AtomicBool = AtomicBool::new(false);
static LOCAL: Shared<Option<Claim>> = Shared::new(None);
static PEERS: Shared<[Option<Claim>; PLAYER_COUNT]> = Shared::new([None; PLAYER_COUNT]);

unsafe extern "C" fn register(handler: &'static Handler) -> bool {
    HANDLERS.with(|handlers| {
        if handler.group != action::GROUP
            || handler.slot <= action::FIRST + u8::MAX as u16
            || handler.packet_group < 0x8000
            || handlers.iter().any(|old| {
                (old.group, old.slot) == (handler.group, handler.slot)
                    || old.packet_group == handler.packet_group
            })
        {
            return false;
        }
        handlers.push(handler);
        REGISTERED.store(true, Ordering::Release);
        true
    })
}

unsafe extern "C" fn begin(handler: &'static Handler, actor: u32) -> bool {
    if actor == 0 || actor != unsafe { local_hunter() } || !unsafe { hunter::is_quest(actor) }
        || !HANDLERS.with(|handlers| handlers.iter().any(|&old| ptr::eq(old, handler)))
    {
        return false;
    }
    LOCAL.with(|owner| {
        if owner.is_some() {
            return false;
        }
        *owner = Some(Claim {
            handler,
            actor,
            active: false,
            previous_action: unsafe { action::current(actor) },
        });
        true
    })
}

unsafe extern "C" fn commit(handler: &'static Handler, actor: u32) -> bool {
    if unsafe { action::current(actor) } != (handler.group, handler.slot) {
        return false;
    }
    let accept = |owner: &mut Option<Claim>| {
        let Some(claim) = owner.as_mut().filter(|c| c.actor == actor && ptr::eq(c.handler, handler))
        else {
            return false;
        };
        claim.active = true;
        true
    };
    if LOCAL.with(accept) {
        unsafe { super::suspend_controller(actor) };
        return true;
    }
    let Some(index) = unsafe { Roster::current() }.and_then(|roster| roster.peer_index(actor)) else {
        return false;
    };
    PEERS.with(|peers| accept(&mut peers[index]))
}

unsafe extern "C" fn release(handler: &'static Handler, actor: u32) {
    LOCAL.with(|owner| {
        if owner.is_some_and(|c| c.actor == actor && ptr::eq(c.handler, handler)) {
            *owner = None;
        }
    });
}

fn peer_claim(actor: u32, index: usize) -> Option<Claim> {
    PEERS.with(|peers| {
        let owner = &mut peers[index];
        if owner.is_some_and(|c| c.actor != actor) {
            *owner = None;
        }
        *owner
    })
}

pub(super) fn local_claim(actor: u32) -> Option<Claim> {
    if !REGISTERED.load(Ordering::Acquire) {
        return None;
    }
    LOCAL.with(|owner| owner.filter(|c| c.actor == actor))
}

pub(super) unsafe fn claim(actor: u32) -> Option<Claim> {
    if !REGISTERED.load(Ordering::Acquire) {
        return None;
    }
    local_claim(actor).or_else(|| {
        let index = unsafe { Roster::current() }?.peer_index(actor)?;
        peer_claim(actor, index)
    })
}

pub(crate) unsafe fn shared_call(
    actor: u32, site: u32, original: u32, args: [u32; 4],
) -> Option<u32> {
    let claim = unsafe { claim(actor) }.filter(|claim| claim.active)?;
    let result = unsafe {
        (claim.handler.shared_call)(site, original, args[0], args[1], args[2], args[3])
    };
    (result >> 32 != 0).then_some(result as u32)
}

pub(super) unsafe fn poll(actor: u32) {
    if !REGISTERED.load(Ordering::Acquire)
        || actor == 0
        || actor != unsafe { local_hunter() }
        || !unsafe { hunter::is_quest(actor) }
        || local_claim(actor).is_some()
    {
        return;
    }
    let count = HANDLERS.with(|handlers| handlers.len());
    for index in 0..count {
        let handler = HANDLERS.with(|handlers| handlers[index]);
        unsafe { (handler.poll)(actor) };
        if local_claim(actor).is_some() {
            break;
        }
    }
}

pub(super) fn reserved(group: u16, slot: u16) -> bool {
    REGISTERED.load(Ordering::Acquire)
        && group == action::GROUP && slot > action::FIRST + u8::MAX as u16
        && HANDLERS.with(|handlers| handlers.iter().any(|h| (h.group, h.slot) == (group, slot)))
}

pub(super) unsafe fn unpack(
    packet: u32,
    actor: u32,
    original: u32,
) -> Option<u32> {
    if packet == 0 || !REGISTERED.load(Ordering::Acquire) {
        return None;
    }
    let index = unsafe { Roster::current() }?.peer_index(actor)?;
    let (group, slot) = unsafe { packet_action(packet) };
    let old = peer_claim(actor, index);
    let handler = HANDLERS.with(|handlers| handlers.iter().copied().find(|h| h.packet_group == group));
    if let Some(handler) = handler
        && !unsafe { (handler.owns_packet)(actor, group, slot) }
    {
        return Some(0);
    }
    if let Some(old) = old.filter(|old| handler.is_none_or(|h| !ptr::eq(h, old.handler))) {
        PEERS.with(|peers| peers[index] = None);
        unsafe { (old.handler.peer_departure)(actor) };
    }
    let handler = handler?;
    if !old.is_some_and(|claim| ptr::eq(handler, claim.handler)) {
        PEERS.with(|peers| {
            peers[index] = Some(Claim {
                handler,
                actor,
                active: false,
                previous_action: unsafe { action::current(actor) },
            })
        });
    }
    let result = unsafe { (handler.unpack)(packet, actor, original) };
    PEERS.with(|peers| {
        if peers[index].is_some_and(|claim| !claim.active) {
            peers[index] = None;
        }
    });
    Some(result)
}

pub(super) unsafe fn retire(actor: u32) {
    let local = LOCAL.with(|owner| {
        owner.filter(|claim| claim.actor == actor).and_then(|_| owner.take())
    });
    let peer = PEERS.with(|peers| {
        peers.iter_mut().find(|owner| owner.is_some_and(|claim| claim.actor == actor))?.take()
    });
    if let Some(claim) = local.or(peer) {
        unsafe { (claim.handler.destroy)(actor) };
    }
}

#[forge::hook(offset = 0x2b2928)]
unsafe fn destroy_hunter(actor: u32) -> u32 {
    unsafe { retire(actor) };
    original!(actor)
}

pub(super) fn install(base: u32) {
    static API: Service = Service { register, begin, commit, release };
    if unsafe { handoff::publish(&API) } {
        forge::install_hook!(base, destroy_hunter);
    }
}
