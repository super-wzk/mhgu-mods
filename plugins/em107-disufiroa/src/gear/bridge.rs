//! GU 1.4 ARM entry dispatch. A BL embedded in interpreted code can skip
//! another installer's function hook. Call from this NRO with the original
//! argument stack and resume past the vanilla BL on every equipment path.
use core::ffi::c_void;

extern "C" fn promote<const SITE: u32>(actor: u32, grade: u32) -> u64 {
    let grade = if grade == 6
        && unsafe { super::read::<u32>(actor, 0x2774) } > 355
        && super::has_cyan_curve(actor)
    {
        7
    } else {
        grade
    };
    resume::<SITE>() | grade as u64
}
extern "C" fn contact<const SITE: u32>(actor: u32, hit: u32) -> u64 {
    if hit != 0 && unsafe { super::read::<u8>(hit, 6) } == 0 && super::cyan(actor) {
        unsafe { super::write::<u8>(hit, 6, 2) };
    }
    resume::<SITE>()
}
extern "C" fn resume<const SITE: u32>() -> u64 {
    ((forge::mem::text_addr() + SITE + 8) as u64) << 32
}
extern "C" fn target<const RVA: u32>() -> u32 {
    forge::mem::text_addr() + RVA
}
extern "C" fn wear(actor: u32, amount: i32, quality: u32) -> i32 {
    if amount < 0 && quality == 0 && super::cyan(actor) {
        amount / 2
    } else {
        amount
    }
}

// Original SP-104. d0-d7 at 0, APSR/FPSCR at 64, r0 at 72, lr at 92,
// target/return at 96/100. Rust helpers preserve r4-r11 and d8-d15.
macro_rules! save {
    () => {
        concat!(
            "sub sp,sp,#8\npush {{r0-r3,ip,lr}}\nmrs r0,apsr\nvmrs r1,fpscr\n",
            "push {{r0,r1}}\nvpush {{d0-d7}}\n"
        )
    };
}
macro_rules! restore {
    () => {
        concat!(
            "vpop {{d0-d7}}\npop {{r0,r1}}\nvmsr fpscr,r1\nmsr APSR_nzcvq,r0\n",
            "pop {{r0-r3,ip,lr}}\n"
        )
    };
}
macro_rules! adjust{
 ($name:ident,$helper:ident,$site:literal,$args:literal,$result:literal,$replay:literal)=>{
    #[unsafe(naked)]
    unsafe extern "C" fn $name(){
        core::arch::naked_asm!(".arm",save!(),$args,"bl {helper}",$result,
         "str r1,[sp,#100]",restore!(),"add sp,sp,#8",$replay,
         "ldr pc,[sp,#-4]", helper=sym $helper::<$site>);
    }
 };
}
adjust!(
    grade_init,
    promote,
    0x29b8b8,
    "mov r0,r4\nldr r1,[sp,#72]",
    "str r0,[sp,#72]",
    "movw r1,#0x13f0\nstr r0,[r4,r1]"
);
adjust!(
    grade_update,
    promote,
    0x2ad414,
    "mov r0,r4\nldr r1,[sp,#72]",
    "str r0,[sp,#72]",
    "mov r5,r0\nldr r0,[r4]"
);
adjust!(
    hunter_contact,
    contact,
    0x178384,
    "mov r0,r5\nmov r1,r4",
    "",
    "ldrb r0,[r4,#0x6d]\nldr r7,[sp,#16]"
);
adjust!(
    alt_contact,
    contact,
    0x174b00,
    "mov r0,r9\nmov r1,r4",
    "",
    "cmp r7,#0\ncmpne r11,#0"
);

macro_rules! forward{
 ($name:ident,$site:literal,$dest:literal,$prep:literal,$replay:literal)=>{
    #[unsafe(naked)]
    unsafe extern "C" fn $name(){
        core::arch::naked_asm!(".arm",save!(),$prep,"bl {target}","str r0,[sp,#96]",
            restore!(),"pop {{ip,lr}}",$replay,"blx ip",
            save!(),"bl {resume}","str r1,[sp,#92]","str r1,[sp,#100]",
            restore!(),"add sp,sp,#4","pop {{pc}}",
            "/* {wear} */",target=sym target::<$dest>,resume=sym resume::<$site>,wear=sym wear);
    }
 };
}
forward!(forward_main, 0x176dd4, 0x178030, "", "mov r1,r6");
forward!(forward_alt, 0x173c58, 0x1748a8, "", "mov r1,r6");
forward!(forward_alt2, 0x174de0, 0x1748a8, "", "mov r1,r6");
forward!(forward_guard, 0x2f0934, 0x2ad288, "", "mov r2,#0");
forward!(forward_init, 0x29b7f4, 0x281998, "", "vmov.f32 s1,s0");
// r10 still carries the pre-reaction quality. The game has applied Razor
// Sharp and its conditional zeroing of r6. Leave r2 and guard wear alone.
forward!(
    wear_and_forward,
    0x178428,
    0x2ad288,
    "ldr r0,[sp,#72]\nsxth r1,r6\nmov r2,r10\nbl {wear}\nstr r0,[sp,#76]",
    ""
);

pub(super) fn install(base: u32) {
    macro_rules! bind {
        ($($addr:literal => $name:ident),*)=>{$(unsafe{
            forge::sys::hook::forge_hook_create((base+$addr) as *const c_void,$name as *const c_void,core::ptr::null_mut());
        })*};
    }
    bind!(0x29b8b8=>grade_init,0x2ad414=>grade_update,0x178384=>hunter_contact,0x174b00=>alt_contact,
        0x176dd4=>forward_main,0x173c58=>forward_alt,0x174de0=>forward_alt2,0x178428=>wear_and_forward,
        0x2f0934=>forward_guard,0x29b7f4=>forward_init);
}
