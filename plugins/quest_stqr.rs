//! Game-thread only. One load reference per content bank, separate from GU's
//! quest slot and the audio command queue. No SDK service or hooks here.
use core::{ffi::{CStr,c_char},mem::transmute,sync::atomic::{AtomicU32,Ordering}};
use mhgu_sdk::service::on_game_thread;

pub struct Bank(&'static CStr, AtomicU32);

impl Bank {
    pub const fn new(path: &'static CStr) -> Self { Self(path, AtomicU32::new(0)) }

    pub fn release(&self) {
        let res = self.1.swap(0, Ordering::Relaxed);
        if res != 0 {
            let drop_ref: unsafe extern "C" fn(u32) =
                unsafe { transmute(forge::mem::text_addr() + 0x887660) };
            unsafe { drop_ref(res) };
        }
    }

    pub fn prepare(&self) -> u32 {
        if !on_game_thread() { return 0; }
        let base = forge::mem::text_addr();
        let mut res = self.1.load(Ordering::Relaxed);
        if res == 0 {
            let mgr = unsafe { *((base + 0x2126a64) as *const u32) };
            if mgr == 0 { return 0; }
            let vt = unsafe { *(mgr as *const *const u32) };
            if vt.is_null() { return 0; }
            let load: unsafe extern "C" fn(u32,u32,*const c_char,u32) -> u32 =
                unsafe { transmute(*vt.add(12)) };
            res = unsafe { load(mgr,base+0x2125d40,self.0.as_ptr(),1) };
            if res == 0 { return 0; }
            self.1.store(res,Ordering::Relaxed);
        }
        let flags = unsafe { AtomicU32::from_ptr((res+80) as *mut u32) }.load(Ordering::Acquire);
        if flags & 0x50 != 0 { self.release(); return 0; }
        if flags & 1 == 0 { return 0; }
        res
    }

    pub fn track(&self, seq: u32) -> u32 {
        let res = self.prepare();
        let find: unsafe extern "C" fn(u32,u32) -> u32 =
            unsafe { transmute(forge::mem::text_addr()+0xb6d72c) };
        if res != 0 && unsafe { find(res,seq) } != 0 { res } else { 0 }
    }

    pub fn mount(&self, seq: u32) -> u32 {
        if !on_game_thread() { return 0; }
        let base = forge::mem::text_addr();
        let ctrl = unsafe { *((base+0x1896f5c) as *const u32) };
        if ctrl == 0 || unsafe { *((ctrl+6805) as *const u8) } != 1 { return 0; }
        let res = self.track(seq);
        if res == 0 { return 0; }
        let slot = (ctrl+6800) as *mut u32;
        match unsafe { *slot } {
            0 => unsafe {
                let add_ref: unsafe extern "C" fn(u32) = transmute(base+0x887648);
                add_ref(res);
                *slot = res; // GU 4E116C releases only this reference.
            },
            current if current == res => (),
            _ => return 0,
        }
        res
    }
}
