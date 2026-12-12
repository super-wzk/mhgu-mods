use core::{arch::naked_asm, ffi::c_void, ptr};

unsafe extern "C" {
    static yama_main: u32;
    fn m1_damage_begin(actor: u32);
    fn m1_damage_end(actor: u32);
    fn gu_suction_live_action(hunter: u32, major: u32, minor: u32, flags: u32);
    fn m90_back_bones_owned(actor: u32) -> u32;
    fn m90_ground_owned(hunter: u32) -> u32;
    fn m90_back_after_bones(actor: u32);
    fn m90_ride_before(hunter: u32);
    fn m90_ride_after(hunter: u32);
    fn m90_ground_collect(scene: u32, hunter: u32, position: u32, previous: u32,
        area: u32, height: u32, hit: u32, attributes: u32, a8: u32, a9: u32) -> u32;
    fn m91_bomb_bind(actor: u32, hunter: u32);
    fn m91_bomb_before(actor: u32) -> u32;
    fn m91_bomb_after(actor: u32);
    fn m2_threat_contact(hit: *const u32, accepted: i32);
    fn yama_map_layer(map: u32, view: u32) -> u32;
    fn yama_whole_map_record(source: u32, map: u32) -> u32;
    fn yama_area_map_record(source: u32, map: u32) -> u32;
    fn yama_hide_delivery_cat() -> u32;
    fn m86_host_rage_visual(actor: u32) -> u32;
    fn m1_red_blood(actor: u32) -> u32;
    fn yama_bgm_select(ctl: u32, boss: u32, has: u32, id: u32) -> u32;
    fn yama_bgm_default(id: u32) -> u32;
    fn yama_bgm_sequence(resource: u32, id: u32) -> u32;
    fn m73_reward_bundle(args: *mut [u32; 4]) -> u32;
    fn yama_fx_matrix(output: u32, generator: u32) -> u32;
    fn m86_bug_root_begin(actor: u32, backup: *mut u32);
    fn m86_bug_root_end(actor: u32, backup: *const u32);
    fn m1_preserve_recovery_height(actor: u32) -> u32;
    fn m2_death_corpse(actor: u32, original: unsafe extern "C" fn(u32) -> u32) -> u32;
    fn m2_source_lifetime(slot: u32) -> u32;
    fn gu_suction_live_contact(manager: u32, slot: u32, hunter: u32, point: u32);
    fn gu_suction_live_pending(hunter: u32, slot: u32);
    fn gu_suction_live_consumer(hunter: u32);
    fn gu_suction_live_reaction(hunter: u32, reaction: u32) -> u32;
    fn gu_suction_live_guard(hunter: u32);
    fn gu_suction_live_finish(hunter: u32);
    fn gu_suction_flight_tick(hunter: u32) -> u32;
    fn gu_suction_blow_tick(hunter: u32) -> u32;
    fn m2_suction_shape(slot: u32, a2: u32, a3: u32, a4: u32) -> u32;
    fn yama_native_init(base: u32);
    fn m1_created(actor: u32) -> u32;
    fn m1_destroying(actor: u32);
    fn m1_dispatch(actor: u32, transition: u32) -> u32;
    fn m1_observe(actor: u32);
    fn m1_death_dispatch(actor: u32) -> u32;
}

