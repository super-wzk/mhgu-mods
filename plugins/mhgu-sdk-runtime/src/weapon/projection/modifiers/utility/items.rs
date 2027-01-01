//! Only replace individual GU skill checks. Never edit the equipment bitset.
use super::*;
use crate::weapon::profile::public;
use core::ffi::c_void;
use mhgu_sdk::equipment::modifiers::utility::Sharing;

// Replace BL 2864C4 and its following CMP only at the affected GU decisions.
macro_rules! checks {
    ($base:expr, $cmp:literal, $($site:literal),+ $(,)?) => {
        $(inline($base, $site, check::<$site, $cmp>);)+
    };
}

pub(super) fn install_sharing(base: u32) {
    forge::install_hook!(base, hunter_share);
    forge::install_hook!(base, companion_share);
    forge::install_hook!(base, edible);
    checks!(
        base, 0, 0x19ba80, 0x54eb10, 0x2fabdc, 0x2fb0a0, 0x2fd7c8, // mushroom eligibility
        // 2FAFC4 and 2FCD64: full strength (219) and binary cures (220 or 219).
        0x2fb9fc, 0x2fbad8, 0x2fbaec, 0x2fc314, 0x2fc3e4, 0x2fc468, 0x2fc47c, 0x2fcae8, 0x2fcdf4,
        0x2fcf70, 0x2fcf84, 0x2fd104, 0x2fd118,
    );
    // The half-strength branches (220) compare against one, not zero.
    checks!(base, 1, 0x2fcc2c, 0x2fcc60, 0x2fcc94, 0x2fccc4, 0x2fd378);
}

pub(super) fn install(base: u32) {
    inline(base, 0x1942b0, pouch_skill);
    // 2FD67C takes and returns the duration in S0, unlike Forge's soft ABI.
    unsafe {
        forge::sys::hook::forge_hook_create(
            (base + 0x2fd67c) as _,
            duration as _,
            &raw mut DURATION,
        );
        // Preserve GU's original BL if the duration trampoline was unavailable.
        if !DURATION.is_null() {
            inline(base, 0x2a368c, immunizer);
        }
    }
    forge::install_hook!(base, nullberry);
    inline(base, 0x2fca80, alchemy);
    forge::install_hook!(base, drink);
    forge::install_hook!(base, meat);
    inline(base, 0x45f654, fishing);
    checks!(
        base, 0, 0x2d5414, 0x45ceb0, 0x45f608, // spit and fishing
        0x47d0a4, // dung
        0x45fe9c, 0x460348, 0x460b7c // item barrels, shells 24 and 25
    );
    inline(base, 0xe4d34, companion_attack);
    inline(base, 0xe5934, companion_defense);
}

static mut DURATION: *const c_void = core::ptr::null();

#[unsafe(naked)]
unsafe extern "C" fn duration() {
    core::arch::naked_asm!(
        "push {{r0, lr}}",
        "bl {original}",
        "vmov r1, s0",
        "pop {{r0, lr}}",
        "push {{r4, lr}}",
        "bl {adjust}",
        "vmov s0, r0",
        "pop {{r4, pc}}",
        original = sym native_duration,
        adjust = sym adjust_duration,
    );
}

#[unsafe(naked)]
unsafe extern "C" fn native_duration() {
    core::arch::naked_asm!(
        "ldr ip, 2f",
        "1: add ip, pc, ip",
        "ldr pc, [ip]",
        "2: .word {trampoline} - (1b + 8)",
        trampoline = sym DURATION,
    );
}

extern "C" fn adjust_duration(actor: u32, bits: u32) -> u32 {
    match params(actor).map(|p| p.item_duration) {
        Some(percent) if percent != 0 => (f32::from_bits(bits) * factor(percent)).to_bits(),
        _ => bits,
    }
}

// 2A3660 accumulates the immunizer timer at +5100. Only the branch for
// timed items calls 2FD67C. On that branch extend GU's 18000-frame cap
// too, keeping its separate 27000-frame cap for native 217/319.
#[unsafe(naked)]
unsafe extern "C" fn immunizer() {
    core::arch::naked_asm!(
        "bl {duration}", "vmov.f32 s16,s0",
        "mov r0,r4", "mov r1,r6", "bl {cap}", "vmov s18,r0", "bx r1",
        duration = sym duration,
        cap = sym duration_cap,
    );
}

extern "C" fn duration_cap(actor: u32, extended: u32) -> u64 {
    let base = forge::mem::text_addr();
    let cap = if extended == 0 {
        adjust_duration(actor, unsafe { read(base, 0x2a3764) })
    } else {
        unsafe { read(base, 0x2a3760) }
    };
    resume(0x2a36a4, cap)
}

// Item 248 applies its own 217/319/218 branch and passes S0 to 303138.
// Adjust the candidate before GU compares it to the existing timer.
#[unsafe(naked)]
unsafe extern "C" fn alchemy() {
    core::arch::naked_asm!(
        "mov r0,r7", "vmov r1,s0", "bl {adjust}",
        "vmov s0,r0", "mov ip,r1", "mov r0,r7", "mov r1,#2", "bx ip",
        adjust = sym alchemy_time,
    );
}

