//! GU 1.4 Hunter's Notes: the list stores byte indices, not packed monster IDs.
use super::{CHARACTER, DEFINITIONS, MonsterKind, custom};
use crate::gu::{gu, read, set};
use alloc::{boxed::Box, ffi::CString, vec::Vec};
use core::{
    ffi::{CStr, c_char},
    mem, ptr,
};
use mhgu_sdk::{
    monster::species::{LANGUAGE_SLOTS, notes},
    sync::Shared,
};

const RETAIL: usize = 123;
const MESSAGE_BASE: u32 = 0x4000;
type Text = [Option<CString>; LANGUAGE_SLOTS];

// Layout of GU's 16-byte monster-list record at 162D9F0.
#[repr(C)]
#[derive(PartialEq, Eq)]
struct Row {
    name: u32,
    kind: MonsterKind,
    family: u8,
    danger: u8,
    description: i16,
    tips: i16,
    pages: u8,
    capturable: u8,
    calibrated_size: u8,
    reserved: u8,
}
const _: () = assert!(mem::size_of::<Row>() == 16);
struct Note {
    row: Row,
    after_hunt: bool,
    description: Text,
    tips: Text,
}
// Boxed rows and text remain at stable addresses across later registrations.
static NOTES: Shared<Vec<&'static Note>> = Shared::new(Vec::new());
pub(super) static SERVICE: notes::Service = notes::Service { register };

unsafe fn copy_text(raw: &[*const c_char; LANGUAGE_SLOTS]) -> Text {
    raw.map(|p| {
        if p.is_null() {
            None
        } else {
            let s = unsafe { CStr::from_ptr(p) };
            (!s.is_empty()).then(|| s.into())
        }
    })
}
unsafe extern "C" fn register(raw: *const notes::Registration) -> i32 {
    if !mhgu_sdk::service::on_game_thread() || raw.is_null() {
        return 2;
    }
    let def = unsafe { &*raw };
    let Some(layout) = DEFINITIONS.with(|defs| defs.get(&def.kind).map(|d| d.layout)) else {
        return 2;
    };
    let description = unsafe { copy_text(&def.description) };
    let tips = unsafe { copy_text(&def.tips) };
    if def.family > 14
        || def.danger > 8
        || def.capturable > 1
        || def.unlock > 1
        || description.iter().all(Option::is_none)
    {
        return 2;
    }
    let after_hunt = def.unlock == 1;
    let (status, first) = NOTES.with(|book| {
        if let Some(n) = book.iter().find(|n| n.row.kind == def.kind) {
            let same = n.after_hunt == after_hunt
                && n.description == description
                && n.tips == tips
                && n.row.family == def.family
                && n.row.danger == def.danger
                && n.row.capturable == def.capturable;
            return (i32::from(!same), false);
        }
        if RETAIL + book.len() >= 255 {
            return (2, false);
        }
        let key = (MESSAGE_BASE as usize + 2 * book.len()) as i16;
        let pages = if tips.iter().any(Option::is_some) {
            3
        } else {
            2
        };
        let row = Row {
            name: layout,
            kind: def.kind,
            family: def.family,
            danger: def.danger,
            description: key,
            tips: key + 1,
            pages,
            capturable: def.capturable,
            calibrated_size: 0,
            reserved: 0,
        };
        book.push(Box::leak(Box::new(Note {
            row,
            after_hunt,
            description,
            tips,
        })));
        (0, book.len() == 1)
    });
    if first {
        custom::install_display();
        let base = forge::mem::text_addr();
        forge::install_hook!(base, build_list);
        forge::install_hook!(base, draw_list);
        forge::install_hook!(base, selected_row);
        forge::install_hook!(base, detail);
    }
    status
}

pub(super) fn message(key: u32) -> Option<u32> {
    let key = key.checked_sub(MESSAGE_BASE)? as usize;
    NOTES.with(|notes| {
        let note = notes.get(key / 2)?;
        let text = if key % 2 == 0 {
            &note.description
        } else {
            &note.tips
        };
        text.get(custom::current_language())
            .and_then(Option::as_ref)
            .or(text[1].as_ref())
            .or_else(|| text.iter().flatten().next())
            .map(|s| s.as_ptr() as u32)
    })
}

#[forge::hook(offset = 0x5b0b48)]
unsafe fn build_list(panel: u32) -> u32 {
    let retail = original!(panel);
    let visible: Vec<u8> = NOTES.with(|notes| {
        CHARACTER.with(|ch| {
            notes
                .iter()
                .enumerate()
                .filter(|(_, n)| {
                    !n.after_hunt
                        || ch
                            .species_records
                            .get(&n.row.kind.get())
                            .is_some_and(|r| r[2] != 0 || r[3] != 0)
                })
                .map(|(i, _)| (RETAIL + i) as u8)
                .collect()
        })
    });
    if visible.is_empty() {
        return retail;
    }
    // GU owns this vector and frees it from the UI heap on rebuild/destruction.
    unsafe {
        let count = retail + visible.len() as u32;
        let heap = gu!(0x7aa47c, forge::mem::text_addr() + 0x191eb18);
        let vt = read(heap, 0);
        let allocate: extern "C" fn(u32, u32, u32) -> u32 = mem::transmute(read::<u32>(vt, 28));
        let buf = allocate(heap, count, 16);
        if buf == 0 {
            return retail;
        }
        let old: u32 = read(panel, 88);
        if old != 0 {
            ptr::copy_nonoverlapping(old as *const u8, buf as *mut u8, retail as usize);
            let free: extern "C" fn(u32, u32) = mem::transmute(read::<u32>(vt, 52));
            free(heap, old);
        }
        ptr::copy_nonoverlapping(visible.as_ptr(), (buf + retail) as *mut u8, visible.len());
        set(panel, 88, buf);
        set(panel, 92, count);
        set(panel, 80, count as u8);
        set(panel, 96, 1u8);
        count
    }
}

