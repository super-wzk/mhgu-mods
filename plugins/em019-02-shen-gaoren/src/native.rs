use core::ffi::c_void;

unsafe extern "C" {
    fn shen_sdk_init(base: u32);
    fn shen_sdk_set_motion_hook(motion: *const c_void);
    fn shen_sdk_set_back_hooks(
        ground: *const c_void,
        ray: *const c_void,
        bomb: *const c_void,
    );
    fn shen_sdk_set_camera_hooks(update: *const c_void, reset: *const c_void);
    fn shen_sdk_motion_entry();
    fn shen_sdk_part_171b70();
    fn shen_sdk_part_1733b8();
    fn shen_sdk_part_174208();
    fn shen_sdk_part_175300();
    fn shen_sdk_part_17777c();
    fn shen_sdk_reaction_entry();
    fn shen51_bones_exit();
    fn shen_back_ground_entry();
    fn shen_sdk_back_ray();
    fn shen_sdk_back_bomb();
    fn shen_sdk_camera_update();
    fn shen_sdk_camera_reset();
    fn shen_sdk_timeout_entry();
    fn shen_hp_hit_entry();
    fn shen_hp_poison_entry();
    fn shen_body_damage_entry();
    fn shen_foot_result_entry();
    fn shen_map_overview();
    fn shen_map_detail();
    fn shen_facility_init_tramp();
    fn shen_facility_tick_tramp();
    fn shen_facility_spear_resource_tramp();
    fn shen_facility_ballista_a_tramp();
    fn shen_facility_ballista_b_tramp();
    fn shen_facility_spawn_tramp();
    fn shen_facility_camera_tramp();
    fn shen_facility_duration_tramp();
    fn shen_facility_cooldown_tramp();
    fn shen_facility_ready_tramp();
    fn shen_facility_flags_get_tramp();
    fn shen_facility_flags_register_tramp();
    fn shen_facility_flags_spawn_tramp();
    fn shen_castle_hud_entry();
    fn shen_castle_rows_entry();
    fn shen_castle_detail_entry();
    fn shen_castle_items_entry();
    fn shen_body_query_push();
    fn shen_body_query_hurt();
    fn shen_body_query_contact();
    fn shen_fx_submit_first();
    fn shen_fx_submit_second();
    pub fn shen_sdk_created(actor: u32) -> i32;
    pub fn shen_sdk_on_spawn(actor: u32, set_id: u32, revision: u32);
    pub fn shen_sdk_action_request(actor: u32, group: u8, slot: u8) -> u32;
    pub fn shen_sdk_retire_if_absent(active_actor: u32);
}