extern "C" fn alchemy_time(actor: u32, time: u32) -> u64 {
    resume(0x2fca88, adjust_duration(actor, time))
}

// GU stores the blight-immunity timer directly, bypassing 2FD67C.
#[forge::hook(offset = 0x2fd530)]
unsafe fn nullberry(actor: u32) -> u32 {
    let result = original!(actor);
    if let Some(p) = params(actor)
        && p.item_duration != 0
        && unsafe { read::<u8>(actor, 5068) } & 1 != 0
    {
        let time = unsafe { read::<f32>(actor, 10456) };
        unsafe { set(actor, 10456, time * factor(p.item_duration)) };
    }
    result
}

fn eating_speed(actor: u32) {
    if let Some(p) = params(actor)
        && p.eating_time_cut != 0
    {
        let rate = 100. / f32::from(100 - p.eating_time_cut.min(99));
        // The game calls this more than once during one item animation.
        if unsafe { read::<f32>(actor, 5296) } < rate {
            unsafe { set(actor, 5296, rate) };
        }
    }
}

#[forge::hook(offset = 0x2a21d8)]
unsafe fn drink(actor: u32, kind: u32) -> u32 {
    let result = original!(actor, kind);
    if kind <= 1 {
        eating_speed(actor);
    }
    result
}

// The steak action bypasses 2A21D8, including on its loop transitions.
#[forge::hook(offset = 0x2d5a2c)]
unsafe fn meat(actor: u32, kind: u32) -> u32 {
    let result = original!(actor, kind);
    if kind == 1 && unsafe { read::<u16>(actor, 9478) == 1 && read::<u16>(actor, 9482) == 0x56 } {
        eating_speed(actor);
    }
    result
}

fn sharing(actor: u32) -> Option<Sharing> {
    if actor == 0 || !mhgu_sdk::service::on_game_thread() {
        return None;
    }
    with_actor(actor, |m| m.utility.sharing).or_else(|| public::support(actor).map(|p| p.items))
}

// 277A1C already limits sharing to the area, omits the sender and dispatches
// once to each eligible hunter and companion. Leave powders and horns alone.
fn shared(target: u32, effect: u32, amount: u32, source: u32) -> Option<u32> {
    if !(4..=9).contains(&effect) || target == source || target == 0 {
        return Some(amount);
    }
    let Some(p) = sharing(source) else {
        return Some(amount);
    };
    if p.share_radius != 0 {
        let a = unsafe { read::<[f32; 3]>(source, 64) };
        let b = unsafe { read::<[f32; 3]>(target, 64) };
        let [x, y, z] = [a[0] - b[0], a[1] - b[1], a[2] - b[2]];
        let r = f32::from(p.share_radius);
        if x * x + y * y + z * z > r * r {
            return None;
        }
    }
    // GU 220 sends half for herbs, potions, might and adamant seeds.
    // Do not reduce full-strength overrides, or quantify binary cures.
    if p.share_denominator != 0
        && p.share_numerator != 0
        && matches!((effect, amount), (4 | 7, 10) | (5, 15) | (6, 5))
    {
        return Some(
            amount * 2 * u32::from(p.share_numerator.min(p.share_denominator))
                / u32::from(p.share_denominator),
        );
    }
    Some(amount)
}

#[forge::hook(offset = 0x2aeea0)]
unsafe fn hunter_share(target: u32, effect: u32, amount: u32, source: u32) -> u32 {
    match shared(target, effect, amount, source) {
        Some(value) => original!(target, effect, value, source),
        None => 0,
    }
}

#[forge::hook(offset = 0x115d8dc)]
unsafe fn companion_share(target: u32, effect: u32, amount: u32, source: u32) -> u32 {
    match shared(target, effect, amount, source) {
        Some(value) => original!(target, effect, value, source),
        None => 0,
    }
}

fn mushroom(mask: u16, item: u32) -> bool {
    (292..=301).contains(&item) && mask & (1 << (item - 292)) != 0
}

// 194250 counts and cycles pouch items using the manager's cEquip (275A30),
// which can differ from the local quest hunter's. R5 holds the candidate ID.
#[unsafe(naked)]
unsafe extern "C" fn pouch_skill() {
    core::arch::naked_asm!(
        "mov r1, r5", "bl {query}", "cmp r0, #0", "bx r1",
        query = sym pouch_mushroom,
    );
}

unsafe extern "C" fn pouch_mushroom(equipment: u32, item: u32) -> u64 {
    if unsafe { gu!(0x19435c, 0, item) } != 0
        && mhgu_sdk::service::on_game_thread()
        && let Some(mask) = local(|m| m.utility.sharing.edible_mushrooms)
        && mask != 0
    {
        // Replace both stock checks (232 and 304), then let GU handle the
        // caller's include-all flag and items already visible without a skill.
        return resume(0x1942e8, u32::from(mushroom(mask, item)));
    }
    resume(0x1942b8, unsafe { gu!(0x26fe08, equipment, 232) })
}