static mut DISPATCH_ORIGINAL: *const c_void = ptr::null();
static mut OBSERVE_ORIGINAL: *const c_void = ptr::null();
static mut DAMAGE_BEGIN_ORIGINAL: *const c_void = ptr::null();
static mut DAMAGE_END_ORIGINAL: *const c_void = ptr::null();
static mut ACTION_ORIGINAL: *const c_void = ptr::null();
static mut BACK_BEFORE_ORIGINAL: *const c_void = ptr::null();
static mut BACK_AFTER_ORIGINAL: *const c_void = ptr::null();
static mut WHOLE_MAP_ORIGINAL: *const c_void = ptr::null();
static mut AREA_MAP_ORIGINAL: *const c_void = ptr::null();
static mut RAGE_ORIGINAL: *const c_void = ptr::null();
static mut BLOOD_ORIGINAL: *const c_void = ptr::null();
static mut MUSIC_DEFAULT_ORIGINAL: *const c_void = ptr::null();
static mut BOMB_CREATE_ORIGINAL: *const c_void = ptr::null();
static mut BOMB_UPDATE_ORIGINAL: *const c_void = ptr::null();
static mut FK_ORIGINAL: *const c_void = ptr::null();
static mut MATRIX_ORIGINAL: *const c_void = ptr::null();
static mut FLOOR_ORIGINAL: *const c_void = ptr::null();
static mut PENDING_ORIGINAL: *const c_void = ptr::null();
static mut CONSUMER_ORIGINAL: *const c_void = ptr::null();
static mut REACTION_ORIGINAL: *const c_void = ptr::null();
static mut GUARD_ORIGINAL: *const c_void = ptr::null();
static mut FINISH_ORIGINAL: *const c_void = ptr::null();
static mut FLIGHT_ORIGINAL: *const c_void = ptr::null();
static mut BLOW_ORIGINAL: *const c_void = ptr::null();
static mut SHAPE_ORIGINAL: *const c_void = ptr::null();
static mut LIFETIME_ORIGINAL: *const c_void = ptr::null();
static mut CORPSE_ORIGINAL: u32 = 0;

#[unsafe(naked)]
unsafe extern "C" fn observe() {
    naked_asm!(
        "push {{r0-r3,r12,lr}}",
        "vpush {{d0-d7}}",
        "bl {death}",
        "cmp r0,#0",
        "strne r0,[sp,#64]",
        "bne 1f",
        "ldr r0,[sp,#64]",
        "bl {controller}",
        "vpop {{d0-d7}}",
        "pop {{r0-r3,r12,lr}}",
        "ldr r12, 2f",
        "3: ldr r12, [pc,r12]",
        "bx r12",
        "1:",
        "vpop {{d0-d7}}",
        "pop {{r0-r3,r12,pc}}",
        "2: .word {original} - (3b + 8)",
        controller = sym m1_observe, death = sym m1_death_dispatch,
        original = sym OBSERVE_ORIGINAL,
    );
}

unsafe extern "C" fn destroy<const OFFSET: u32>(actor: u32) {
    unsafe {
        m1_destroying(actor);
        let original: unsafe extern "C" fn(u32) = core::mem::transmute(yama_main + OFFSET);
        original(actor);
    }
}

unsafe extern "C" fn corpse(actor: u32) -> u32 {
    unsafe { m2_death_corpse(actor, core::mem::transmute(CORPSE_ORIGINAL)) }
}

pub unsafe fn created(actor: u32) {
    let base = forge::mem::text_addr();
    let table = unsafe { (actor as *const *mut u32).read() };
    let target = destroy::<0xdb70dc> as *const () as u32;
    let deleting = destroy::<0xdb70e0> as *const () as u32;
    let corpse_slot = unsafe { table.add(0x420 / 4) };
    let original = unsafe { table.read() };
    if table as u32 != base + 0x17b44e8 && original == base + 0xdb70dc
        && unsafe { table.add(1).read() } == base + 0xdb70e0
    {
        unsafe {
            CORPSE_ORIGINAL = corpse_slot.read();
            corpse_slot.write(corpse as *const () as u32);
            table.write(target);
            table.add(1).write(deleting);
        }
    } else if original != target {
        forge::log::prelude::error!("yama-tsukami: unexpected destructor {original:x}");
        return;
    }
    unsafe { m1_created(actor) };
}

unsafe extern "C" fn bug_fk(actor: u32, order: u32, count: u32, flags: u32) {
    let mut backup = [0; 17];
    unsafe {
        m86_bug_root_begin(actor, backup.as_mut_ptr());
        let original: unsafe extern "C" fn(u32, u32, u32, u32) = core::mem::transmute(FK_ORIGINAL);
        original(actor, order, count, flags);
        m86_bug_root_end(actor, backup.as_ptr());
    }
}

// 16BE9C is GU's direct call to the shared contact function. Preserve the
// two stack arguments and return to its original caller continuation.
unsafe extern "C" fn before_contact(manager: u32, slot: u32, hunter: u32, point: u32, from: u32, to: u32) -> u32 {
    unsafe {
        gu_suction_live_contact(manager, slot, hunter, point);
        let original: unsafe extern "C" fn(u32, u32, u32, u32, u32, u32) -> u32 =
            core::mem::transmute(yama_main + 0x178b00);
        original(manager, slot, hunter, point, from, to)
    }
}