unsafe fn cursor(panel: u32, method: u32) -> u32 {
    unsafe {
        let c = read(panel, 76);
        let f: extern "C" fn(u32) -> u32 = mem::transmute(read::<u32>(read(c, 0), method));
        f(c)
    }
}
unsafe fn selected(panel: u32) -> Option<u8> {
    unsafe {
        if panel == 0 || read::<u8>(panel, 96) == 0 {
            return None;
        }
        let index = cursor(panel, 56);
        (index < u32::from(read::<u8>(panel, 80))).then(|| read(read(panel, 88), index))
    }
}
fn custom_row(index: u8) -> Option<&'static Row> {
    let i = usize::from(index).checked_sub(RETAIL)?;
    NOTES.with(|book| book.get(i).map(|note| &note.row))
}

#[forge::hook(offset = 0x5b0cf4)]
unsafe fn selected_row(panel: u32) -> u32 {
    if let Some(row) = unsafe { selected(panel) }.and_then(custom_row) {
        return ptr::from_ref(row) as u32;
    }
    original!(panel)
}

#[forge::hook(offset = 0x5b083c)]
unsafe fn draw_list(panel: u32) -> u32 {
    unsafe {
        let Some(current) = selected(panel) else {
            return original!(panel);
        };
        let first = cursor(panel, 36) * 8;
        let count: u8 = read(panel, 80);
        if first >= u32::from(count) {
            return 0;
        }
        let list: u32 = read(panel, 88);
        let len = (u32::from(count) - first).min(8);
        let indices = core::slice::from_raw_parts((list + first) as *const u8, len as usize);
        if usize::from(current) < RETAIL && indices.iter().all(|&i| usize::from(i) < RETAIL) {
            return original!(panel);
        }
        // Let GU prepare the window and hide all slots. Its fixed retail
        // table and read/unread bitmaps must never receive a custom row index.
        set(panel, 80, first as u8);
        set(panel, 96, 0u8);
        let result = original!(panel);
        set(panel, 80, count);
        set(panel, 96, 1u8);
        let base = forge::mem::text_addr();
        let player: u32 = read(base, 0x1897f78);
        for (slot, &index) in indices.iter().enumerate() {
            let row: u32 = read(base + 0x162545c, slot as u32 * 4);
            let badge: u32 = read(base + 0x16255dc, slot as u32 * 4);
            let i = u32::from(index);
            let (name, unread) = if let Some(note) = custom_row(index) {
                (note.name, false)
            } else {
                (
                    read(base + 0x162d9f0, i * 16),
                    read::<u32>(player + 13760, 4 * (i / 32)) & (1 << (i % 32)) != 0,
                )
            };
            gu!(0x54533c, read(panel, 36), row, 1);
            gu!(0x56e538, panel, row, 1_000_051);
            gu!(0x56e530, panel, row, 1, 1);
            let color = gu!(0x550354, 1, 0, 0, 0);
            gu!(0x56e6fc, panel, row, 1, color);
            let label = gu!(0x55bc4c, read(base, 0x1899220), 3, name);
            gu!(0x56e808, panel, row, 1, label);
            gu!(0x56e528, panel, badge, u32::from(unread));
        }
        if usize::from(current) < RETAIL {
            let at = player + 13760 + 4 * u32::from(current / 32);
            set(at, 0, read::<u32>(at, 0) & !(1 << (current % 32)));
        }
        result
    }
}

// GU's size calibration table contains only retail monsters. Display the saved
// scale relative to the base specimen without inventing a length or crown.
#[forge::hook(offset = 0x5b20b0)]
unsafe fn detail(panel: u32) -> u32 {
    let result = original!(panel);
    unsafe {
        let list = read(panel, 88);
        if list == 0 || cursor(panel, 36) != 0 {
            return result;
        }
        let Some(row) = selected(list).and_then(custom_row) else {
            return result;
        };
        let record = crate::species::player_record(row.kind.get().into()).unwrap_or_default();
        let messages = read(forge::mem::text_addr(), 0x1899220);
        for (label, value, size) in [(5, 15, record[0]), (6, 16, record[1])] {
            gu!(0x56e530, panel, 4, label, 1);
            gu!(0x56e530, panel, 4, value, 1);
            let text = gu!(0x55bc4c, messages, 17, label - 1);
            gu!(0x56e808, panel, 4, label, text);
            if size != 0 {
                gu!(
                    0x56e7b8,
                    panel,
                    4,
                    value,
                    c"%u%%".as_ptr() as u32,
                    u32::from(size)
                );
            } else {
                let unknown = gu!(0x55bc4c, messages, 1, 159);
                gu!(0x56e808, panel, 4, value, unknown);
            }
        }
    }
    result
}
