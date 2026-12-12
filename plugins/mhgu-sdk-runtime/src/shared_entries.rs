//! One Forge trampoline per GU integer function. Subscriber order changes only
//! the continuation, never the patched code or the number of native calls.
use core::{ffi::c_void, sync::atomic::{AtomicU32, Ordering}};
use mhgu_sdk::service;
// Tail-dispatch without a C frame. Preserve the caller stack, LR, r0-r3
// and VFP arguments even when the subscriber reads arguments beyond r3.
#[unsafe(no_mangle)]
static MSE_HEAD: [AtomicU32;7] = [const {AtomicU32::new(0)};7];
core::arch::global_asm!(r#"
.syntax unified
.arm
.text
.hidden MSE_HEAD
.macro route name, offset
.align 2
.global \name
.hidden \name
\name:
    ldr ip, 2f
1:  add ip, pc, ip
    ldr ip, [ip, #\offset]
    dmb ish
    bx ip
2:  .word MSE_HEAD-(1b+8)
.endm
route mse0,0
route mse1,4
route mse2,8
route mse3,12
route mse4,16
route mse5,20
route mse6,24
"#,options(raw));
unsafe extern "C" {
    fn mse0(); fn mse1(); fn mse2(); fn mse3(); fn mse4(); fn mse5(); fn mse6();
}
unsafe extern "C" fn attach(rva:u32,handler:u32)->u32{
    let sites=[0x723d4,0x48c4f0,0x4e60d4,0xb6d72c,0x3fbcb4,0x70028,0x6ff74];
    let Some(i)=sites.iter().position(|&v|v==rva) else {return 0};
    let entries:[unsafe extern "C" fn();7]=[mse0,mse1,mse2,mse3,mse4,mse5,mse6];
    let mut previous=MSE_HEAD[i].load(Ordering::Acquire);
    if previous==handler || handler==0 {return 0}
    if previous==0 {
        let mut trampoline=core::ptr::null();
        unsafe{forge::sys::hook::forge_hook_create((forge::mem::text_addr()+rva) as *const c_void,
            entries[i] as *const c_void,&mut trampoline)};
        previous=trampoline as u32;
        if previous==0 {return 0}
    }
    MSE_HEAD[i].store(handler,Ordering::Release);
    previous
}
type Retire=unsafe extern "C" fn(u32);
type Register=extern "C" fn(u16,Retire)->bool;
static RETIRE:mhgu_sdk::sync::Shared<alloc::collections::BTreeMap<u16,Retire>>=
    mhgu_sdk::sync::Shared::new(alloc::collections::BTreeMap::new());
extern "C" fn register(kind:u16,f:Retire)->bool{
    RETIRE.with(|m|match m.get(&kind){
        Some(prev)=>*prev as usize==f as usize,
        None=>{m.insert(kind,f);true}
    })
}
pub unsafe fn retire(actor:u32){
    if let Some(ctx)=unsafe{mhgu_sdk::monster::context::MonsterContext::from_raw(actor)}
        && let Some(f)=RETIRE.with(|m|m.get(&ctx.kind().0).copied()){
        unsafe{f(actor)}
    }
}
pub fn install(){
    static OBSERVE:Register=register;
    unsafe{service::publish(c"mhgu::MonsterRetire",u32::from_le_bytes(*b"MRT1"),&OBSERVE)};
    static API:unsafe extern "C" fn(u32,u32)->u32=attach;
    unsafe{service::publish(c"mhgu::MonsterSharedEntries",u32::from_le_bytes(*b"MSE1"),&API)};
}