// Forge writes a branch and its literal, covering two ARM instructions.
// Replay the argument setup immediately before the BL and return past both.
macro_rules! arm_call {
    ($name:ident, $callback:path, $return_to:literal, $setup:literal) => {
        #[unsafe(naked)]
        unsafe extern "C" fn $name() {
            naked_asm!(
                $setup,
                "ldr r12, 1f",
                "2: ldr r12,[pc,r12]",
                "ldr lr, 3f",
                "add lr,r12,lr",
                "b {callback}",
                "1: .word {base} - (2b + 8)",
                "3: .word {resume}",
                base = sym yama_main, callback = sym $callback, resume = const $return_to,
            );
        }
    };
}
arm_call!(contact_call, before_contact, 0x16bea0, "mov r0,r6");
// Shared callbacks can inspect LR to identify the original GU call site.
// Scope the post-call work before entering the shared native callee. Preserve
// the replayed arguments, VFP registers, flags and original return address.
macro_rules! scoped_arm_call {
    ($name:ident, $owns:ident, $callback:path, $native:literal, $return_to:literal,
     $setup:literal $(, $owner_argument:literal)?) => {
        #[unsafe(naked)]
        unsafe extern "C" fn $name() {
            naked_asm!(
                $setup,
                "ldr r12, 1f",
                "2: ldr r12,[pc,r12]",
                "ldr lr, 3f",
                "add lr,r12,lr",
                "push {{r0-r3,r12,lr}}",
                "vpush {{d0-d7}}",
                "mrs r12,apsr",
                "push {{r11,r12}}",
                $($owner_argument,)?
                "bl {owns}",
                "cmp r0,#0",
                "beq 4f",
                "pop {{r11,r12}}",
                "msr apsr_nzcvq,r12",
                "vpop {{d0-d7}}",
                "pop {{r0-r3,r12,lr}}",
                "b {callback}",
                "4:",
                "pop {{r11,r12}}",
                "msr apsr_nzcvq,r12",
                "vpop {{d0-d7}}",
                "pop {{r0-r3,r12,lr}}",
                "ldr r12, 5f",
                "add r12,lr,r12",
                "bx r12",
                "1: .word {base} - (2b + 8)",
                "3: .word {resume}",
                "5: .word {native} - {resume}",
                base = sym yama_main, owns = sym $owns, callback = sym $callback,
                native = const $native, resume = const $return_to,
            );
        }
    };
}

scoped_arm_call!(
    back_ray_call, m90_ground_owned, m90_ground_collect, 0x18192c, 0x2e85a4,
    "ldr r0,[r0]", "mov r0,r1"
);

unsafe extern "C" fn after_bones(actor: u32) {
    unsafe {
        let native: unsafe extern "C" fn(u32) = core::mem::transmute(yama_main + 0xa8138);
        native(actor);
        m90_back_after_bones(actor);
    }
}
scoped_arm_call!(
    back_bones_call, m90_back_bones_owned, after_bones, 0xa8138, 0xae22c,
    "mov r0,r5"
);

unsafe extern "C" fn bomb_create(hunter: u32, mode: u32) -> u32 {
    unsafe {
        let native: unsafe extern "C" fn(u32, u32) -> u32 = core::mem::transmute(BOMB_CREATE_ORIGINAL);
        let actor = native(hunter, mode);
        m91_bomb_bind(actor, hunter);
        actor
    }
}
unsafe extern "C" fn bomb_update(actor: u32) {
    unsafe {
        if m91_bomb_before(actor) != 0 {
            let native: unsafe extern "C" fn(u32) = core::mem::transmute(BOMB_UPDATE_ORIGINAL);
            native(actor);
            m91_bomb_after(actor);
        }
    }
}

