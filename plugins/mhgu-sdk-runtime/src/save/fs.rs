//! GU 1.4 nn::fs imports. FileHandle is one ARM word. File offsets are aligned i64s.
use alloc::{format, string::String, vec, vec::Vec};
use core::ffi::{CStr, c_char};

pub(super) type Result<T> = core::result::Result<T, String>;
const PATH_NOT_FOUND: u32 = 0x202;
const RESULT_MASK: u32 = 0x3fffff;

macro_rules! import {
    ($offset:expr, $signature:ty) => {
        core::mem::transmute::<usize, $signature>(forge::mem::text_addr() as usize + $offset)
    };
}

fn check(code: u32, operation: &str, path: &CStr) -> Result<()> {
    if code == 0 {
        Ok(())
    } else {
        Err(format!("{operation} {path:?} rc={code:#010x}"))
    }
}

struct File(u32);

impl File {
    fn open(path: &CStr, mode: i32) -> Result<Option<Self>> {
        let mut handle = 0;
        let code = unsafe {
            import!(
                0x13f04b4,
                extern "C" fn(&mut u32, *const c_char, i32) -> u32
            )(&mut handle, path.as_ptr(), mode)
        };
        if code & RESULT_MASK == PATH_NOT_FOUND {
            return Ok(None);
        }
        check(code, "open", path)?;
        Ok(Some(Self(handle)))
    }
}

impl Drop for File {
    fn drop(&mut self) {
        unsafe { import!(0x13f046c, extern "C" fn(u32))(self.0) };
    }
}

pub(crate) fn read(path: &CStr, limit: usize) -> Result<Option<Vec<u8>>> {
    let Some(file) = File::open(path, 1)? else {
        return Ok(None);
    };
    let mut size = 0i64;
    let code =
        unsafe { import!(0x13f043c, extern "C" fn(&mut i64, u32) -> u32)(&mut size, file.0) };
    check(code, "size", path)?;
    if !(0..=limit as i64).contains(&size) {
        return Err(format!("size {path:?} bytes={size} limit={limit}"));
    }
    let mut bytes = vec![0; size as usize];
    let mut count = 0;
    let code = unsafe {
        import!(
            0x13f0448,
            extern "C" fn(&mut usize, u32, i64, *mut u8, usize) -> u32
        )(&mut count, file.0, 0, bytes.as_mut_ptr(), bytes.len())
    };
    check(code, "read", path)?;
    if count != bytes.len() {
        return Err(format!("read {path:?} bytes={count} expected={size}"));
    }
    Ok(Some(bytes))
}

pub(super) fn remove(path: &CStr) -> Result<()> {
    let code = unsafe { import!(0x13f0424, extern "C" fn(*const c_char) -> u32)(path.as_ptr()) };
    if code & RESULT_MASK == PATH_NOT_FOUND {
        return Ok(());
    }
    check(code, "delete", path)
}

pub(super) fn write_in_place(path: &CStr, bytes: &[u8]) -> Result<()> {
    let file = match File::open(path, 2)? {
        Some(file) => {
            let code = unsafe {
                import!(0x13f04c0, extern "C" fn(u32, i64) -> u32)(file.0, bytes.len() as i64)
            };
            check(code, "set_size", path)?;
            file
        }
        None => {
            let code = unsafe {
                import!(0x13f04a8, extern "C" fn(*const c_char, i64) -> u32)(
                    path.as_ptr(),
                    bytes.len() as i64,
                )
            };
            check(code, "create", path)?;
            File::open(path, 2)?.ok_or_else(|| format!("open created {path:?} missing"))?
        }
    };
    // nn::fs::WriteOption::Flush. The result includes flushing the written bytes.
    let code = unsafe {
        import!(
            0x13f0454,
            extern "C" fn(u32, i64, *const u8, usize, &u32) -> u32
        )(file.0, 0, bytes.as_ptr(), bytes.len(), &1)
    };
    check(code, "write+flush", path)
}

pub(super) fn rename(from: &CStr, to: &CStr) -> Result<()> {
    let code = unsafe {
        import!(
            0x13f0430,
            extern "C" fn(*const c_char, *const c_char) -> u32
        )(from.as_ptr(), to.as_ptr())
    };
    check(code, "rename", from)
}

