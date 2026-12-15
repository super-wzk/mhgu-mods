use core::{
    arch::naked_asm,
    ffi::c_void,
    ptr,
    sync::atomic::{AtomicU32, Ordering},
};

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
    fn m90_ground_collect(
        scene: u32,
        hunter: u32,
        position: u32,
        previous: u32,
        area: u32,
        height: u32,
        hit: u32,
        attributes: u32,
        a8: u32,
        a9: u32,
    ) -> u32;
    fn m90_source_ground(
        hunter: u32,
        height: *mut f32,
        hit: *mut c_void,
        attributes: *mut c_void,
        native_hit: i32,
    ) -> i32;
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
    pub fn yama_bgm_quest() -> u32;
    pub fn m1_action_request(actor: u32, group: u8, slot: u8) -> u32;
    pub fn m1_retire_all();
}

const RVA_COMMON_LARGE_VT: u32 = 0x1734d44;
const RVA_COMMON_DTOR_0: u32 = 0x0c9d98;
const RVA_COMMON_DTOR_1: u32 = 0x0c9e80;
const RVA_COMMON_SLOT125: u32 = 0x06d6f4;
const RVA_COMMON_SLOT264: u32 = 0x0ac6c4;

static mut DISPATCH_ORIGINAL: *const c_void = ptr::null();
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

unsafe extern "C" fn slot_125(actor: u32) {
    unsafe {
        if m1_death_dispatch(actor) == 0 {
            m1_observe(actor);
        }
    }
}

unsafe extern "C" fn dispatch_or_observe(actor: u32, transition: u32) -> u32 {
    unsafe {
        let claimed = m1_dispatch(actor, transition);
        if claimed == 0 {
            m1_observe(actor);
        }
        claimed
    }
}

unsafe extern "C" fn destroy_0(actor: u32) -> i32 {
    unsafe {
        super::TOWER_MUSIC.release();
        m1_destroying(actor);
        let original: unsafe extern "C" fn(u32) -> i32 =
            core::mem::transmute(yama_main + RVA_COMMON_DTOR_0);
        original(actor)
    }
}

unsafe extern "C" fn destroy_1(actor: u32) {
    unsafe {
        super::TOWER_MUSIC.release();
        m1_destroying(actor);
        let original: unsafe extern "C" fn(u32) =
            core::mem::transmute(yama_main + RVA_COMMON_DTOR_1);
        original(actor);
    }
}

unsafe extern "C" fn corpse(actor: u32) -> u32 {
    unsafe { m2_death_corpse(actor, core::mem::transmute(CORPSE_ORIGINAL)) }
}

pub unsafe fn created(actor: u32) -> bool {
    let base = forge::mem::text_addr();
    let parent = (base + RVA_COMMON_LARGE_VT) as *const u32;
    let table = unsafe { (actor as *const *mut u32).read() };
    if table.is_null()
        || table as u32 == parent as u32
        || unsafe { table.add(5).read() == parent.add(5).read() }
    {
        forge::log::prelude::error!("yama-tsukami: CommonLarge cloned vtable check failed");
        return false;
    }
    let dtor0 = destroy_0 as *const () as u32;
    let dtor1 = destroy_1 as *const () as u32;
    let slot125_fn = slot_125 as *const () as u32;
    let corpse_fn = corpse as *const () as u32;
    let cur0 = unsafe { table.add(0).read() };
    let cur1 = unsafe { table.add(1).read() };
    let cur125 = unsafe { table.add(125).read() };
    let cur264 = unsafe { table.add(264).read() };
    let exp0 = base + RVA_COMMON_DTOR_0;
    let exp1 = base + RVA_COMMON_DTOR_1;
    let exp125 = base + RVA_COMMON_SLOT125;
    let exp264 = base + RVA_COMMON_SLOT264;
    if (cur0 != exp0 && cur0 != dtor0)
        || (cur1 != exp1 && cur1 != dtor1)
        || (cur125 != exp125 && cur125 != slot125_fn)
        || (cur264 != exp264 && cur264 != corpse_fn)
    {
        forge::log::prelude::error!(
            "yama-tsukami: unexpected CommonLarge slots s0={cur0:x} s1={cur1:x} s125={cur125:x} s264={cur264:x}"
        );
        return false;
    }
    unsafe {
        CORPSE_ORIGINAL = exp264;
        if cur0 != dtor0 {
            AtomicU32::from_ptr(table.add(0)).store(dtor0, Ordering::Release);
        }
        if cur1 != dtor1 {
            AtomicU32::from_ptr(table.add(1)).store(dtor1, Ordering::Release);
        }
        if cur125 != slot125_fn {
            AtomicU32::from_ptr(table.add(125)).store(slot125_fn, Ordering::Release);
        }
        if cur264 != corpse_fn {
            AtomicU32::from_ptr(table.add(264)).store(corpse_fn, Ordering::Release);
        }
        m1_created(actor);
    }
    true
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

unsafe extern "C" fn before_contact(
    manager: u32,
    slot: u32,
    hunter: u32,
    point: u32,
    from: u32,
    to: u32,
) -> u32 {
    unsafe {
        gu_suction_live_contact(manager, slot, hunter, point);
        let original: unsafe extern "C" fn(u32, u32, u32, u32, u32, u32) -> u32 =
            core::mem::transmute(yama_main + 0x178b00);
        original(manager, slot, hunter, point, from, to)
    }
}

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
    back_ray_call,
    m90_ground_owned,
    m90_ground_collect,
    0x18192c,
    0x2e85a4,
    "ldr r0,[r0]",
    "mov r0,r1"
);