unsafe extern "C" fn reward(output: u32, slot: u32, pool: u32, count: u32, flags: u32) -> u32 {
    let mut args = [output, slot, pool, count];
    unsafe {
        if m73_reward_bundle(&mut args) != 0 {
            return args[0];
        }
        let native: unsafe extern "C" fn(u32, u32, u32, u32, u32) -> u32 =
            core::mem::transmute(yama_main + 0x38211c);
        native(output, slot, pool, count, flags)
    }
}
arm_call!(reward_15d830, reward, 0x15d834, "str r5,[sp]");
arm_call!(reward_381e60, reward, 0x381e64, "mov r3,r5");
arm_call!(reward_382fd4, reward, 0x382fd8, "mov r0,r4");
arm_call!(reward_387afc, reward, 0x387b00, "mov r3,r7");
arm_call!(reward_506404, reward, 0x506408, "add r0,sp,#8");

unsafe extern "C" fn battle_music(ctl: u32, boss: u32, has: u32, id: u32) -> u32 {
    unsafe {
        if yama_bgm_select(ctl, boss, has, id) != 0 {
            return 1;
        }
        let native: unsafe extern "C" fn(u32, u32, u32, u32) -> u32 =
            core::mem::transmute(yama_main + 0x4e60d4);
        native(ctl, boss, has, id)
    }
}
arm_call!(music_4de1bc, battle_music, 0x4de1c0, "mov r0,r8");
arm_call!(music_4e4524, battle_music, 0x4e4528, "sub r1,r11,#4");
arm_call!(music_4e567c, battle_music, 0x4e5680, "mov r0,r4");
arm_call!(music_4e5b00, battle_music, 0x4e5b04, "mov r0,r4");

#[unsafe(naked)]
unsafe extern "C" fn default_music() {
    naked_asm!(
        "push {{r0-r3,r12,lr}}",
        "vpush {{d0-d7}}",
        "mov r0,r1",
        "bl {select}",
        "str r0,[sp,#68]",
        "vpop {{d0-d7}}",
        "pop {{r0-r3,r12,lr}}",
        "ldr r12, 1f",
        "2: ldr r12,[pc,r12]",
        "bx r12",
        "1: .word {original} - (2b + 8)",
        select = sym yama_bgm_default, original = sym MUSIC_DEFAULT_ORIGINAL,
    );
}

// The Shen entry detour occupies B6D72C..B6D733. Resume at the two
// successors of the native CMP/BEQ with the chosen STQR and index table.
#[unsafe(naked)]
unsafe extern "C" fn music_sequence() {
    naked_asm!(
        "push {{r0-r3,r12,lr}}",
        "vpush {{d0-d7}}",
        "mov r0,r2",
        "bl {select}",
        "ldr r3,[r0,#0xb4]",
        "str r0,[sp,#72]",
        "str r3,[sp,#76]",
        "cmp r3,#0",
        "vpop {{d0-d7}}",
        "pop {{r0-r3,r12,lr}}",
        "ldr r12,1f",
        "2: ldr r12,[pc,r12]",
        "push {{lr}}",
        "ldreq lr,3f",
        "ldrne lr,4f",
        "add r12,r12,lr",
        "pop {{lr}}",
        "bx r12",
        "1: .word {base} - (2b + 8)",
        "3: .word 0xb6d770",
        "4: .word 0xb6d73c",
        select = sym yama_bgm_sequence, base = sym yama_main,
    );
}

#[unsafe(naked)]
unsafe extern "C" fn tower_map_layer() {
    naked_asm!(
        "push {{r0-r3,r12,lr}}",
        "vpush {{d0-d7}}",
        "mov r0,r8",
        "mov r1,r5",
        "bl {choose}",
        "cmp r0,#0",
        "vpop {{d0-d7}}",
        "pop {{r0-r3,r12,lr}}",
        "bne 3f",
        // The retail CMP/BLE pair branches to the no-map crop path or
        // falls through to the full-map path. Resume at their GU addresses.
        "cmp r0,#0",
        "ldrle r12,1f",
        "ldrgt r12,2f",
        "push {{r0,lr}}",
        "ldr r0,7f",
        "8: ldr r0,[pc,r0]",
        "add r12,r12,r0",
        "pop {{r0,lr}}",
        "bx r12",
        "3: ldr r9,[r8,#0xa0]",
        "add r4,r8,#0xb0",
        "mov r5,#0",
        "mov r10,#1",
        "mov r6,#0",
        "ldr r12,4f",
        "5: ldr r12,[pc,r12]",
        "ldr r0,6f",
        "add r12,r12,r0",
        "bx r12",
        "1: .word 0x61bbe4",
        "2: .word 0x61bad4",
        "4: .word {base} - (5b + 8)",
        "6: .word 0x61bb14",
        "7: .word {base} - (8b + 8)",
        choose = sym yama_map_layer, base = sym yama_main,
    );
}

