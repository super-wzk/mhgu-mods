use super::{CHARACTER, CharacterData, Save, VERSION, fs};
use alloc::{ffi::CString, format};
use core::ffi::CStr;
use forge::{fs::savedata, log::prelude::error};
use mhgu_sdk::sync::Shared;

// Includes three usage counters per registered u16 weapon type.
const LIMIT: usize = 2 * 1024 * 1024;

struct Mount;
impl Mount {
    fn open() -> fs::Result<Self> {
        if savedata::mount() {
            Ok(Self)
        } else {
            Err("mount savedata failed".into())
        }
    }
}
impl Drop for Mount {
    fn drop(&mut self) {
        savedata::unmount()
    }
}

fn path(slot: u8, suffix: &str) -> CString {
    CString::new(format!(
        "{}:/mhgu-sdk-{slot}{suffix}",
        savedata::mount_point()
    ))
    .unwrap()
}

// Prefer the last complete main file if a replacement was interrupted. Older
// versions left only a verified .tmp between deleting and renaming the main.
fn recover(slot: u8, main: &CStr, temp: &CStr, backup: &CStr) -> fs::Result<bool> {
    if fs::exists(main)? {
        return Ok(true);
    }
    if fs::exists(backup)? {
        fs::rename(backup, main)?;
        return Ok(true);
    }
    if let Some(bytes) = fs::read(temp, LIMIT)? {
        if Save::decode(&bytes, slot).is_some() {
            fs::rename(temp, main)?;
            return Ok(true);
        }
        fs::remove(temp)?;
    }
    Ok(false)
}

fn empty(slot: u8) -> Save {
    Save {
        version: VERSION,
        slot,
        data: CharacterData::default(),
    }
}

fn load(slot: u8) -> fs::Result<Save> {
    let _mount = Mount::open()?;
    let main = path(slot, ".json");
    let temp = path(slot, ".tmp");
    let backup = path(slot, ".bak");
    if recover(slot, &main, &temp, &backup)? {
        let bytes = fs::read(&main, LIMIT)?.ok_or_else(|| format!("missing {main:?}"))?;
        let save = Save::decode(&bytes, slot).ok_or_else(|| format!("invalid {main:?}"))?;
        let _ = fs::remove(&temp);
        let _ = fs::remove(&backup);
        return Ok(save);
    }

    Ok(empty(slot))
}

// The title screen reads all three slots before it selects a character.
pub(crate) fn preview_weapon(slot: u8) -> Option<(super::OwnedWeapon, [u16; 3])> {
    if slot >= 3 {
        return None;
    }
    let _mount = Mount::open().ok()?;
    let mut bytes = None;
    for suffix in [".json", ".bak", ".tmp"] {
        bytes = fs::read(&path(slot, suffix), LIMIT).ok()?;
        if bytes.is_some() {
            break;
        }
    }
    let bytes = bytes?;
    let inventory = Save::decode(&bytes, slot)?.data.inventory;
    let id = inventory.equipped?;
    Some((
        *inventory.instances.get(&id)?,
        inventory.decorations.get(&id).copied().unwrap_or_default(),
    ))
}

struct Session {
    saved: Save,
    retry: bool,
}

static SESSION: Shared<Option<Session>> = Shared::new(None);
static PENDING: Shared<Option<(u8, Option<Save>)>> = Shared::new(None);

pub(crate) fn character_loaded() -> bool {
    SESSION.with(|session| session.is_some())
}

fn use_character(slot: u8, result: fs::Result<Save>, retry: bool) {
    let save = result
        .inspect_err(|reason| {
            error!("mhgu-sdk: character data unavailable slot={slot}: {reason}");
        })
        .ok();
    PENDING.with(|pending| *pending = None);
    CHARACTER.with(|current| *current = save.as_ref().map(|s| s.data.clone()).unwrap_or_default());
    SESSION.with(|session| *session = save.map(|saved| Session { saved, retry }));
}

fn persist(file: &Save) -> fs::Result<()> {
    let bytes = serde_json::to_vec(file).map_err(|e| format!("encode: {e}"))?;
    if bytes.len() > LIMIT {
        return Err(format!("encode bytes={} limit={LIMIT}", bytes.len()));
    }
    let _mount = Mount::open()?;
    let main = path(file.slot, ".json");
    let temp = path(file.slot, ".tmp");
    let backup = path(file.slot, ".bak");
    let had_main = recover(file.slot, &main, &temp, &backup)?;
    fs::stage(&temp, &bytes)?;
    if fs::read(&temp, LIMIT)?.as_deref() != Some(&bytes) {
        return Err(format!("verify {temp:?} expected={} bytes", bytes.len()));
    }
    if had_main {
        fs::remove(&backup)?;
        fs::rename(&main, &backup)?;
    }
    if let Err(reason) = fs::rename(&temp, &main) {
        if had_main {
            fs::rename(&backup, &main)
                .map_err(|rollback| format!("{reason}; restore: {rollback}"))?;
        }
        return Err(reason);
    }
    if let Err(reason) = fs::commit(&CString::new(savedata::mount_point()).unwrap()) {
        // Forge may commit during unmount. Put the old name back first.
        if had_main {
            fs::rename(&main, &temp)
                .and_then(|()| fs::rename(&backup, &main))
                .map_err(|rollback| format!("{reason}; restore: {rollback}"))?;
        }
        return Err(reason);
    }
    if had_main {
        let _ = fs::remove(&backup);
    }
    Ok(())
}