// Private cross-plugin ABIs published by Shen (em019-02). Only resident code is shared.
const BONES_V1: &core::ffi::CStr = c"em019::AfterBonesV1";
const BONES_TAG: u32 = u32::from_le_bytes(*b"EB01");
type AfterBones = unsafe extern "C" fn(u32);
#[repr(C)]
struct BonesV1 {
    attach: unsafe extern "C" fn(AfterBones) -> u32,
}

const PART_DAMAGE_V1: &core::ffi::CStr = c"em019::PartDamageV1";
const PART_DAMAGE_TAG: u32 = u32::from_le_bytes(*b"EP01");
type PartDamageObserver = unsafe extern "C" fn(*const u32, i32);
#[repr(C)]
struct PartDamageV1 {
    size: u32,
    version: u32,
    attach: unsafe extern "C" fn(PartDamageObserver) -> u32,
}

const BACK_RAY_V1: &core::ffi::CStr = c"em019::BackRayV1";
const BACK_RAY_TAG: u32 = u32::from_le_bytes(*b"EG01");
type BackRayObserver = unsafe extern "C" fn(u32, *mut f32, *mut c_void, *mut c_void, i32) -> i32;
#[repr(C)]
struct BackRayV1 {
    size: u32,
    version: u32,
    attach: unsafe extern "C" fn(BackRayObserver) -> u32,
}

const BACK_GROUND_V1: &core::ffi::CStr = c"em019::BackGroundV1";
const BACK_GROUND_TAG: u32 = u32::from_le_bytes(*b"EC01");
type BackGroundCallback = unsafe extern "C" fn(u32);
#[repr(C)]
struct BackGroundV1 {
    size: u32,
    version: u32,
    attach: unsafe extern "C" fn(BackGroundCallback, BackGroundCallback) -> u32,
}

const DAMAGE_END_V1: &core::ffi::CStr = c"em019::DamageEndV1";
const DAMAGE_END_TAG: u32 = u32::from_le_bytes(*b"ED01");
type DamageEndObserver = unsafe extern "C" fn(u32);
#[repr(C)]
struct DamageEndV1 {
    size: u32,
    version: u32,
    attach: unsafe extern "C" fn(DamageEndObserver) -> u32,
}

unsafe extern "C" fn shared_after_bones(actor: u32) {
    unsafe {
        if m90_back_bones_owned(actor) != 0 {
            m90_back_after_bones(actor);
        }
    }
}

unsafe extern "C" fn after_bones(actor: u32) {
    unsafe {
        let native: unsafe extern "C" fn(u32) = core::mem::transmute(yama_main + 0xa8138);
        native(actor);
        m90_back_after_bones(actor);
    }
}
scoped_arm_call!(
    back_bones_call,
    m90_back_bones_owned,
    after_bones,
    0xa8138,
    0xae22c,
    "mov r0,r5"
);

