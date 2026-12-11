#![no_std]

use core::ffi::CStr;
use mhgu_sdk::stage::{self, LANGUAGE_SLOTS, MapId, StageManager};

struct Map {
    id: MapId,
    areas: u8,
    names: [Option<&'static CStr>; LANGUAGE_SLOTS],
}

const MAPS: &[Map] = &[Map {
    id: MapId(70),
    areas: 2,
    names: [
        Some(c"古跡"),
        Some(c"Historical Site"),
        Some(c"Site historique"),
        Some(c"Sitio histórico"),
        Some(c"Historische Stätte"),
        Some(c"Sito storico"),
        Some(c"고적"),
        Some(c"古跡"),
        Some(c"古迹"),
    ],
}];

extern "C" fn register() {
    let Some(stage) = StageManager::current() else {
        return;
    };
    for map in MAPS {
        if let Err(error) = stage.register(map.id, map.areas, map.names) {
            forge::log::prelude::error!("frontier-maps register m{:02}: {error:?}", map.id.get());
        }
    }
}

#[allow(clippy::not_unsafe_ptr_arg_deref)]
#[forge::entry]
fn start() {
    stage::when_ready(register);
}