pub(crate) fn commit(mount: &CStr) -> Result<()> {
    let code = unsafe { import!(0x13f0db4, extern "C" fn(*const c_char) -> u32)(mount.as_ptr()) };
    if code != 0 && (code & 0x1ff) == 2 {
        let desc = (code >> 9) & 0x1fff;
        // Horizon OS FS ResultMountNameNotFound (6001) or ResultUnsupportedOperation (6300..=6399):
        // redirected/plain mounts do not require CommitSaveData.
        if desc == 6001 || (6300..=6399).contains(&desc) {
            return Ok(());
        }
    }
    check(code, "commit", mount)
}

pub(crate) fn romfs_mount() -> &'static str {
    let mount = forge::fs::romfs::mount_point();
    if mount.is_empty() { "app" } else { mount }
}

const MAX_DIR_ENTRIES: usize = 4096;

#[derive(Clone)]
#[repr(C, align(8))]
struct RawDirEntry {
    name: [u8; 769],
    _pad0: [u8; 3],
    entry_type: u8,
    _pad1: [u8; 3],
    file_size: i64,
}

const _: () = assert!(core::mem::size_of::<RawDirEntry>() == 784);

impl Default for RawDirEntry {
    fn default() -> Self {
        Self {
            name: [0; 769],
            _pad0: [0; 3],
            entry_type: 0,
            _pad1: [0; 3],
            file_size: 0,
        }
    }
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub(crate) struct DirEntry {
    pub name: String,
    pub is_dir: bool,
    pub size: i64,
}

struct Dir(u32);

impl Dir {
    fn open(path: &CStr, mode: i32) -> Result<Option<Self>> {
        let mut handle = 0;
        let code = unsafe {
            import!(
                0x13f0478,
                extern "C" fn(&mut u32, *const c_char, i32) -> u32
            )(&mut handle, path.as_ptr(), mode)
        };
        if code & RESULT_MASK == PATH_NOT_FOUND {
            return Ok(None);
        }
        check(code, "open_dir", path)?;
        Ok(Some(Self(handle)))
    }
}

impl Drop for Dir {
    fn drop(&mut self) {
        unsafe { import!(0x13f03e8, extern "C" fn(u32))(self.0) };
    }
}

pub(crate) fn list_dir(path: &CStr) -> Result<Option<Vec<DirEntry>>> {
    let Some(dir) = Dir::open(path, 3)? else {
        return Ok(None);
    };
    let mut count = 0i64;
    let code = unsafe {
        import!(0x13f0484, extern "C" fn(&mut i64, u32) -> u32)(&mut count, dir.0)
    };
    check(code, "dir_count", path)?;
    if count <= 0 {
        return Ok(Some(Vec::new()));
    }
    let count = (count as usize).min(MAX_DIR_ENTRIES);
    let mut raw = vec![RawDirEntry::default(); count];
    let mut read_count = 0i64;
    let code = unsafe {
        import!(
            0x13f0490,
            extern "C" fn(&mut i64, *mut RawDirEntry, u32, i64) -> u32
        )(&mut read_count, raw.as_mut_ptr(), dir.0, count as i64)
    };
    check(code, "read_dir", path)?;
    let valid = usize::try_from(read_count.max(0))
        .unwrap_or(0)
        .min(raw.len());
    let mut out = Vec::with_capacity(valid);
    for entry in &raw[..valid] {
        let len = entry
            .name
            .iter()
            .position(|&b| b == 0)
            .unwrap_or(entry.name.len());
        let Ok(name) = core::str::from_utf8(&entry.name[..len]) else {
            forge::log::prelude::warn!("Skipping non-UTF-8 directory entry in {path:?}");
            continue;
        };
        if name.is_empty() || name == "." || name == ".." {
            continue;
        }
        out.push(DirEntry {
            name: String::from(name),
            is_dir: entry.entry_type == 0,
            size: entry.file_size,
        });
    }
    out.sort_by(|a, b| a.name.cmp(&b.name));
    Ok(Some(out))
}
