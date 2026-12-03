//! Register an independent quest species and its lifecycle.
use super::{MonsterKind, context::MonsterContext};
use core::ffi::{CStr, c_char};
mod resources;
#[doc(hidden)]
pub use resources::ResourceKeys;
pub use resources::{CustomSpecies, QuestIcon, Resource, ResourceSlot};

/// Called after GU initializes each new individual, before it joins the scene.
pub type OnCreate = extern "C" fn(&mut MonsterContext<'_>);

pub struct Species {
    /// Stable species ID shared by quests, actors, and character records.
    pub id: MonsterKind,
    pub on_create: Option<OnCreate>,
}

#[repr(C)]
#[doc(hidden)]
pub struct Service {
    pub register_from_native:
        unsafe extern "C" fn(MonsterKind, MonsterKind, Option<OnCreate>) -> i32,
    pub register_custom: unsafe extern "C" fn(
        MonsterKind,
        Option<OnCreate>,
        *const ResourceKeys,
        *const c_char,
        u32,
        u16,
        *const c_char,
        bool,
    ) -> i32,
}

const SERVICE: &CStr = c"mhgu::Species";
const TAG: u32 = u32::from_le_bytes(*b"SPC6");

#[derive(Debug, PartialEq, Eq)]
pub enum Error {
    ServiceUnavailable,
    InvalidDefinition,
    Occupied,
}

/// Create independently numbered actors using the given GU species' engine tables.
/// Call in behavior::when_ready. Re-registering the same definition is idempotent.
pub fn register_from_native(species: Species, template: MonsterKind) -> Result<(), Error> {
    let api = unsafe { crate::service::find_on_game_thread::<Service>(SERVICE, TAG) }
        .ok_or(Error::ServiceUnavailable)?;
    status(unsafe { (api.register_from_native)(species.id, template, species.on_create) })
}

/// Register a data-driven species using GU's common large-enemy actor and its own ARC resources.
pub fn register_custom(species: Species, data: &CustomSpecies) -> Result<(), Error> {
    let keys = ResourceKeys::compile(data.resources).ok_or(Error::InvalidDefinition)?;
    let (tile, texture) = match data.icon {
        QuestIcon::Atlas(tile) => (tile, core::ptr::null()),
        QuestIcon::Texture { code, path } => (
            u32::from(code.checked_sub(1).ok_or(Error::InvalidDefinition)?),
            path.as_ptr(),
        ),
    };
    let api = unsafe { crate::service::find_on_game_thread::<Service>(SERVICE, TAG) }
        .ok_or(Error::ServiceUnavailable)?;
    status(unsafe {
        (api.register_custom)(
            species.id,
            species.on_create,
            &keys,
            data.name.as_ptr(),
            tile,
            data.hunter_rank_points,
            texture,
            data.alerts_hunters,
        )
    })
}

fn status(value: i32) -> Result<(), Error> {
    match value {
        0 => Ok(()),
        1 => Err(Error::Occupied),
        _ => Err(Error::InvalidDefinition),
    }
}

/// # Safety
/// Call once during provider initialization with a process-lifetime service.
#[doc(hidden)]
pub unsafe fn publish(api: &'static Service) -> bool {
    unsafe { crate::service::publish(SERVICE, TAG, api) }
}