macro_rules! map_record {
    ($name:ident, $callback:ident, $original:ident) => {
        #[unsafe(naked)]
        unsafe extern "C" fn $name() {
            naked_asm!(
                "push {{r0-r3,r12,lr}}",
                "vpush {{d0-d7}}",
                "mov r1,r4",
                "bl {record}",
                "str r0,[sp,#64]",
                "vpop {{d0-d7}}",
                "pop {{r0-r3,r12,lr}}",
                "ldr r12,1f",
                "2: ldr r12,[pc,r12]",
                "bx r12",
                "1: .word {original} - (2b + 8)",
                record = sym $callback,
                original = sym $original,
            );
        }
    };
}

map_record!(tower_whole_record, yama_whole_map_record, WHOLE_MAP_ORIGINAL);
map_record!(tower_area_record, yama_area_map_record, AREA_MAP_ORIGINAL);

#[unsafe(naked)]
unsafe extern "C" fn tower_delivery_cat() {
    naked_asm!(
        "push {{r0-r3,r12,lr}}",
        "vpush {{d0-d7}}",
        "bl {hide}",
        "cmp r0,#0",
        "vpop {{d0-d7}}",
        "pop {{r0-r3,r12,lr}}",
        "movw r1,#0x3cff",
        "bicne r1,r1,#2",
        "sxtb r0,r0",
        "ldr r12,1f",
        "2: ldr r12,[pc,r12]",
        "ldr r2,3f",
        "add r12,r12,r2",
        "bx r12",
        "1: .word {base} - (2b + 8)",
        "3: .word 0x6a0d30",
        hide = sym yama_hide_delivery_cat,
        base = sym yama_main,
    );
}

macro_rules! return_zero_if_claimed {
    ($name:ident, $callback:ident, $original:ident) => {
        #[unsafe(naked)]
        unsafe extern "C" fn $name() {
            naked_asm!(
                "push {{r0-r3,r12,lr}}",
                "vpush {{d0-d7}}",
                "bl {callback}",
                "cmp r0,#0",
                "vpop {{d0-d7}}",
                "pop {{r0-r3,r12,lr}}",
                "movne r0,#0",
                "bxne lr",
                "ldr r12,1f",
                "2: ldr r12,[pc,r12]",
                "bx r12",
                "1: .word {original} - (2b + 8)",
                callback = sym $callback, original = sym $original,
            );
        }
    };
}
return_zero_if_claimed!(rage_visual, m86_host_rage_visual, RAGE_ORIGINAL);
return_zero_if_claimed!(red_blood, m1_red_blood, BLOOD_ORIGINAL);

// Observe the real damage return. The three GU callers keep the actor,
// attack, and requested damage in callee-saved registers or the caller stack.
// Leave both the native BL and the instruction before it available to other
// plugins. Shen's caller wrapper also resumes at this same return address.
macro_rules! threat_return {
    ($name:ident, $original:ident, $site:literal, $($setup:literal),* $(,)?) => {
        static mut $original: *const c_void = ptr::null();

        #[unsafe(naked)]
        unsafe extern "C" fn $name() {
            naked_asm!(
                "push {{r0-r3,r12,lr}}",
                "vpush {{d0-d7}}",
                "sub sp,sp,#24",
                $($setup,)*
                "str r6,[sp,#16]",
                "movw r12, #:lower16:{site}",
                "movt r12, #:upper16:{site}",
                "str r12,[sp,#20]",
                "ldr r1,[sp,#88]",
                "mov r0,sp",
                "bl {observe}",
                "add sp,sp,#24",
                "vpop {{d0-d7}}",
                "pop {{r0-r3,r12,lr}}",
                "ldr r12,1f",
                "2: ldr r12,[pc,r12]",
                "bx r12",
                "1: .word {original} - (2b + 8)",
                observe = sym m2_threat_contact,
                original = sym $original,
                site = const $site,
            );
        }
    };
}

