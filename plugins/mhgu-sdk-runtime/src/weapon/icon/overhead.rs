//! Inline weapon glyphs in GU's lobby hunter names.
use super::{ICONS, SIZE, weapon_descriptor, gu, read, set};
use alloc::{boxed::Box, collections::BTreeMap};
use core::ffi::{CStr, c_char};
use mhgu_sdk::sync::Shared;

static PANEL: Shared<u32> = Shared::new(0);
static TEXTURE: Shared<Option<u32>> = Shared::new(None);

// rGUIFont's static path (B82C78) takes one rTexture per page. The font run
// retains its raw font and glyph pointers after the string has been parsed.
#[repr(C, align(16))]
struct IconFont {
    font: [u32; 54],
    glyph: [u32; 5],
    page: u32,
    baseline: f32,
}

static FONTS: Shared<BTreeMap<(u32, u32, u32), Box<IconFont>>> = Shared::new(BTreeMap::new());

#[forge::hook(offset = 0x5c7638)]
unsafe fn hunter_names(panel: u32) -> u32 {
    let previous = PANEL.with(|active| core::mem::replace(active, panel));
    let result = original!(panel);
    PANEL.with(|active| *active = previous);
    result
}

#[forge::hook(offset = 0x5c82b4)]
unsafe fn hunter_name(
    panel: u32,
    slot: u32,
    text: *const c_char,
    extra: u32,
    color: u32,
    position: u32,
    visible: u32,
) -> u32 {
    let texture = unsafe {
        if PANEL.with(|active| *active) == panel
            && slot < 4
            && !text.is_null()
            && CStr::from_ptr(text).to_bytes().starts_with(b"<ICON ")
        {
            weapon_texture(slot)
        } else {
            None
        }
    };
    let previous = TEXTURE.with(|current| core::mem::replace(current, texture));
    let result = original!(panel, slot, text, extra, color, position, visible);
    TEXTURE.with(|current| *current = previous);
    result
}

unsafe fn weapon_texture(slot: u32) -> Option<u32> {
    unsafe {
        let manager = read(forge::mem::text_addr() + 0x1885b58);
        let actor = gu!(0x274ce4, manager, slot);
        if actor == 0 || gu!(0x27c6f8, actor) != 0 {
            return None;
        }
        let equipment = super::super::inventory::actor_equipment(actor);
        let weapon = super::super::profile::peer_display_in_slot(slot as usize, equipment)
            .or_else(|| super::super::records::display(equipment))?;
        let slot = weapon.definition.kind.icon;
        let icon = ICONS.with(|icons| icons.get(&slot).copied())?;
        Some(read(weapon_descriptor(icon)? + 40))
    }
}

#[forge::hook(offset = 0xa42430)]
unsafe fn inline_glyph(parser: u32, code: u32, kind: u32) -> u32 {
    if kind != 5 {
        return original!(parser, code, kind);
    }
    let Some(texture) = TEXTURE.with(Option::take) else {
        return original!(parser, code, kind);
    };
    unsafe {
        // A43964 has just appended the icon font run and pushed its font.
        let run = read(parser + 4);
        let stack = read(parser + 100);
        if run == 0 || stack == 0 {
            return original!(parser, code, kind);
        }
        let stock = read(stack + 12);
        let Some(font) = inline_font(stock, code, texture) else {
            return original!(parser, code, kind);
        };
        set(run, 12, font);
        set(stack, 12, font);
        let result = original!(parser, code, kind);
        set(stack, 12, stock);
        result
    }
}

unsafe fn inline_font(stock: u32, code: u32, texture: u32) -> Option<u32> {
    FONTS.with(|fonts| unsafe {
        let entry = match fonts.entry((stock, code, texture)) {
            alloc::collections::btree_map::Entry::Occupied(entry) => {
                return Some(entry.get().font.as_ptr() as u32);
            }
            alloc::collections::btree_map::Entry::Vacant(entry) => entry,
        };
        let glyph = gu!(0xb82684, stock, code);
        if glyph == 0 {
            return None;
        }
        let mut icon = Box::new(IconFont {
            font: (stock as *const [u32; 54]).read(),
            glyph: (glyph as *const [u32; 5]).read(),
            page: texture,
            baseline: 0.,
        });
        let width = icon.glyph[2] & 0xfff;
        if width == 0 {
            return None;
        }
        let scale = SIZE as f32 / width as f32;
        let baseline = (icon.glyph[2] >> 24) & 15;
        if baseline < icon.font[41] && icon.font[42] != 0 {
            icon.baseline = f32::from_bits(read(icon.font[42] + baseline * 4)) * scale;
        }
        let advance = icon.glyph[3];
        let scaled = |value: u32| ((value * SIZE + width / 2) / width).min(0xfff);
        let bearing = |value: u32| (value as i8 as f32 * scale) as i8 as u8 as u32;
        icon.glyph[1] = 0; // Atlas page zero, crop origin (0, 0).
        icon.glyph[2] = SIZE | SIZE << 12;
        icon.glyph[3] =
            advance & 0xff00_0000 | scaled(advance & 0xfff) | scaled((advance >> 12) & 0xfff) << 12;
        icon.glyph[4] = bearing(icon.glyph[4]) | bearing(icon.glyph[4] >> 8) << 8;

        icon.font[38] = 1; // One page and one glyph in the static icon font.
        icon.font[39] = 1;
        icon.font[41] = 1;
        icon.font[42] = &icon.baseline as *const f32 as u32;
        icon.font[43] = icon.glyph.as_ptr() as u32;
        icon.font[46] = &icon.page as *const u32 as u32;
        let size = (icon.font[48] >> 8) & 0xffff;
        icon.font[48] = icon.font[48] & 0xff00_00ff | ((size * SIZE + width / 2) / width) << 8;
        icon.font[49] &= !1; // Static texture pages, not the dynamic atlas.
        for metric in &mut icon.font[51..54] {
            *metric = (f32::from_bits(*metric) * scale).to_bits();
        }
        Some(entry.insert(icon).font.as_ptr() as u32)
    })
}

pub(super) fn install(base: u32) {
    forge::install_hook!(base, hunter_names);
    forge::install_hook!(base, hunter_name);
    forge::install_hook!(base, inline_glyph);
}