// 38 Forge hooks (removed 6 vs baseline 23: 0x82538, 0xdc3900, 0xdb997c, 0xdb70e0, 0xa19f8 -> private slots; 0x38211c -> static REM)
const SITES: [(u32, u32, unsafe extern "C" fn()); 38] = [
    (0x951168, 0xe92d4830, shen_sdk_motion_entry),
    (0x9a844, 0xe19010b1, shen_sdk_reaction_entry),
    (0xae22c, 0xe1a00005, shen51_bones_exit),
    (0x2e846c, 0xe92d4df0, shen_back_ground_entry),
    (0x18192c, 0xe92d41f0, shen_sdk_back_ray),
    (0x2a86b4, 0xe92d48f0, shen_sdk_back_bomb),
    (0x1de34, 0xe92d4070, shen_sdk_camera_update),
    (0x1e954, 0xe92d4070, shen_sdk_camera_reset),
    (0x3a0660, 0xe3a00001, shen_sdk_timeout_entry),
    (0x98c34, 0xe3510000, shen_hp_hit_entry),
    (0x98b5c, 0xe5d101a8, shen_hp_poison_entry),
    (0x98138, 0xe59a5000, shen_body_damage_entry),
    (0x179738, 0xe59d1044, shen_foot_result_entry),
    (0x492ab0, 0xe240000a, shen_facility_spear_resource_tramp),
    (0x4940e0, 0xe2400009, shen_facility_ballista_a_tramp),
    (0x4941e8, 0xe2400009, shen_facility_ballista_b_tramp),
    (0x502518, 0x8a00011d, shen_facility_spawn_tramp),
    (0x503ab4, 0xe240100a, shen_facility_camera_tramp),
    (0x503b68, 0xe3000000, shen_facility_duration_tramp),
    (0x504018, 0xe3081889, shen_facility_cooldown_tramp),
    (0x5040c0, 0xe3110002, shen_facility_ready_tramp),
    (0x502490, 0xe1d000b0, shen_facility_flags_get_tramp),
    (0x4febc0, 0xe1d050b0, shen_facility_flags_register_tramp),
    (0x502618, 0xe58d1004, shen_facility_flags_spawn_tramp),
    (0x3ae930, 0xe1a00001, shen_castle_hud_entry),
    (0x57ad90, 0xe1a04000, shen_castle_rows_entry),
    (0x61537c, 0xe5970000, shen_castle_detail_entry),
    (0x6242d4, 0xe59f0128, shen_castle_items_entry),
    // Keep the original BL/BLX sites and their link addresses.
    (0x16c310, 0xe5902370, shen_body_query_push),
    (0x17d084, 0xe5902370, shen_body_query_hurt),
    (0x17eb20, 0xe5902370, shen_body_query_contact),
    (0xa95d04, 0xe58d0004, shen_fx_submit_first),
    (0xa96f9c, 0xe58d0004, shen_fx_submit_second),
    // Replay the argument move and call the live GU damage entry. SDK owns that entry.
    (0x171b6c, 0xe1a03009, shen_sdk_part_171b70),
    (0x1733b4, 0xe1a0300b, shen_sdk_part_1733b8),
    (0x174204, 0xe1a03007, shen_sdk_part_174208),
    (0x1752fc, 0xe1a0300b, shen_sdk_part_175300),
    (0x177778, 0xe1a00005, shen_sdk_part_17777c),
];

// The second displaced instruction at each hit site is the stock BL.
const PART_CALLS: [(u32, u32); 5] = [
    (0x171b70, 0xebfcaee0),
    (0x1733b8, 0xebfca8ce),
    (0x174208, 0xebfca53a),
    (0x175300, 0xebfca0fc),
    (0x17777c, 0xebfc97dd),
];

// Guard against reverse load order where Yama already installed standalone callers.
const SHARED_CALLSITE_GUARDS: [(u32, u32); 5] = [
    (0xae224, 0xe1a00005),
    (0x2e859c, 0xe5900000),
    (0x2e847c, 0xe1a04000),
    (0x2e895c, 0xe24bd018),
    (0x9a838, 0xe30013ae),
];

fn requires_original(site: u32) -> bool {
    matches!(
        site,
        0x951168 | 0x2e846c | 0x18192c | 0x2a86b4 | 0x1de34 | 0x1e954
    )
}

// The map carrier's init and tick are single-instruction branch leaves.
const VIRTUAL_SITES: [(u32, u32, unsafe extern "C" fn()); 4] = [
    (0x1774de4, 0x61bde8, shen_map_overview),
    (0x1775560, 0x61cacc, shen_map_detail),
    (0x172f2e8, 0x21a4, shen_facility_init_tramp),
    (0x172f2ec, 0x21ac, shen_facility_tick_tramp),
];