threat_return!(
    threat_171b74, THREAT_171B74_ORIGINAL, 0x171b70,
    "str r4,[sp]", "ldrb r12,[r11,#8]", "str r12,[sp,#4]",
    "str r5,[sp,#8]", "str r9,[sp,#12]",
);
threat_return!(
    threat_17420c, THREAT_17420C_ORIGINAL, 0x174208,
    "str r9,[sp]", "ldrb r12,[r11,#8]", "str r12,[sp,#4]",
    "str r5,[sp,#8]", "str r7,[sp,#12]",
);
threat_return!(
    threat_177780, THREAT_177780_ORIGINAL, 0x17777c,
    "str r5,[sp]", "ldr r12,[sp,#320]", "ldrb r12,[r12,#8]", "str r12,[sp,#4]",
    "str r11,[sp,#8]", "ldr r12,[sp,#176]", "str r12,[sp,#12]",
);

macro_rules! observe_native {
    ($name:ident, $callback:ident, $original:ident, $($setup:literal),* $(,)?) => {
        #[unsafe(naked)]
        unsafe extern "C" fn $name() {
            naked_asm!(
                "push {{r0-r3,r12,lr}}",
                "vpush {{d0-d7}}",
                $($setup,)*
                "bl {callback}",
                "vpop {{d0-d7}}",
                "pop {{r0-r3,r12,lr}}",
                "ldr r12, 1f",
                "2: ldr r12,[pc,r12]",
                "bx r12",
                "1: .word {original} - (2b + 8)",
                callback = sym $callback, original = sym $original,
            );
        }
    };
}

observe_native!(damage_begin, m1_damage_begin, DAMAGE_BEGIN_ORIGINAL,);
observe_native!(damage_end, m1_damage_end, DAMAGE_END_ORIGINAL, "mov r0,r4");
observe_native!(suctions_action, gu_suction_live_action, ACTION_ORIGINAL,);
observe_native!(back_before, m90_ride_before, BACK_BEFORE_ORIGINAL,);
observe_native!(back_after, m90_ride_after, BACK_AFTER_ORIGINAL, "mov r0,r4");
observe_native!(suctions_pending, gu_suction_live_pending, PENDING_ORIGINAL, "mov r0,r9", "mov r1,r8");
observe_native!(suctions_consumer, gu_suction_live_consumer, CONSUMER_ORIGINAL,);
observe_native!(suctions_guard, gu_suction_live_guard, GUARD_ORIGINAL, "mov r0,r4");
observe_native!(suctions_finish, gu_suction_live_finish, FINISH_ORIGINAL, "mov r0,r9");

// A claimed call returns its C result through the native caller's ABI.
macro_rules! claim_native {
    ($name:ident, $callback:ident, $original:ident) => {
        #[unsafe(naked)]
        unsafe extern "C" fn $name() {
            naked_asm!(
                "push {{r0-r3,r12,lr}}",
                "vpush {{d0-d7}}",
                "bl {callback}",
                "cmp r0,#0",
                "strne r0,[sp,#64]",
                "vpop {{d0-d7}}",
                "pop {{r0-r3,r12,lr}}",
                "bxne lr",
                "ldr r12, 1f",
                "2: ldr r12,[pc,r12]",
                "bx r12",
                "1: .word {original} - (2b + 8)",
                callback = sym $callback, original = sym $original,
            );
        }
    };
}

claim_native!(dispatch, m1_dispatch, DISPATCH_ORIGINAL);
claim_native!(effect_matrix, yama_fx_matrix, MATRIX_ORIGINAL);
claim_native!(recovery_floor, m1_preserve_recovery_height, FLOOR_ORIGINAL);
claim_native!(suctions_flight, gu_suction_flight_tick, FLIGHT_ORIGINAL);
claim_native!(suctions_blow, gu_suction_blow_tick, BLOW_ORIGINAL);
claim_native!(suctions_shape, m2_suction_shape, SHAPE_ORIGINAL);