#[forge::hook(offset = 0x54ebfc)]
unsafe fn edible(item: u32, actor: u32) -> u32 {
    if let Some(p) = sharing(actor)
        && p.edible_mushrooms != 0
        && unsafe { gu!(0x19435c, 0, item) } != 0
    {
        return u32::from(mushroom(p.edible_mushrooms, item));
    }
    original!(item, actor)
}

// 45F64C's second instruction is a PC-relative BL. Intercept only its
// tail query after GU has resolved the owner, then pop the original frame.
#[unsafe(naked)]
unsafe extern "C" fn fishing() {
    core::arch::naked_asm!(
        "mov r1, #206", "bl {query}", "pop {{r11, pc}}",
        query = sym query::<0x45f654>,
    );
}

// At all these sites r0/r1 still contain the actor and retail skill.
// r4 is the active object, r7 the item ID or rItemData row. 54EB10 uses
// the HUD entry in r5 instead. GU has already saved lr in the prologue.
#[unsafe(naked)]
unsafe extern "C" fn check<const SITE: u32, const CMP: u32>() {
    core::arch::naked_asm!(
        "mov r2, r4",
        ".if {site} == 0x54eb10",
        "mov r3, r5",
        ".else",
        "mov r3, r7",
        ".endif",
        "bl {query}",
        "cmp r0, #{cmp}",
        "bx r1",
        site = const SITE,
        cmp = const CMP,
        query = sym query::<SITE>,
    );
}

unsafe extern "C" fn query<const SITE: u32>(actor: u32, skill: u32, object: u32, arg: u32) -> u64 {
    resume(SITE + 8, unsafe {
        item_skill(actor, skill, object, arg, SITE)
    })
}

unsafe fn item_skill(actor: u32, skill: u32, object: u32, arg: u32, site: u32) -> u32 {
    let native = unsafe { gu!(0x2864c4, actor, skill) };
    // GU recreates the sender's item use on the receiving console, but the
    // native equipment packet does not carry the private skill bitset.
    if matches!(skill, 219 | 220 | 232) {
        let Some(p) = sharing(actor) else {
            return native;
        };
        return match skill {
            219 | 220 if matches!(p.native_skill, 219 | 220) => {
                u32::from(skill == u32::from(p.native_skill))
            }
            232 if p.edible_mushrooms != 0 => {
                let item = unsafe {
                    match site {
                        0x19ba80 => read::<u32>(arg, 8),
                        0x54eb10 => read::<u32>(arg, 4),
                        0x2fabdc => arg,
                        _ => u32::from(read::<u16>(actor, 9504)),
                    }
                };
                u32::from(mushroom(p.edible_mushrooms, item))
            }
            _ => native,
        };
    }
    let Some(p) = params(actor) else {
        return native;
    };
    match skill {
        206 if site == 0x2d5414 && p.grilling != 0 => 1,
        206 if site != 0x2d5414 && p.fishing != 0 => 1,
        25 if p.strong_dung != 0 && unsafe { gu!(0x4a1b50, object) } == 12 => 1,
        // 2FDE74 spawns shells 24/25 for pouch barrels. Leave the unrelated
        // class-33 skill check at 467D50 and weapon blast buildup untouched.
        178 if p.barrel_damage != 0 && native == 0 => unsafe {
            let power = read::<i16>(object, 5088);
            if power > 0 && gu!(0x2864c4, actor, 305) == 0 && gu!(0x2864c4, actor, 295) == 0 {
                let scaled = i32::from(power) * (100 + i32::from(p.barrel_damage)) / 100;
                set(object, 5088, scaled.min(i32::from(i16::MAX)) as i16);
            }
            native
        },
        _ => native,
    }
}

// E4568 and E5264 enter these blocks only after 285C6C resolved an
// AI companion's owner. Multiply the live floats before GU rounds them.
unsafe extern "C" fn companion<const END: u32>(owner: u32) -> u64 {
    let extra = params(owner).map_or(0, |p| p.companion_stats);
    let scale = if extra != 0 {
        factor(extra)
    } else if unsafe { gu!(0x2864c4, owner, 195) } != 0 {
        1.1 // GU 0xE50B4 / 0xE5BFC
    } else {
        0.
    };
    resume(END, scale.to_bits())
}

#[unsafe(naked)]
unsafe extern "C" fn companion_attack() {
    core::arch::naked_asm!(
        "bl {scale}", "cmp r0, #0", "bxeq r1",
        "vmov s0, r0", "vmul.f32 s16, s16, s0", "vmul.f32 s18, s18, s0", "bx r1",
        scale = sym companion::<0xe4d4c>,
    );
}

#[unsafe(naked)]
unsafe extern "C" fn companion_defense() {
    core::arch::naked_asm!(
        "bl {scale}", "cmp r0, #0", "bxeq r1",
        "vmov s0, r0", "vmul.f32 s20, s20, s0", "bx r1",
        scale = sym companion::<0xe5948>,
    );
}
