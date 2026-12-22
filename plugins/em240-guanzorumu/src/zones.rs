//! Ordinary 23424. FZ 8107B814 selects 2*phase + rage before the
//! seven-row lookup in 816A09AC. GU BAB60 resolves each hit through
//! the current monster's status+1048, not through the model or global ARC.
use super::{MonsterContext, status};

const STRIDE: u32 = 10;
const ROWS: usize = 8;

// Eight 10-byte rows per bank, including the unused eighth GU row.
// Module lifetime, never on the stack or in a movable controller.
#[repr(align(4))]
struct Banks([u8; 160]);
static AWAKENED: Banks = Banks(*include_bytes!("awakened-zones.bin"));

fn points_to(slots: *const u32, base: u32) -> bool {
    (0..ROWS).all(|i| unsafe { slots.add(i).read() } == base + STRIDE * i as u32)
}

pub(super) fn sync(ctx: &mut MonsterContext<'_>, form: u8) -> bool {
    let st = status(ctx);
    let tune = unsafe { ((ctx.actor_address() + 30188) as *const u32).read() };
    if st == 0 || tune == 0 { return false; }
    let base = match form {
        // 71078 + 12/+16. Both banks are already in em240_00_dttune.
        0 | 1 => unsafe { ((tune + 112 + 4 * u32::from(form)) as *const u32).read() },
        2 | 3 => AWAKENED.0.as_ptr() as u32 + 80 * u32::from(form - 2),
        _ => return false,
    };
    if base == 0 { return false; }
    let slots = (st + 1048) as *mut u32;
    // A4C4C can restore the defaults via BABF4, including on re-entry.
    // Check the actual pointers even if form has not changed.
    if !points_to(slots, base) {
        if form < 2 {
            ctx.select_alternate_zones(ROWS as u8, form == 1);
        } else {
            // Mirror BABB8 on the instance only. The two DTT tables, the
            // stagger block and other actors (including 241) are untouched.
            for i in 0..ROWS {
                unsafe { slots.add(i).write(base + STRIDE * i as u32); }
            }
        }
        return points_to(slots, base);
    }
    true
}

// Once per observed form. Read the same row layout as the GU consumers.
pub(super) fn report(ctx: &MonsterContext<'_>, form: u8) {
    let st = status(ctx);
    let head = unsafe { ((st + 1048) as *const u32).read() };
    let row = unsafe { (head as *const [u8; 9]).read() };
    forge::log::prelude::info!("em240 zones form={} head={:?}", form, row);
}