macro_rules! branch_native {
    ($name:ident, $callback:ident, $original:ident, $resume:literal, $($setup:literal),* $(,)?) => {
        #[unsafe(naked)]
        unsafe extern "C" fn $name() {
            naked_asm!(
                "push {{r0-r3,r12,lr}}",
                "vpush {{d0-d7}}",
                "mrs r12,apsr",
                "push {{r11,r12}}",
                $($setup,)*
                "bl {callback}",
                "cmp r0,#0",
                "bne 3f",
                "pop {{r11,r12}}",
                "msr apsr_nzcvq,r12",
                "vpop {{d0-d7}}",
                "pop {{r0-r3,r12,lr}}",
                "ldr r12, 1f",
                "2: ldr r12,[pc,r12]",
                "bx r12",
                "3:",
                "pop {{r11,r12}}",
                "msr apsr_nzcvq,r12",
                "vpop {{d0-d7}}",
                "pop {{r0-r3,r12,lr}}",
                "ldr r12, 4f",
                "5: ldr r12,[pc,r12]",
                "push {{lr}}",
                "ldr lr, 6f",
                "add r12,r12,lr",
                "pop {{lr}}",
                "bx r12",
                "1: .word {original} - (2b + 8)",
                "4: .word {base} - (5b + 8)",
                "6: .word {resume}",
                callback = sym $callback, original = sym $original,
                base = sym yama_main, resume = const $resume,
            );
        }
    };
}

branch_native!(suctions_reaction, gu_suction_live_reaction, REACTION_ORIGINAL, 0x2efba8, "mov r0,r9", "mov r1,r6");
branch_native!(source_lifetime, m2_source_lifetime, LIFETIME_ORIGINAL, 0x1692b4, "mov r0,r4");

