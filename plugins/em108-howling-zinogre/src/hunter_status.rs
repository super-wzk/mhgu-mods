//! Adapt Howling's hunter reactions and ailments at GU's confirmed hit.
use crate::port;
use mhgu_sdk::monster::context::MonsterContext;

// GU 178B00 writes a per-hunter pending record after collision/guard checks.
// 2F0F04 later consumes its blight and stun via 2F331C and 2F38F8.
#[forge::hook(offset = 0x178b00)]
unsafe fn hunter_hit(manager: u32, hit: u32, hunter: u32, point: u32, from: u32, to: u32) -> u32 {
    // GU reaction 65 returns before initializing the pending record.
    let owner = unsafe {
        let monster_contact = *((hit + 58) as *const u8) != 65
            && *((hit + 16) as *const u8) == 1
            && *((hit + 109) as *const u8) == 2;
        monster_contact
            .then(|| MonsterContext::from_raw(*((hit + 12) as *const u32)))
            .flatten()
            .filter(|ctx| ctx.kind() == port::SPECIES)
    };
    let result = original!(manager, hit, hunter, point, from, to);
    if let Some(ctx) = owner {
        crate::lightning::trace_contact(&ctx, hunter, hit);
        unsafe {
            // SDT 14 is em108's only GU 24. Vita's airborne reaction table
            // (81746C66) reduces 151 to 2. Change only this hunter's record.
            let reaction = (hunter + 12822) as *mut u8;
            if *reaction == 24 && *((hunter + 9477) as *const u8) == 2 {
                *reaction = 2;
            }
            let active = (*((hunter + 10320) as *const u32) >> 4) & 3;
            let stun = (hunter + 12838) as *mut i16;
            // 816F6562 and 816F7432 amplify subsequent hits, including physical ones.
            // The converted SDT byte is at most 127, and GU rejects ineligible hits.
            if *stun > 0 {
                match active {
                    1 => *stun += *stun / 2,
                    2 => *stun *= 2,
                    _ => {}
                }
            }
            let thunder = (hunter + 12860) as *mut i16;
            if *thunder > 0 {
                // E173C(equipment + 4, 24). An eligible em108 thunder hit always
                // has a GU request throughout Frontier's narrower resistance band.
                let equipment = *((hunter + 5060) as *const u32);
                let resist = *((equipment + 848) as *const i16);
                *thunder = match (active, resist) {
                    (0, ..10) => 41,
                    (0, 10..20) => 1,
                    _ => 0, // active FZ timer is neither refreshed nor promoted
                };
            }
        }
    }
    result
}

pub(super) fn install() {
    forge::install_hook!(forge::mem::text_addr(), hunter_hit);
}
