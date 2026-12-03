//! Keep GU's native objective evaluation, including linked goals, supplies and rank points.
//! Only the fixed-size species record written before those checks lives outside the quest.
use super::{CHARACTER, DEFINITIONS, MonsterKind, player_record, registered};
use core::ffi::c_void;

fn merge(dst: &mut [u16; 4], src: [u16; 4]) {
    dst[0] = dst[0].max(src[0]);
    if src[1] != 0 && (dst[1] == 0 || src[1] < dst[1]) {
        dst[1] = src[1];
    }
    for i in 2..4 {
        dst[i] = dst[i].saturating_add(src[i]).min(9999);
    }
}

// At 3A75FC r0 is the dense table index, r4 the packed species, r8 the
// measured size and [sp+3C] the hunt kind. Preserve native r7 and ip for
// both continuations. The ordinary path overwrites r0 before using it.
#[unsafe(naked)]
unsafe extern "C" fn select_record() {
    core::arch::naked_asm!(
        "push {{r0,lr}}",
        "mov r0,r4",
        "ldr r1,[sp,#0x44]",
        "mov r2,r8",
        "bl {record}",
        "mov r3,r0",
        "pop {{r7,lr}}",
        "ldr ip,[sp,#0x3c]",
        "ldr r0,[sp,#0x88]",
        "bx r3",
        record = sym record,
    );
}
extern "C" fn record(raw: u32, hunt: u32, size: u32) -> u32 {
    let custom = u16::try_from(raw).ok().is_some_and(|id| {
        DEFINITIONS.with(|defs| {
            let Some(d) = defs.get_mut(&MonsterKind(id)) else {
                return false;
            };
            let size = size as u16;
            merge(
                &mut d.encounter,
                [size, size, u16::from(hunt != 1), u16::from(hunt == 1)],
            );
            true
        })
    });
    forge::mem::text_addr() + if custom { 0x3a7790 } else { 0x3a7604 }
}

#[forge::hook(offset = 0x39f2b0)]
unsafe fn reset(q: u32) -> u32 {
    DEFINITIONS.with(|defs| {
        for d in defs.values_mut() {
            d.encounter = [0; 4];
            d.credited = false;
        }
    });
    original!(q)
}

#[forge::hook(offset = 0x3a3930)]
unsafe fn completed(q: u32, raw: u32) -> u32 {
    if let Ok(id) = u16::try_from(raw)
        && let Some(yes) = DEFINITIONS.with(|defs| {
            defs.get(&MonsterKind(id))
                .map(|d| d.encounter[2..] != [0, 0])
        })
    {
        return yes.into();
    }
    original!(q, raw)
}

#[forge::hook(offset = 0x38d990)]
unsafe fn transfer(results: u32) -> u32 {
    let q = unsafe { *((forge::mem::text_addr() + 0x188ad90) as *const u32) };
    let enabled =
        q != 0 && unsafe { *((q + 80) as *const u8) != 6 && *((q + 185) as *const u8) & 8 == 0 };
    let result = original!(results);
    if enabled {
        DEFINITIONS.with(|defs| {
            CHARACTER.with(|save| {
                for (kind, d) in defs.iter_mut() {
                    if !d.credited && d.encounter[2..] != [0, 0] {
                        merge(
                            save.species_records.entry(kind.get()).or_default(),
                            d.encounter,
                        );
                        d.credited = true;
                    }
                }
            })
        });
    }
    result
}

macro_rules! count {
    ($name:ident,$address:literal,$get:expr) => {
        #[forge::hook(offset=$address)]
        unsafe fn $name(player: u32, raw: u32) -> u32 {
            if let Some(row) = player_record(raw) {
                return ($get)(row);
            }
            original!(player, raw)
        }
    };
}
count!(slain, 0x526dd4, |r: [u16; 4]| u32::from(r[2]));
count!(captured, 0x526e44, |r: [u16; 4]| u32::from(r[3]));
count!(total, 0x523104, |r: [u16; 4]| u32::from(r[2] + r[3])
    .min(9999));

#[forge::hook(offset = 0x526f48)]
unsafe fn size(player: u32, raw: u32, field: u32) -> u32 {
    if let Some(row) = player_record(raw) {
        return match field {
            0 => row[1].into(),
            1 => row[0].into(),
            _ => 0,
        };
    }
    original!(player, raw, field)
}

macro_rules! write_record {
    ($name:ident,$address:literal,$update:expr) => {
        #[forge::hook(offset=$address)]
        unsafe fn $name(player: u32, raw: u32, value: u32) -> u32 {
            if let Ok(id) = u16::try_from(raw)
                && registered(MonsterKind(id))
            {
                return CHARACTER.with(|save| {
                    let row = save.species_records.entry(id).or_default();
                    ($update)(row, value as u16)
                });
            }
            original!(player, raw, value)
        }
    };
}
write_record!(inc_slain, 0x526d94, |r: &mut [u16; 4], n| {
    r[2] = r[2].saturating_add(n).min(9999);
    0
});
write_record!(inc_cap, 0x526e00, |r: &mut [u16; 4], n| {
    r[3] = r[3].saturating_add(n).min(9999);
    0
});
write_record!(max_size, 0x526eb0, |r: &mut [u16; 4], n| {
    let old = r[0];
    r[0] = old.max(n);
    u32::from(old != r[0])
});
write_record!(min_size, 0x526ef8, |r: &mut [u16; 4], n| {
    let old = r[1];
    if n != 0 && (old == 0 || old > n) {
        r[1] = n;
    }
    u32::from(old != r[1])
});

pub(super) fn install(base: u32) {
    unsafe {
        forge::sys::hook::forge_hook_create(
            (base + 0x3a75fc) as *const c_void,
            select_record as *const c_void,
            core::ptr::null_mut(),
        );
    }
    forge::install_hook!(base, reset);
    forge::install_hook!(base, completed);
    forge::install_hook!(base, transfer);
    forge::install_hook!(base, slain);
    forge::install_hook!(base, captured);
    forge::install_hook!(base, total);
    forge::install_hook!(base, size);
    forge::install_hook!(base, inc_slain);
    forge::install_hook!(base, inc_cap);
    forge::install_hook!(base, max_size);
    forge::install_hook!(base, min_size);
}