pub fn install() -> bool {
    let base = forge::mem::text_addr();
    type Detour = unsafe extern "C" fn();
    let hooks: &[(u32, u32, Detour, *mut *const c_void)] = &[
        (0x61b608, 0xe58400e0, tower_whole_record, &raw mut WHOLE_MAP_ORIGINAL),
        (0x61bacc, 0xe3500000, tower_map_layer, ptr::null_mut()),
        (0x61c394, 0xe584015c, tower_area_record, &raw mut AREA_MAP_ORIGINAL),
        (0x6a0d28, 0xe3031cff, tower_delivery_cat, ptr::null_mut()),
        (0xa3fac, 0xe92d4c70, rage_visual, &raw mut RAGE_ORIGINAL),
        (0xbd8b0, 0xe30b15f4, red_blood, &raw mut BLOOD_ORIGINAL),
        (0x171b74, 0xe5d60042, threat_171b74, &raw mut THREAT_171B74_ORIGINAL),
        (0x17420c, 0xe5960040, threat_17420c, &raw mut THREAT_17420C_ORIGINAL),
        (0x177780, 0xe5960040, threat_177780, &raw mut THREAT_177780_ORIGINAL),
        (0x4de1b8, 0xe1a00008, music_4de1bc, ptr::null_mut()),
        (0x4e4520, 0xe24b1004, music_4e4524, ptr::null_mut()),
        (0x4e5678, 0xe1a00004, music_4e567c, ptr::null_mut()),
        (0x4e5afc, 0xe1a00004, music_4e5b00, ptr::null_mut()),
        (0x4e656c, 0xe3a00001, default_music, &raw mut MUSIC_DEFAULT_ORIGINAL),
        (0xb6d734, 0xe3530000, music_sequence, ptr::null_mut()),
        (0x97de4, 0xed2d8b08, damage_begin, &raw mut DAMAGE_BEGIN_ORIGINAL),
        (0x9a838, 0xe30013ae, damage_end, &raw mut DAMAGE_END_ORIGINAL),
        (0x2ab678, 0xe1a04000, suctions_action, &raw mut ACTION_ORIGINAL),
        (0x2e847c, 0xe1a04000, back_before, &raw mut BACK_BEFORE_ORIGINAL),
        (0x2e895c, 0xe24bd018, back_after, &raw mut BACK_AFTER_ORIGINAL),
        (0x2e859c, 0xe5900000, back_ray_call, ptr::null_mut()),
        (0xae224, 0xe1a00005, back_bones_call, ptr::null_mut()),
        (0x2fde74, 0xe92d4070, unsafe { core::mem::transmute(bomb_create as *const ()) }, &raw mut BOMB_CREATE_ORIGINAL),
        (0x45fb3c, 0xe92d4010, unsafe { core::mem::transmute(bomb_update as *const ()) }, &raw mut BOMB_UPDATE_ORIGINAL),
        (0x15d82c, 0xe58d5000, reward_15d830, ptr::null_mut()),
        (0x381e5c, 0xe1a03005, reward_381e60, ptr::null_mut()),
        (0x382fd0, 0xe1a00004, reward_382fd4, ptr::null_mut()),
        (0x387af8, 0xe1a03007, reward_387afc, ptr::null_mut()),
        (0x506400, 0xe28d0008, reward_506404, ptr::null_mut()),
        (0xa6d3b4, 0xe92d4ff0, effect_matrix, &raw mut MATRIX_ORIGINAL),
        (0xa59fc, 0xe92d4070, dispatch as unsafe extern "C" fn(), &raw mut DISPATCH_ORIGINAL),
        (0xa5c40, 0xe92d4070, observe as unsafe extern "C" fn(), &raw mut OBSERVE_ORIGINAL),
        (0x94e2a4, 0xe92d47f0, unsafe { core::mem::transmute(bug_fk as *const ()) }, &raw mut FK_ORIGINAL),
        (0xbf340, 0xe92d4830, recovery_floor, &raw mut FLOOR_ORIGINAL),
        (0x16be98, 0xe1a00006, contact_call, ptr::null_mut()),
        (0x1796d0, 0xe5d60000, suctions_pending, &raw mut PENDING_ORIGINAL),
        (0x2ee508, 0xe92d4ff0, suctions_consumer, &raw mut CONSUMER_ORIGINAL),
        (0x2ef930, 0xe1d700f0, suctions_reaction, &raw mut REACTION_ORIGINAL),
        (0x2f0790, 0xe5940000, suctions_guard, &raw mut GUARD_ORIGINAL),
        (0x2efba8, 0xe30103c4, suctions_finish, &raw mut FINISH_ORIGINAL),
        (0x2bb164, 0xe92d48f0, suctions_flight, &raw mut FLIGHT_ORIGINAL),
        (0x2ba82c, 0xe92d48f0, suctions_blow, &raw mut BLOW_ORIGINAL),
        (0x16dddc, 0xe92d4800, suctions_shape, &raw mut SHAPE_ORIGINAL),
        (0x16929c, 0xed941a18, source_lifetime, &raw mut LIFETIME_ORIGINAL),
    ];
    // These wrappers skip the second displaced instruction themselves.
    let displaced = [
        (0x61b60c, 0xe3a03000),
        (0x61bad0, 0xda000043),
        (0x61c398, 0xe28d9020),
        (0x6a0d2c, 0xe6af0070),
        (0x16be9c, 0xeb003317),
        (0x2e85a0, 0xebfa64e1),
        (0xae228, 0xebffe7c2),
        (0x15d830, 0xeb089239),
        (0x381e60, 0xeb0000ad),
        (0x382fd4, 0xebfffc50),
        (0x387afc, 0xebffe986),
        (0x506404, 0xebf9ef44),
        (0x4de1bc, 0xeb001fc4),
        (0x4e4524, 0xeb0006ea),
        (0x4e567c, 0xeb000294),
        (0x4e5b00, 0xeb000173),
        (0xb6d738, 0x0a00000c),
    ];
    for (offset, expected) in hooks.iter().map(|&(offset, expected, _, _)| (offset, expected)).chain(displaced) {
        let word = unsafe { ((base + offset) as *const u32).read() };
        if word != expected {
            forge::log::prelude::error!("yama-tsukami: GU entry {offset:x} has instruction {word:x}");
            return false;
        }
    }
    unsafe { yama_native_init(base) };
    for &(offset, _, replacement, original) in hooks {
        unsafe {
            forge::sys::hook::forge_hook_create(
                (base + offset) as *const c_void,
                replacement as *const c_void,
                original,
            );
        }
        if !original.is_null() && unsafe { (*original).is_null() } {
            forge::log::prelude::error!("yama-tsukami: missing continuation at {offset:x}");
            return false;
        }
    }
    true
}