fn create(slot: u8) {
    let file = empty(slot);
    let result = persist(&file);
    if let Err(reason) = &result {
        error!("mhgu-sdk: failed to save new character data slot={slot}: {reason}");
    }
    use_character(slot, Ok(file), result.is_err());
}

fn begin(slot: u8) {
    let file = SESSION.with(|session| {
        let previous = session.as_ref().filter(|s| s.saved.slot == slot)?;
        CHARACTER.with(|current| {
            (previous.retry || current != &previous.saved.data).then(|| Save {
                version: VERSION,
                slot,
                data: current.clone(),
            })
        })
    });
    PENDING.with(|pending| *pending = Some((slot, file)));
}

fn finish(success: bool) {
    let Some((slot, file)) = PENDING.with(Option::take) else {
        return;
    };
    if !success {
        return;
    }
    if let Some(file) = file {
        match persist(&file) {
            Ok(()) => SESSION.with(|session| {
                *session = Some(Session {
                    saved: file,
                    retry: false,
                })
            }),
            Err(reason) => {
                SESSION.with(|session| {
                    if let Some(session) = session {
                        session.retry = true;
                    }
                });
                error!("mhgu-sdk: failed to save character data slot={slot}: {reason}");
            }
        }
    } else if !character_loaded() {
        use_character(slot, load(slot), false);
    }
}

unsafe fn read<T: Copy>(p: u32, offset: u32) -> T {
    unsafe { ((p + offset) as *const T).read_unaligned() }
}

// The ordinary GU load path selects one character. Inner serializers also run for previews.
#[forge::hook(offset = 0x3e21b8)]
unsafe fn select_character(manager: u32) -> u32 {
    let before = unsafe { read::<u32>(manager, 60) };
    let out = original!(manager);
    let slot = unsafe { read::<u32>(manager, 64) };
    if before == 14 && unsafe { read::<u32>(manager, 60) } == 17 && slot < 3 {
        use_character(slot as u8, load(slot as u8), false);
    }
    out
}

// 3DFAFC chooses the slot for a newly created hunter. State 6 -> 9
// with +108 set is reached after the game's new-character write succeeds.
#[forge::hook(offset = 0x3dfafc)]
unsafe fn create_character(manager: u32) -> u32 {
    let before = unsafe { read::<u32>(manager, 60) };
    let out = original!(manager);
    if before == 6
        && unsafe { read::<u32>(manager, 60) } == 9
        && unsafe { read::<u8>(manager, 108) } == 1
    {
        let slot = unsafe { read::<u32>(manager, 64) };
        if slot < 3 {
            create(slot as u8);
        }
    }
    out
}

unsafe fn track_save(
    manager: u32,
    writing: u32,
    done: u32,
    fail: u32,
    started: impl Fn(u32) -> bool,
    original: impl FnOnce() -> u32,
) -> u32 {
    let before = unsafe { read::<u32>(manager, 60) };
    let out = original();
    let after = unsafe { read::<u32>(manager, 60) };
    if started(before) && after == writing {
        // Both submissions have a serialized system buffer here. The
        // ordinary serializer stamps its slot at +7 before launching I/O.
        let buffer = unsafe { read::<u32>(manager, 40) };
        let slot = if buffer != 0 {
            unsafe { read::<u8>(buffer, 7) }
        } else {
            255
        };
        if slot < 3 {
            begin(slot);
        }
    } else if before == writing && after == done {
        finish(unsafe { read::<u8>(manager, 108) != 0 || read::<u8>(manager, 112) != 0 });
    } else if before == writing && after == fail {
        finish(false);
    }
    out
}

#[forge::hook(offset = 0x3e1308)]
unsafe fn save_progress(manager: u32) -> u32 {
    unsafe {
        track_save(
            manager,
            21,
            24,
            22,
            |before| matches!(before, 18 | 20),
            || original!(manager),
        )
    }
}

// Mode 3 (e.g. quest/continue pre-serialized save) runs 18 -> 19 -> 21 -> 24.
#[forge::hook(offset = 0x3e1be4)]
unsafe fn save_preserialized(manager: u32) -> u32 {
    unsafe { track_save(manager, 21, 24, 22, |before| before == 19, || original!(manager)) }
}

// Mode 8 save runs 34 -> 35 -> 36 -> 37 -> 40.
#[forge::hook(offset = 0x3e3cc4)]
unsafe fn save_mode8(manager: u32) -> u32 {
    unsafe { track_save(manager, 37, 40, 38, |before| before == 36, || original!(manager)) }
}

// Modes 10/11 save run 59 -> 60 -> 61 -> 62 -> 65.
#[forge::hook(offset = 0x3e53b8)]
unsafe fn save_mode11(manager: u32) -> u32 {
    unsafe { track_save(manager, 62, 65, 63, |before| before == 61, || original!(manager)) }
}

pub(crate) fn install(base: u32) {
    forge::install_hook!(base, select_character);
    forge::install_hook!(base, create_character);
    forge::install_hook!(base, save_progress);
    forge::install_hook!(base, save_preserialized);
    forge::install_hook!(base, save_mode8);
    forge::install_hook!(base, save_mode11);
}
