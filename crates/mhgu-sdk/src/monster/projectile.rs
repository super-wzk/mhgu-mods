//! Native swept projectile contacts. Content owns flight, source clocks and effects.
use super::MonsterKind;

/// One projectile's contact state for the upcoming native damage scan.
/// The HDS row and HTS group must describe a GU shell attack (swept anchor 1001).
#[repr(C)]
#[derive(Clone, Copy)]
pub struct Sweep {
    pub id: u32,
    pub generation: u32,
    pub area: u32,
    pub hts: u32,
    pub group: u32,
    pub row: [u8; 56],
    pub previous: [f32; 3],
    pub current: [f32; 3],
    pub scale: f32,
    pub power: u16,
    pub amount: u16,
    pub flags: u32,
    pub delay: f32,
    pub duration: f32,
    pub targets: u32,
    /// Native reaction for a monster receiver, or 255 to retain the HDS reaction.
    /// The original reaction is retained for hunter receivers.
    pub monster_reaction: u32,
}

#[repr(C)]
#[derive(Clone, Copy)]
pub struct Provider {
    pub species: MonsterKind,
    pub before: extern "C" fn(u32),
    pub after: extern "C" fn(u32),
}

#[repr(C)]
pub struct Service {
    pub register: unsafe extern "C" fn(*const Provider) -> bool,
    pub submit: unsafe extern "C" fn(u32, *const Sweep, usize) -> bool,
    pub result: extern "C" fn(u32, u32, u32) -> i32,
    pub release: extern "C" fn(u32) -> bool,
}

const SERVICE: crate::service::Endpoint<Service> =
    crate::service::Endpoint::new(c"mhgu::MonsterProjectile", *b"MPJ1");

pub fn register(provider: &Provider) -> bool {
    unsafe { SERVICE.find_on_game_thread() }.is_some_and(|s| unsafe { (s.register)(provider) })
}

/// Submit the complete active batch for one living owner from its before callback.
/// All resource pointers must refer to live, loaded GU resources until release succeeds.
pub unsafe fn submit(owner: u32, sweeps: &[Sweep]) -> bool {
    unsafe { SERVICE.find_on_game_thread() }
        .is_some_and(|s| unsafe { (s.submit)(owner, sweeps.as_ptr(), sweeps.len()) })
}

/// Native contact byte for that exact projectile in the just-completed scan.
/// 255 means no contact. None means the projectile was not submitted.
pub fn result(owner: u32, id: u32, generation: u32) -> Option<u8> {
    let value = unsafe { SERVICE.find_on_game_thread() }.map(|s| (s.result)(owner, id, generation))?;
    u8::try_from(value).ok()
}

/// Disable all owner contacts and release storage once no longer linked to GU.
/// If false, retain the owner's resource references and retry at a later scan.
pub fn release(owner: u32) -> bool {
    unsafe { SERVICE.find_on_game_thread() }.is_some_and(|s| (s.release)(owner))
}

#[doc(hidden)]
pub unsafe fn publish(api: &'static Service) -> bool { unsafe { SERVICE.publish(api) } }
