use core::ffi::c_void;

unsafe extern "C" {
    fn shen_sdk_init(base: u32);
    fn shen_sdk_set_hooks(think: *const c_void, action: *const c_void, motion: *const c_void);
    fn shen_sdk_set_combat_hooks(part: *const c_void, visual: *const c_void, destroy: *const c_void);
    fn shen_sdk_set_back_hooks(bones: *const c_void, ground: *const c_void, ray: *const c_void, bomb: *const c_void);
    fn shen_sdk_set_camera_hooks(update: *const c_void, reset: *const c_void);
    fn shen_sdk_set_music_hooks(select: *const c_void, sequence: *const c_void);
    fn shen_sdk_think();
    fn shen_sdk_action();
    fn shen_sdk_motion_entry();
    fn shen_sdk_part_entry();
    fn shen_sdk_visual();
    fn shen_sdk_destroy();
    fn shen_sdk_destroy_tail();
    fn shen_sdk_reaction_entry();
    fn shen_sdk_back_bones();
    fn shen_back_ground_entry();
    fn shen_sdk_back_ray();
    fn shen_sdk_back_bomb();
    fn shen_sdk_camera_update();
    fn shen_sdk_camera_reset();
    fn shen_sdk_timeout_entry();
    fn shen_sdk_corpse_entry();
    fn shen_music_select();
    fn shen_music_sequence();
    fn shen_hp_hit_entry();
    fn shen_hp_poison_entry();
    fn shen_body_damage_entry();
    fn shen_foot_result_entry();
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
    fn shen_sdk_reward();
    fn shen_body_query_push();
    fn shen_body_query_hurt();
    fn shen_body_query_contact();
    fn shen_fx_submit_first();
    fn shen_fx_submit_second();
    fn shen_sdk_set_reward_hook(original: *const c_void);
    pub fn shen_sdk_created(actor: u32);
}

const SITES: [(u32, u32, unsafe extern "C" fn()); 37] = [
    (0x82538, 0xe92d4830, shen_sdk_think),
    (0xdc3900, 0xe92d4010, shen_sdk_action),
    (0x951168, 0xe92d4830, shen_sdk_motion_entry),
    (0x9d6f8, 0xe92d4bf0, shen_sdk_part_entry),
    (0xdb997c, 0xe92d4ff0, shen_sdk_visual),
    (0xdb70e0, 0xe92d4800, shen_sdk_destroy),
    (0x9a844, 0xe19010b1, shen_sdk_reaction_entry),
    (0xa8138, 0xe92d4830, shen_sdk_back_bones),
    (0x2e846c, 0xe92d4df0, shen_back_ground_entry),
    (0x18192c, 0xe92d41f0, shen_sdk_back_ray),
    (0x2a86b4, 0xe92d48f0, shen_sdk_back_bomb),
    (0x1de34, 0xe92d4070, shen_sdk_camera_update),
    (0x1e954, 0xe92d4070, shen_sdk_camera_reset),
    (0x3a0660, 0xe3a00001, shen_sdk_timeout_entry),
    (0xa19f8, 0xe12fff31, shen_sdk_corpse_entry),
    (0x4e60d4, 0xe92d41f0, shen_music_select),
    (0xb6d72c, 0xe1a02000, shen_music_sequence),
    (0x98c34, 0xe3510000, shen_hp_hit_entry),
    (0x98b5c, 0xe5d101a8, shen_hp_poison_entry),
    (0x98138, 0xe59a5000, shen_body_damage_entry),
    (0x179738, 0xe59d1044, shen_foot_result_entry),
    (0x492ab0, 0xe240000a, shen_facility_spear_resource_tramp),
    (0x4940e0, 0xe2400009, shen_facility_ballista_a_tramp),
    (0x4941e8, 0xe2400009, shen_facility_ballista_b_tramp),
    (0x502510, 0xe248100a, shen_facility_spawn_tramp),
    (0x503ab4, 0xe240100a, shen_facility_camera_tramp),
    (0x503b68, 0xe3000000, shen_facility_duration_tramp),
    (0x504018, 0xe3081889, shen_facility_cooldown_tramp),
    (0x5040c0, 0xe3110002, shen_facility_ready_tramp),
    (0x502490, 0xe1d000b0, shen_facility_flags_get_tramp),
    (0x4febc0, 0xe1d050b0, shen_facility_flags_register_tramp),
    (0x502610, 0xe1d110b0, shen_facility_flags_spawn_tramp),
    (0x3ae930, 0xe1a00001, shen_castle_hud_entry),
    (0x57ad90, 0xe1a04000, shen_castle_rows_entry),
    (0x61537c, 0xe5970000, shen_castle_detail_entry),
    (0x6242d4, 0xe59f0128, shen_castle_items_entry),
    (0x38211c, 0xe92d4ff0, shen_sdk_reward),
];

