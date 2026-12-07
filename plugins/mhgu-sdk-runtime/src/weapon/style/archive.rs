//! Mount registered private archives before GU's path-based resource lookup.
use alloc::boxed::Box;
use core::{
    ffi::{CStr, c_char},
    ptr,
    sync::atomic::{
        AtomicBool, AtomicPtr, AtomicU32,
        Ordering::{Acquire, Relaxed, Release},
    },
};
use mhgu_sdk::{
    service::on_game_thread,
    weapon::style::archive::{self, Route},
};

const MISSING: u32 = u32::MAX;

struct Archive {
    path: &'static CStr,
    root: AtomicU32,
    next: Option<&'static Archive>,
}

struct BoundRoute {
    route: Route,
    archive: &'static Archive,
    dependency: Option<&'static Archive>,
    next: Option<&'static BoundRoute>,
}

// Registered paths and retained native roots live for the loader's lifetime.
static ARCHIVES: AtomicPtr<Archive> = AtomicPtr::new(ptr::null_mut());
static ROUTES: AtomicPtr<BoundRoute> = AtomicPtr::new(ptr::null_mut());
static LOADING: AtomicBool = AtomicBool::new(false);

fn archives() -> impl Iterator<Item = &'static Archive> {
    core::iter::successors(unsafe { ARCHIVES.load(Acquire).as_ref() }, |item| item.next)
}

fn routes() -> impl Iterator<Item = &'static BoundRoute> {
    core::iter::successors(unsafe { ROUTES.load(Acquire).as_ref() }, |item| item.next)
}

fn bind_archive(path: &'static CStr) -> &'static Archive {
    if let Some(archive) = archives().find(|item| item.path == path) {
        return archive;
    }
    let archive = Box::leak(Box::new(Archive {
        path,
        root: AtomicU32::new(0),
        next: unsafe { ARCHIVES.load(Relaxed).as_ref() },
    }));
    ARCHIVES.store(ptr::from_mut(archive), Release);
    archive
}

unsafe extern "C" fn bind(route: *const Route) -> bool {
    let Some(&route) = (unsafe { route.as_ref() }) else {
        return false;
    };
    let namespace = route.namespace.to_bytes();
    if namespace.is_empty()
        || namespace.contains(&b'\\')
        || route.archive.is_empty()
        || route
            .dependency
            .is_some_and(|path| path.is_empty() || path == route.archive)
        || !on_game_thread()
    {
        return false;
    }
    if let Some(bound) = routes().find(|item| item.route.namespace == route.namespace) {
        return bound.route == route;
    }
    let bound = Box::new(BoundRoute {
        route,
        archive: bind_archive(route.archive),
        dependency: route.dependency.map(bind_archive),
        next: unsafe { ROUTES.load(Relaxed).as_ref() },
    });
    ROUTES.store(Box::into_raw(bound), Release);
    true
}

fn mount(
    load: impl FnOnce(u32, usize, *const c_char, u32) -> u32,
    manager: u32,
    archive: &Archive,
) -> bool {
    match archive.root.load(Relaxed) {
        0 => {}
        MISSING => return false,
        _ => return true,
    }
    let resource = load(
        manager,
        (forge::mem::text_addr() + 0x2124df0) as usize,
        archive.path.as_ptr(),
        1,
    );
    archive
        .root
        .store(if resource == 0 { MISSING } else { resource }, Relaxed);
    resource != 0
}

#[forge::hook(offset = 0xbcad18)]
unsafe fn load_resource(manager: u32, kind: usize, path: *const c_char, flags: u32) -> u32 {
    if !path.is_null() && !ROUTES.load(Acquire).is_null() && !LOADING.load(Relaxed) {
        let path_bytes = unsafe { CStr::from_ptr(path) }.to_bytes();
        let mut parts = path_bytes.split(|&byte| byte == b'\\').rev();
        parts.next(); // The last component is the resource name.
        if let Some(route) =
            parts.find_map(|part| routes().find(|r| r.route.namespace.to_bytes() == part))
            && route.archive.root.load(Relaxed) == 0
            && route
                .dependency
                .is_none_or(|dep| dep.root.load(Relaxed) != MISSING)
            && on_game_thread()
        {
            LOADING.store(true, Relaxed);
            let load = |manager, kind, name, mode| original!(manager, kind, name, mode);
            if route.dependency.is_none_or(|dep| mount(load, manager, dep)) {
                mount(load, manager, route.archive);
            }
            LOADING.store(false, Relaxed);
        }
    }
    original!(manager, kind, path, flags)
}

#[forge::hook(offset = 0xb39f58)]
unsafe fn read_archive(resource: u32, stream: u32) -> u32 {
    unsafe {
        let name = CStr::from_ptr((resource + 8) as *const c_char);
        if archives().any(|archive| name == archive.path)
            || crate::weapon::inventory::is_model_archive(name)
            || crate::equipment::is_model_archive(name)
        {
            // Registered archives are in dependency order. Use GU's sequential parser.
            let flags = (resource + 77) as *mut u8;
            let original_flags = flags.read();
            flags.write(original_flags | 2);
            let result = original!(resource, stream);
            flags.write((flags.read() & !2) | (original_flags & 2));
            result
        } else {
            original!(resource, stream)
        }
    }
}

pub(super) fn install(base: u32) {
    static API: archive::Service = archive::Service(bind);
    if unsafe { archive::publish(&API) } {
        forge::install_hook!(base, read_archive);
        forge::install_hook!(base, load_resource);
    }
}
