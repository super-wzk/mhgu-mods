//! Register an independent quest species and its lifecycle.
use super::{MonsterKind, behavior, context::MonsterContext};
use core::{ffi::c_char, marker::PhantomData};
mod resources;
#[doc(hidden)]
pub use resources::ResourceKeys;
pub use resources::{CustomSpecies, Resource, ResourceSlot, SpeciesIcon};

/// Called after GU initializes each new individual, before it joins the scene.
pub type OnCreate = extern "C" fn(&mut MonsterContext<'_>);

pub struct Species {
    /// Stable species ID shared by quests, actors, and character records.
    pub id: MonsterKind,
    pub on_create: Option<OnCreate>,
}

/// Character hunting record for a registered species.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
#[repr(C)]
pub struct HuntingRecord {
    pub largest: u16,
    pub smallest: u16,
    pub slain: u16,
    pub captured: u16,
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
    pub is_native: extern "C" fn(MonsterKind) -> bool,
    pub is_registered: extern "C" fn(MonsterKind) -> bool,
    pub hunting_record: unsafe extern "C" fn(MonsterKind, *mut HuntingRecord) -> bool,
}

const SERVICE: crate::service::Endpoint<Service> =
    crate::service::Endpoint::new(c"mhgu::Species", *b"SPC6");

#[derive(Debug, PartialEq, Eq)]
pub enum Error {
    ServiceUnavailable,
    InvalidDefinition,
    Occupied,
}

/// Defer initialization until the runtime has installed its monster and species services.
pub fn when_ready(init: extern "C" fn()) {
    behavior::when_ready(init);
}

/// Game-thread handle to `mhgu-sdk-runtime`'s species service.
#[derive(Clone, Copy)]
pub struct SpeciesManager(&'static Service, PhantomData<*const ()>);

impl SpeciesManager {
    /// Acquire the species manager on GU's game thread.
    pub fn current() -> Option<Self> {
        unsafe { SERVICE.find_on_game_thread() }.map(|api| Self(api, PhantomData))
    }

    /// Return whether `kind` belongs to GU's native species table.
    pub fn is_native(&self, kind: MonsterKind) -> bool {
        (self.0.is_native)(kind)
    }

    /// Return whether `kind` has been registered via `SpeciesManager`.
    pub fn is_registered(&self, kind: MonsterKind) -> bool {
        (self.0.is_registered)(kind)
    }

    /// Return whether `kind` is an unoccupied custom species ID (`1..=255`).
    pub fn is_available(&self, kind: MonsterKind) -> bool {
        (1..=255).contains(&kind.get()) && !self.is_native(kind) && !self.is_registered(kind)
    }

    /// Read the active character's hunting record for a registered species.
    pub fn hunting_record(&self, kind: MonsterKind) -> Option<HuntingRecord> {
        let mut record = HuntingRecord::default();
        unsafe { (self.0.hunting_record)(kind, &mut record) }.then_some(record)
    }

    /// Create independently numbered actors using the given GU species' engine tables.
    /// Re-registering the same definition is idempotent.
    pub fn register_from_native(
        &self,
        species: Species,
        template: MonsterKind,
    ) -> Result<(), Error> {
        status(unsafe { (self.0.register_from_native)(species.id, template, species.on_create) })
    }

    /// Register a data-driven species using GU's common large-enemy actor and its own ARC resources.
    pub fn register(&self, species: Species, data: &CustomSpecies) -> Result<(), Error> {
        let keys = ResourceKeys::compile(data.resources).ok_or(Error::InvalidDefinition)?;
        let (tile, texture) = match data.icon {
            SpeciesIcon::Atlas(tile) => (tile, core::ptr::null()),
            SpeciesIcon::Texture { code, path } => (
                u32::from(code.checked_sub(1).ok_or(Error::InvalidDefinition)?),
                path.as_ptr(),
            ),
        };
        status(unsafe {
            (self.0.register_custom)(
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
    unsafe { SERVICE.publish(api) }
}