fn requires_original(site: u32) -> bool {
    matches!(site, 0x82538 | 0xdc3900 | 0x951168 | 0x9d6f8 | 0xdb997c | 0xdb70e0
        | 0xa8138 | 0x2e846c | 0x18192c | 0x2a86b4 | 0x1de34 | 0x1e954 | 0x4e60d4 | 0xb6d72c | 0x38211c)
}

// These branch leaves share their second word with a different entry.
// Keep the single-word veneer used by 002 while registering the redirect with Forge.
const SHORT_SITES: [(u32, [u32; 2], unsafe extern "C" fn()); 8] = [
    (0x1f90, [0xea000ea2, 0xe3a00001], shen_facility_init_tramp),
    (0x1f9c, [0xea000ea1, 0xea000ea1], shen_facility_tick_tramp),
    (0xdb70dc, [0xeacc4b2d, 0xe92d4800], shen_sdk_destroy_tail),
    (0x16c318, [0xe12fff32, 0xe3500000], shen_body_query_push),
    (0x17d08c, [0xe12fff32, 0xe3500001], shen_body_query_hurt),
    (0x17eb28, [0xe12fff32, 0xe3500001], shen_body_query_contact),
    (0xa95d0c, [0xeb07e99b, 0xe59d9034], shen_fx_submit_first),
    (0xa96fa4, [0xeb07e4f5, 0xe59d9034], shen_fx_submit_second),
];

const VENEER_WINDOW: u32 = 0x40000;
static mut VENEERS: [u32; (VENEER_WINDOW / 4 + 2) as usize] =
    [0; (VENEER_WINDOW / 4 + 2) as usize];

fn short_veneer(site: u32) -> Option<(u32, u32)> {
    let start = (&raw mut VENEERS) as u32;
    let pc = site + 8;
    let veneer = start + (pc.wrapping_sub(start) & (VENEER_WINDOW - 1));
    let distance = veneer.checked_sub(pc)?;
    let immediate = distance / VENEER_WINDOW;
    (immediate <= 0xff).then_some((veneer, 0xe28ff700 | immediate))
}

unsafe fn install_short(site: u32, second: u32, detour: unsafe extern "C" fn()) -> bool {
    let Some((veneer, branch)) = short_veneer(site) else {
        return false;
    };
    let jump = [0xe51ff004u32, veneer];
    let code = site as *mut u32;
    let stub = veneer as *mut u32;
    unsafe {
        stub.write(0xe51ff004);
        stub.add(1).write(detour as u32);
        let first = code.read_volatile();
        code.write_volatile(branch);
        let patch = forge::sys::patch::forge_patch_create(site, jump.as_ptr().cast(), 8, true);
        code.add(1).write_volatile(second);
        code.write_volatile(if patch.enabled { branch } else { first });
        patch.enabled
    }
}

pub fn install() -> bool {
    let base = forge::mem::text_addr();
    for (site, expected, _) in SITES {
        let word = unsafe { ((base + site) as *const u32).read() };
        if word != expected {
            forge::log::prelude::error!("shen-gaoren: GU entry {site:x} has instruction {word:x}");
            return false;
        }
    }
    for (site, expected, _) in SHORT_SITES {
        let address = base + site;
        let actual = unsafe { (address as *const [u32; 2]).read() };
        if actual != expected || short_veneer(address).is_none() {
            forge::log::prelude::error!("shen-gaoren: invalid short GU entry {site:x}: {actual:x?}");
            return false;
        }
    }
    for (site, [_, second], detour) in SHORT_SITES {
        if !unsafe { install_short(base + site, second, detour) } {
            forge::log::prelude::error!("shen-gaoren: cannot redirect short GU entry {site:x}");
            return false;
        }
    }
    let mut originals = [core::ptr::null(); SITES.len()];
    for ((site, _, detour), original) in SITES.into_iter().zip(&mut originals) {
        unsafe {
            forge::sys::hook::forge_hook_create(
                (base + site) as *const c_void,
                detour as *const c_void,
                original,
            );
        }
        if original.is_null() && requires_original(site) {
            forge::log::prelude::error!("shen-gaoren: missing continuation for {site:x}");
            return false;
        }
    }
    unsafe {
        shen_sdk_set_hooks(originals[0], originals[1], originals[2]);
        shen_sdk_set_combat_hooks(originals[3], originals[4], originals[5]);
        shen_sdk_set_back_hooks(originals[7], originals[8], originals[9], originals[10]);
        shen_sdk_set_camera_hooks(originals[11], originals[12]);
        shen_sdk_set_music_hooks(originals[15], originals[16]);
        shen_sdk_set_reward_hook(originals[SITES.len() - 1]);
        shen_sdk_init(base);
    }
    true
}