unsafe extern "C" fn bomb_create(hunter: u32, mode: u32) -> u32 {
    unsafe {
        let native: unsafe extern "C" fn(u32, u32) -> u32 =
            core::mem::transmute(BOMB_CREATE_ORIGINAL);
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

// Game-thread-only default BGM selector at 0x4E656C (inside SDK's 0x4E60D4).
// On success finish the native epilogue here, bypassing the bank-1 store.
#[unsafe(naked)]
unsafe extern "C" fn default_music() {
    naked_asm!(
        "push {{r0-r3,r12,lr}}",
        "vpush {{d0-d7}}",
        "mov r0,r4",
        "bl {select}",
        "cmp r0,#0",
        "vpop {{d0-d7}}",
        "pop {{r0-r3,r12,lr}}",
        "beq 3f",
        "mov r0,#4",
        "strb r0,[r5]",
        "movw r1,#0x9e1",
        "str r1,[r8]",
        "mov r0,#1",
        "pop {{r4-r8,pc}}",
        "3: ldr r12, 1f",
        "2: ldr r12,[pc,r12]",
        "bx r12",
        "1: .word {original} - (2b + 8)",
        select = sym super::yama_default_bgm_select,
        original = sym MUSIC_DEFAULT_ORIGINAL,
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
        choose = sym yama_map_layer,
        base = sym yama_main,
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
                callback = sym $callback,
                original = sym $original,
            );
        }
    };
}
return_zero_if_claimed!(rage_visual, m86_host_rage_visual, RAGE_ORIGINAL);
return_zero_if_claimed!(red_blood, m1_red_blood, BLOOD_ORIGINAL);

// Standalone threat observers (omitted when Shen's PartDamageV1 is attached).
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
    threat_171b74,
    THREAT_171B74_ORIGINAL,
    0x171b70,
    "str r4,[sp]",
    "ldrb r12,[r11,#8]",
    "str r12,[sp,#4]",
    "str r5,[sp,#8]",
    "str r9,[sp,#12]",
);
threat_return!(
    threat_17420c,
    THREAT_17420C_ORIGINAL,
    0x174208,
    "str r9,[sp]",
    "ldrb r12,[r11,#8]",
    "str r12,[sp,#4]",
    "str r5,[sp,#8]",
    "str r7,[sp,#12]",
);
threat_return!(
    threat_177780,
    THREAT_177780_ORIGINAL,
    0x17777c,
    "str r5,[sp]",
    "ldr r12,[sp,#320]",
    "ldrb r12,[r12,#8]",
    "str r12,[sp,#4]",
    "str r11,[sp,#8]",
    "ldr r12,[sp,#176]",
    "str r12,[sp,#12]",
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
                callback = sym $callback,
                original = sym $original,
            );
        }
    };
}

observe_native!(damage_begin, m1_damage_begin, DAMAGE_BEGIN_ORIGINAL,);
observe_native!(damage_end, m1_damage_end, DAMAGE_END_ORIGINAL, "mov r0,r4");
observe_native!(suctions_action, gu_suction_live_action, ACTION_ORIGINAL,);
observe_native!(back_before, m90_ride_before, BACK_BEFORE_ORIGINAL,);
observe_native!(back_after, m90_ride_after, BACK_AFTER_ORIGINAL, "mov r0,r4");
observe_native!(
    suctions_pending,
    gu_suction_live_pending,
    PENDING_ORIGINAL,
    "mov r0,r9",
    "mov r1,r8"
);
observe_native!(suctions_consumer, gu_suction_live_consumer, CONSUMER_ORIGINAL,);
observe_native!(suctions_guard, gu_suction_live_guard, GUARD_ORIGINAL, "mov r0,r4");
observe_native!(suctions_finish, gu_suction_live_finish, FINISH_ORIGINAL, "mov r0,r9");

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
                callback = sym $callback,
                original = sym $original,
            );
        }
    };
}

claim_native!(dispatch, dispatch_or_observe, DISPATCH_ORIGINAL);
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
                callback = sym $callback,
                original = sym $original,
                base = sym yama_main,
                resume = const $resume,
            );
        }
    };
}

branch_native!(
    suctions_reaction,
    gu_suction_live_reaction,
    REACTION_ORIGINAL,
    0x2efba8,
    "mov r0,r9",
    "mov r1,r6"
);
branch_native!(
    source_lifetime,
    m2_source_lifetime,
    LIFETIME_ORIGINAL,
    0x1692b4,
    "mov r0,r4"
);

pub struct InstallSummary {
    pub installed_hooks: usize,
    pub shared_bones: bool,
    pub shared_part_damage: bool,
    pub shared_back_ray: bool,
    pub shared_back_ground: bool,
    pub shared_damage_end: bool,
}

