use alloc::{boxed::Box, collections::BTreeMap};
use core::sync::atomic::{AtomicBool, Ordering};
use mhgu_sdk::{monster::{MonsterKind, rewards::*}, sync::Shared};
static ROWS: Shared<BTreeMap<(MonsterKind, u8), Box<[u8;468]>>> = Shared::new(BTreeMap::new());
static INSTALLED: AtomicBool = AtomicBool::new(false);
#[forge::hook(offset = 0x3a3874)]
unsafe fn lookup(quest: u32, species: u32) -> u32 {
    if quest != 0 {
        let desc = unsafe { *((quest + 164) as *const u32) };
        if desc != 0 && species <= u16::MAX as u32 {
            let rank = unsafe { *((desc + 44) as *const u8) };
            if let Some(row) = ROWS.with(|rows| rows.get(&(MonsterKind(species as u16), rank))
                .map(|row| row.as_ptr() as u32)) { return row; }
        }
    }
    original!(quest, species)
}
unsafe extern "C" fn register(raw: *const Registration) -> i32 {
    if !mhgu_sdk::service::on_game_thread() || raw.is_null() { return 2; }
    let reg = unsafe { &*raw };
    if !crate::species::registered(reg.species) || !matches!(reg.rank, 1 | 2 | 4)
        || reg.count == 0 || reg.count > 18 || reg.groups.is_null() { return 2; }
    let mut row = Box::new([0u8;468]);
    row[4..6].copy_from_slice(&reg.species.0.to_le_bytes());
    let mut offset = 42;
    let mut conditions = 0u64;
    for (i, group) in unsafe { core::slice::from_raw_parts(reg.groups, reg.count as usize) }.iter().enumerate() {
        if group.count == 0 || group.entries.is_null() || group.condition > 60
            || conditions & (1u64 << group.condition) != 0
            || offset + 4 * (usize::from(group.count) + 1) > 468 { return 2; }
        conditions |= 1u64 << group.condition;
        row[6+i] = group.condition; row[24+i] = group.count;
        let mut total = 0u32;
        for entry in unsafe { core::slice::from_raw_parts(group.entries, group.count as usize) } {
            if entry.chance == 0 || entry.chance > 100 || entry.count == 0 || entry.item == 0 { return 2; }
            total += u32::from(entry.chance);
            row[offset..offset+4].copy_from_slice(&[entry.chance, entry.count,
                entry.item as u8, (entry.item >> 8) as u8]); offset += 4;
        }
        if total != 100 { return 2; }
        row[offset] = 255; offset += 4;
    }
    let result = ROWS.with(|rows| {
        if rows.contains_key(&(reg.species,reg.rank)) { return 1; }
        rows.insert((reg.species,reg.rank),row); 0
    });
    if result == 0 && !INSTALLED.swap(true, Ordering::AcqRel) {
        forge::install_hook!(forge::mem::text_addr(), lookup);
    }
    result
}
static SERVICE: Service = Service { register };
pub fn install() { unsafe { publish(&SERVICE); } }