pub fn install() -> bool {
    let base = forge::mem::text_addr();
    for (site, expected, _) in SITES {
        let word = unsafe { ((base + site) as *const u32).read() };
        let second = match site {
            0xae22c => Some(0xeb005183),
            0x502518 => Some(0xe1a01101),
            0x502618 => Some(0x0a00001f),
            _ => None,
        };
        if word != expected || second.is_some_and(|v| unsafe { ((base + site + 4) as *const u32).read() != v }) {
            forge::log::prelude::error!("shen-gaoren: GU entry {site:x} has instruction {word:x}");
            return false;
        }
    }
    for (site, expected) in PART_CALLS {
        let word = unsafe { ((base + site) as *const u32).read() };
        let second = match site {
            0x502518 => Some(0xe1a01101),
            0x502618 => Some(0x0a00001f),
            _ => None,
        };
        if word != expected || second.is_some_and(|v| unsafe { ((base + site + 4) as *const u32).read() != v }) {
            forge::log::prelude::error!("shen-gaoren: GU damage call {site:x} has instruction {word:x}");
            return false;
        }
    }
    for (site, expected) in SHARED_CALLSITE_GUARDS {
        let word = unsafe { ((base + site) as *const u32).read() };
        let second = match site {
            0x502518 => Some(0xe1a01101),
            0x502618 => Some(0x0a00001f),
            _ => None,
        };
        if word != expected || second.is_some_and(|v| unsafe { ((base + site + 4) as *const u32).read() != v }) {
            forge::log::prelude::error!(
                "shen-gaoren: shared callsite {site:x} already patched ({word:x}); ensure em019-02 loads before em019-03"
            );
            return false;
        }
    }
    for (slot, target, _) in VIRTUAL_SITES {
        let actual = unsafe { ((base + slot) as *const u32).read() };
        if actual != base + target {
            forge::log::prelude::error!("shen-gaoren: GU virtual slot {slot:x} points to {actual:x}");
            return false;
        }
    }
    let mut motion_orig = core::ptr::null();
    let mut ground_orig = core::ptr::null();
    let mut ray_orig = core::ptr::null();
    let mut bomb_orig = core::ptr::null();
    let mut cam_update_orig = core::ptr::null();
    let mut cam_reset_orig = core::ptr::null();

    for (site, _, detour) in SITES {
        let mut original = core::ptr::null();
        let installed = unsafe {
            forge::sys::hook::forge_hook_create(
                (base + site) as *const c_void,
                detour as *const c_void,
                if site == 0xae22c {core::ptr::null_mut()} else {&mut original},
            )
        };
        if site==0xae22c && (installed.target as u32 != base+site || installed.detour != detour as *const c_void){return false}
        if original.is_null() && requires_original(site) {
            forge::log::prelude::error!("shen-gaoren: missing continuation for {site:x}");
            return false;
        }
        match site {
            0x951168 => motion_orig = original,
            0x2e846c => ground_orig = original,
            0x18192c => ray_orig = original,
            0x2a86b4 => bomb_orig = original,
            0x1de34 => cam_update_orig = original,
            0x1e954 => cam_reset_orig = original,
            _ => {}
        }
    }
    unsafe {
        shen_sdk_set_motion_hook(motion_orig);
        shen_sdk_set_back_hooks(ground_orig, ray_orig, bomb_orig);
        shen_sdk_set_camera_hooks(cam_update_orig, cam_reset_orig);
        shen_sdk_init(base);
    }
    for (slot, _, detour) in VIRTUAL_SITES {
        let address = base + slot;
        let replacement = detour as u32;
        let patch = unsafe {
            forge::sys::patch::forge_patch_create(address, (&raw const replacement).cast(), 4, true)
        };
        if !patch.enabled || unsafe { (address as *const u32).read_volatile() } != replacement {
            forge::log::prelude::error!("shen-gaoren: cannot redirect GU virtual slot {slot:x}");
            return false;
        }
    }
    true
}

// GU enemy_update. The original BL at AE228 has returned. Preserve the
// caller's argument bank through observer dispatch, then replay MOV and
// branch to C2844 with the original LR. No call back into A8138.
core::arch::global_asm!(r#"
.syntax unified
.arm
.text
.balign 4
.global shen51_bones_exit
.hidden shen51_bones_exit
.type shen51_bones_exit,%function
shen51_bones_exit:
 push {r0-r3,ip,lr}
 vpush {d0-d7}
 mov r0,r5
 bl shen51_after_bones
 vpop {d0-d7}
 str r0,[sp,#20]
 pop {r0-r3,ip,lr}
 movw ip,#0x4610
 movt ip,#1
 add ip,lr,ip
 mov r0,r5
 bx ip
.size shen51_bones_exit,.-shen51_bones_exit
"#,options(raw));
