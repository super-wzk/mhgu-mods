//! Lucent-specific GU continuation points. Shared damage entry points stay with the SDK.
use core::ffi::c_void;

#[repr(C)]
struct Frame { r: [u32; 16], d: [f64; 16] }
#[repr(C)]
struct Next {
    invoke: unsafe extern "C" fn(*mut Frame, *const c_void),
    context: *const c_void,
}

// Entry indices match the original C dispatcher. The SDK owns the damage scan.
const HOOKS: [(usize,u32);1]=[(19,0xbd260)];
static mut ORIGINALS: [u32; 20] = [0; 20];
unsafe extern "C" {
    static lucent_boundary_entries: [u32; HOOKS.len()];
    fn lucent_boundary_call(frame: *mut Frame, original: u32);
    fn lc_sdk_dispatch(frame: *mut Frame, next: *const Next, index: usize);
}
core::arch::global_asm!(include_str!("native_hooks.S"), options(raw));

unsafe extern "C" fn call_original(frame: *mut Frame, target: *const c_void) {
    unsafe { lucent_boundary_call(frame, target as u32) };
}

#[unsafe(no_mangle)]
unsafe extern "C" fn lucent_boundary_dispatch(frame: *mut Frame, index: usize) {
    let target = unsafe { core::ptr::addr_of!(ORIGINALS).cast::<u32>().add(index).read() };
    let actor = unsafe { (*frame).r[0] };
    let applies = actor != 0
        && unsafe { ((actor + 0xb5f0) as *const u16).read() } == super::KIND.0;
    if applies {
        let next = Next { invoke: call_original, context: target as *const c_void };
        unsafe { lc_sdk_dispatch(frame, &next, index) };
    } else {
        unsafe { lucent_boundary_call(frame, target) };
    }
}

pub(super) fn install() -> bool {
    let base = forge::mem::text_addr();
    for (slot, (index, offset)) in HOOKS.into_iter().enumerate() {
        let mut original = core::ptr::null();
        unsafe {
            forge::sys::hook::forge_hook_create(
                (base + offset) as *const c_void,
                lucent_boundary_entries[slot] as *const c_void,
                &mut original,
            );
        }
        if original.is_null() {
            forge::log::prelude::error!("lucent native continuation unavailable at {offset:x}");
            return false;
        }
        unsafe { core::ptr::addr_of_mut!(ORIGINALS).cast::<u32>().add(index).write(original as u32) };
    }
    #[cfg(lucent_standalone)]
    if !standalone::install() { return false; }
    true
}

// The combined build never compiles this installer. Molten owns both rows.
#[cfg(lucent_standalone)]
mod standalone {
    use super::*;
    type Query = unsafe extern "C" fn(u32,u32)->u32;
    static mut NEXT: u32 = 0;
    unsafe extern "C" fn query(table:u32,row:u32)->u32 {
        let resolve: unsafe extern "C" fn(u32)->u32 =
            unsafe { core::mem::transmute(forge::mem::text_addr()+0x50b64) };
        let mapped = if (137..255).contains(&row) && row==unsafe {resolve(crate::KIND.0.into())} {
            31
        } else { row };
        let next: Query = unsafe { core::mem::transmute(NEXT) };
        unsafe { next(table,mapped) }
    }
    pub(super) fn install()->bool {
        let mut original=core::ptr::null();
        unsafe {
            forge::sys::hook::forge_hook_create((forge::mem::text_addr()+0x69c258) as *const c_void,
                query as *const c_void,&mut original);
            NEXT=original as u32;
        }
        !original.is_null()
    }
}
