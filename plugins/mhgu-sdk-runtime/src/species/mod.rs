//! Additional quest IDs. GU still allocates and initializes the native actor.
use crate::save::CHARACTER;
use alloc::collections::BTreeMap;
use mhgu_sdk::{
    monster::{MonsterKind, species},
    sync::Shared,
};
mod custom;
mod hunt;
mod icon;
mod spawn;
mod templates;

struct Definition {
    layout: u32,
    actor: spawn::SpeciesActor,
    custom: Option<custom::Data>,
    // GU's per-quest row at +272: largest, smallest, slain, captured.
    encounter: [u16; 4],
    credited: bool,
}
static DEFINITIONS: Shared<BTreeMap<MonsterKind, Definition>> = Shared::new(BTreeMap::new());

fn retail(id: u32) -> Option<u32> {
    let address = forge::mem::text_addr() + 0x1597ea4;
    let entries = unsafe { &*(address as *const [[u32; 2]; 137]) };
    entries
        .iter()
        .find(|entry| entry[0] == id)
        .map(|entry| entry[1])
}

pub(crate) fn install_resource_hook() {
    custom::install_resource_hook();
}

pub(crate) fn registered(id: MonsterKind) -> bool {
    DEFINITIONS.with(|defs| defs.contains_key(&id))
}

unsafe extern "C" fn register_from_native(
    id: MonsterKind,
    template: MonsterKind,
    on_create: Option<species::OnCreate>,
) -> i32 {
    if !mhgu_sdk::service::on_game_thread() || template.get() >= 0x1000 {
        return 2;
    }
    let Some(layout) = retail(template.get().into()) else {
        return 2;
    };
    register(id, Source::Native(layout), on_create)
}

enum Source {
    Native(u32),
    Custom(custom::Data),
}

fn register(id: MonsterKind, source: Source, on_create: Option<species::OnCreate>) -> i32 {
    if !(1..=255).contains(&id.get()) {
        return 2;
    }
    if retail(id.get().into()).is_some() {
        return 1;
    }
    let mut first_species = false;
    let mut first_callback = false;
    let mut first_custom = false;
    let mut first_texture = false;
    let result = DEFINITIONS.with(|defs| {
        if let Some(existing) = defs.get(&id) {
            let same = match &source {
                Source::Native(row) => existing.custom.is_none() && existing.layout == *row,
                Source::Custom(data) => existing.custom.as_ref() == Some(data),
            };
            return i32::from(
                !same
                    || existing.actor.on_create.map(|f| f as usize)
                        != on_create.map(|f| f as usize),
            );
        }
        let (layout, custom) = match source {
            Source::Native(row) => (row, None),
            Source::Custom(data) => {
                if data.texture.is_some() {
                    let mut textures = defs.values()
                        .filter_map(|d| d.custom.as_ref())
                        .filter(|d| d.texture.is_some())
                        .peekable();
                    first_texture = textures.peek().is_none();
                    if textures.any(|d| d.icon == data.icon) {
                        return 1;
                    }
                }
                let count = defs.values().filter(|d| d.custom.is_some()).count();
                let Some(row) = custom::next_row(count) else {
                    return 2;
                };
                first_custom = count == 0;
                (row, Some(data))
            }
        };
        let actor = match spawn::SpeciesActor::register(id, layout, on_create) {
            Ok(actor) => actor,
            Err(code) => {
                first_custom = false;
                return code;
            }
        };
        if let Some(data) = &custom {
            custom::publish_row(layout, &data.keys);
        }
        first_species = defs.is_empty();
        first_callback = on_create.is_some() && !defs.values().any(|d| d.actor.on_create.is_some());
        defs.insert(
            id,
            Definition {
                layout,
                actor,
                custom,
                encounter: [0; 4],
                credited: false,
            },
        );
        0
    });
    if result == 0 && first_texture {
        icon::install();
    }
    if first_custom {
        custom::install();
    }
    if first_callback {
        spawn::install_init();
    }
    if first_species {
        spawn::install_factory();
        let base = forge::mem::text_addr();
        forge::install_hook!(base, index);
        hunt::install(base);
    }
    result
}

// The second instruction of 50B64 is PC-relative. Read GU's immutable table
// directly instead of running a relocated copy of its prologue.
#[forge::hook(offset = 0x50b64)]
unsafe fn index(raw: u32) -> u32 {
    retail(raw)
        .or_else(|| {
            let id = MonsterKind(u16::try_from(raw).ok()?);
            DEFINITIONS.with(|defs| defs.get(&id).map(|d| d.layout))
        })
        .unwrap_or(u32::MAX)
}

extern "C" fn is_native_species(id: MonsterKind) -> bool {
    mhgu_sdk::service::on_game_thread() && retail(id.get().into()).is_some()
}

extern "C" fn is_registered_species(id: MonsterKind) -> bool {
    mhgu_sdk::service::on_game_thread() && registered(id)
}

unsafe extern "C" fn query_hunting_record(
    id: MonsterKind,
    out: *mut species::HuntingRecord,
) -> bool {
    if !mhgu_sdk::service::on_game_thread() || out.is_null() {
        return false;
    }
    let Some([largest, smallest, slain, captured]) = player_record(id.get().into()) else {
        return false;
    };
    unsafe {
        out.write(species::HuntingRecord {
            largest,
            smallest,
            slain,
            captured,
        });
    }
    true
}

pub(crate) fn install() {
    static SERVICE: species::Service = species::Service {
        register_from_native,
        register_custom: custom::register,
        is_native: is_native_species,
        is_registered: is_registered_species,
        hunting_record: query_hunting_record,
    };
    unsafe {
        species::publish(&SERVICE);
    }
}

fn player_record(raw: u32) -> Option<[u16; 4]> {
    let kind = MonsterKind(u16::try_from(raw).ok()?);
    registered(kind).then(|| {
        CHARACTER.with(|save| {
            save.species_records
                .get(&kind.get())
                .copied()
                .unwrap_or_default()
        })
    })
}