pub fn install() -> Option<InstallSummary> {
    let base = forge::mem::text_addr();
    unsafe { yama_native_init(base) };

    // Discover Shen's optional shared services (combined mode vs standalone mode).
    let shared_bones = match unsafe {
        mhgu_sdk::service::find_on_game_thread::<BonesV1>(BONES_V1, BONES_TAG)
    } {
        Some(provider) => {
            if unsafe { (provider.attach)(shared_after_bones) } != 1 {
                forge::log::prelude::error!("yama-tsukami: AfterBonesV1 registration rejected");
                return None;
            }
            forge::log::prelude::info!("em019: AfterBonesV1 attached, AE224 omitted");
            true
        }
        None => false,
    };

    let shared_part_damage = match unsafe {
        mhgu_sdk::service::find_on_game_thread::<PartDamageV1>(PART_DAMAGE_V1, PART_DAMAGE_TAG)
    } {
        Some(provider) => {
            if provider.size < core::mem::size_of::<PartDamageV1>() as u32
                || provider.version != 1
                || unsafe { (provider.attach)(m2_threat_contact) } != 1
            {
                forge::log::prelude::error!("yama-tsukami: PartDamageV1 registration rejected");
                return None;
            }
            forge::log::prelude::info!(
                "em019: PartDamageV1 attached, 171B74/17420C/177780 omitted"
            );
            true
        }
        None => false,
    };

    let shared_back_ray = match unsafe {
        mhgu_sdk::service::find_on_game_thread::<BackRayV1>(BACK_RAY_V1, BACK_RAY_TAG)
    } {
        Some(provider) => {
            if provider.size < core::mem::size_of::<BackRayV1>() as u32
                || provider.version != 1
                || unsafe { (provider.attach)(m90_source_ground) } != 1
            {
                forge::log::prelude::error!("yama-tsukami: BackRayV1 registration rejected");
                return None;
            }
            forge::log::prelude::info!("em019: BackRayV1 attached, 2E859C omitted");
            true
        }
        None => false,
    };

    let shared_back_ground = match unsafe {
        mhgu_sdk::service::find_on_game_thread::<BackGroundV1>(BACK_GROUND_V1, BACK_GROUND_TAG)
    } {
        Some(provider) => {
            if provider.size < core::mem::size_of::<BackGroundV1>() as u32
                || provider.version != 1
                || unsafe { (provider.attach)(m90_ride_before, m90_ride_after) } != 1
            {
                forge::log::prelude::error!("yama-tsukami: BackGroundV1 registration rejected");
                return None;
            }
            forge::log::prelude::info!("em019: BackGroundV1 attached, 2E847C/2E895C omitted");
            true
        }
        None => false,
    };

    let shared_damage_end = match unsafe {
        mhgu_sdk::service::find_on_game_thread::<DamageEndV1>(DAMAGE_END_V1, DAMAGE_END_TAG)
    } {
        Some(provider) => {
            if provider.size < core::mem::size_of::<DamageEndV1>() as u32
                || provider.version != 1
                || unsafe { (provider.attach)(m1_damage_end) } != 1
            {
                forge::log::prelude::error!("yama-tsukami: DamageEndV1 registration rejected");
                return None;
            }
            forge::log::prelude::info!("em019: DamageEndV1 attached, 9A838 omitted");
            true
        }
        None => false,
    };

    type Detour = unsafe extern "C" fn();
    let hooks: &[(u32, u32, Detour, *mut *const c_void, bool)] = &[
        // 25 always-installed hooks (down from 43 in baseline 23; 0xA5C40 -> private slot 125, 0x38211C -> static REM)
        (0x61b608, 0xe58400e0, tower_whole_record, &raw mut WHOLE_MAP_ORIGINAL, false),
        (0x61bacc, 0xe3500000, tower_map_layer, ptr::null_mut(), false),
        (0x61c394, 0xe584015c, tower_area_record, &raw mut AREA_MAP_ORIGINAL, false),
        (0x6a0d28, 0xe3031cff, tower_delivery_cat, ptr::null_mut(), false),
        (0xa3fac, 0xe92d4c70, rage_visual, &raw mut RAGE_ORIGINAL, false),
        (0xbd8b0, 0xe30b15f4, red_blood, &raw mut BLOOD_ORIGINAL, false),
        (0x4e656c, 0xe3a00001, default_music, &raw mut MUSIC_DEFAULT_ORIGINAL, false),
        (0x97de4, 0xed2d8b08, damage_begin, &raw mut DAMAGE_BEGIN_ORIGINAL, false),
        (0x2ab678, 0xe1a04000, suctions_action, &raw mut ACTION_ORIGINAL, false),
        (
            0x2fde74,
            0xe92d4070,
            unsafe { core::mem::transmute(bomb_create as *const ()) },
            &raw mut BOMB_CREATE_ORIGINAL,
            false,
        ),
        (
            0x45fb3c,
            0xe92d4010,
            unsafe { core::mem::transmute(bomb_update as *const ()) },
            &raw mut BOMB_UPDATE_ORIGINAL,
            false,
        ),
        (0xa6d3b4, 0xe92d4ff0, effect_matrix, &raw mut MATRIX_ORIGINAL, false),
        (0xa59fc, 0xe92d4070, dispatch, &raw mut DISPATCH_ORIGINAL, false),
        (
            0x94e2a4,
            0xe92d47f0,
            unsafe { core::mem::transmute(bug_fk as *const ()) },
            &raw mut FK_ORIGINAL,
            false,
        ),
        (0xbf340, 0xe92d4830, recovery_floor, &raw mut FLOOR_ORIGINAL, false),
        (0x16be98, 0xe1a00006, contact_call, ptr::null_mut(), false),
        (0x1796d0, 0xe5d60000, suctions_pending, &raw mut PENDING_ORIGINAL, false),
        (0x2ee508, 0xe92d4ff0, suctions_consumer, &raw mut CONSUMER_ORIGINAL, false),
        (0x2ef930, 0xe1d700f0, suctions_reaction, &raw mut REACTION_ORIGINAL, false),
        (0x2f0790, 0xe5940000, suctions_guard, &raw mut GUARD_ORIGINAL, false),
        (0x2efba8, 0xe30103c4, suctions_finish, &raw mut FINISH_ORIGINAL, false),
        (0x2bb164, 0xe92d48f0, suctions_flight, &raw mut FLIGHT_ORIGINAL, false),
        (0x2ba82c, 0xe92d48f0, suctions_blow, &raw mut BLOW_ORIGINAL, false),
        (0x16dddc, 0xe92d4800, suctions_shape, &raw mut SHAPE_ORIGINAL, false),
        (0x16929c, 0xed941a18, source_lifetime, &raw mut LIFETIME_ORIGINAL, false),
        // 8 standalone-only hooks (omitted when Shen's shared services are attached)
        (0x9a838, 0xe30013ae, damage_end, &raw mut DAMAGE_END_ORIGINAL, shared_damage_end),
        (0x2e847c, 0xe1a04000, back_before, &raw mut BACK_BEFORE_ORIGINAL, shared_back_ground),
        (0x2e895c, 0xe24bd018, back_after, &raw mut BACK_AFTER_ORIGINAL, shared_back_ground),
        (0xae224, 0xe1a00005, back_bones_call, ptr::null_mut(), shared_bones),
        (0x2e859c, 0xe5900000, back_ray_call, ptr::null_mut(), shared_back_ray),
        (0x171b74, 0xe5d60042, threat_171b74, &raw mut THREAT_171B74_ORIGINAL, shared_part_damage),
        (0x17420c, 0xe5960040, threat_17420c, &raw mut THREAT_17420C_ORIGINAL, shared_part_damage),
        (0x177780, 0xe5960040, threat_177780, &raw mut THREAT_177780_ORIGINAL, shared_part_damage),
    ];

    // Second displaced instruction checks (only for active hooks).
    let displaced: &[(u32, u32, bool)] = &[
        (0x61b60c, 0xe3a03000, false),
        (0x61bad0, 0xda000043, false),
        (0x61c398, 0xe28d9020, false),
        (0x6a0d2c, 0xe6af0070, false),
        (0x16be9c, 0xeb003317, false),
        (0x2e85a0, 0xebfa64e1, shared_back_ray),
        (0xae228, 0xebffe7c2, shared_bones),
    ];

    for (offset, expected, omit) in hooks
        .iter()
        .map(|&(o, e, _, _, skip)| (o, e, skip))
        .chain(displaced.iter().copied())
    {
        if omit {
            continue;
        }
        let word = unsafe { ((base + offset) as *const u32).read() };
        if word != expected {
            forge::log::prelude::error!(
                "yama-tsukami: GU entry {offset:x} has instruction {word:x} (expected {expected:x})"
            );
            return None;
        }
    }

    let mut installed_hooks = 0usize;
    for &(offset, _, replacement, original, omit) in hooks {
        if omit {
            continue;
        }
        unsafe {
            forge::sys::hook::forge_hook_create(
                (base + offset) as *const c_void,
                replacement as *const c_void,
                original,
            );
        }
        if !original.is_null() && unsafe { (*original).is_null() } {
            forge::log::prelude::error!("yama-tsukami: missing continuation at {offset:x}");
            return None;
        }
        installed_hooks += 1;
    }

    Some(InstallSummary {
        installed_hooks,
        shared_bones,
        shared_part_damage,
        shared_back_ray,
        shared_back_ground,
        shared_damage_end,
    })
}
