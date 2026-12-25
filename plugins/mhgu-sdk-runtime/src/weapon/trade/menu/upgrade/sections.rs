//! Optional section picker in the native smithy (phase 7, glaive panel 25).
//! The actual recipes still use GU's regular upgrade phase and transaction.
use super::{
    ACCEPT, BACK, DisplayEquipment, PREVIEW, Shared, WeaponInstance, customization, put, read,
    selection,
};

const GRID: u8 = 1;
const RECIPES: u8 = 25;
const PICKER: u8 = 26;

#[derive(Clone, Copy)]
struct Menu {
    owner: u32,
    item: WeaponInstance,
    labels: [u32; 4],
    enabled: [u8; 4],
    count: u8,
    selected: u8,
    icon: u8,
}
static MENU: Shared<Option<Menu>> = Shared::new(None);

pub(super) fn current(owner: u32, item: WeaponInstance) -> Option<usize> {
    MENU.with(|m| {
        m.filter(|v| v.owner == owner && v.item.id == item.id)
            .map(|v| usize::from(v.selected))
    })
}

fn menu(owner: u32) -> Option<Menu> {
    let item = selection(owner)?;
    let w = DisplayEquipment::owned(item)?;
    let options = customization::options(w);
    if !options.first()?.is_section() || unsafe { gu!(0x65cb3c, owner, 25) } == 0 {
        return None;
    }
    let mut labels = [0; 4];
    let mut enabled = [0; 4];
    labels[0] = c"强化武器".as_ptr() as u32;
    enabled[0] = u8::from(unsafe { read::<u32>(owner + 11808) } & 3 != 0);
    let mut i = 0;
    for option in options {
        if option.is_section() {
            i += 1;
            *labels.get_mut(i)? = option.label as u32;
        } else if !option.label.is_null() && option.zenny <= super::MAX_ZENNY {
            enabled[i] = 1;
        }
    }
    Some(Menu {
        owner,
        item,
        labels,
        enabled,
        count: i as u8 + 1,
        selected: 0,
        icon: w.definition.kind.icon,
    })
}

unsafe fn open(menu: Menu) {
    let owner = menu.owner;
    PREVIEW.with(|p| *p = None);
    MENU.with(|m| *m = Some(menu));
    unsafe {
        put(owner + 5, PICKER);
        put(owner + 6, 0u8);
        gu!(0x54ecc0, owner + 8360, 1);
        // Show the same detail paging hints as GU's glaive picker.
        let details = gu!(0x65cb3c, owner, 5);
        if details != 0 {
            gu!(0x57e65c, details, 1);
        }
        gu!(0x54edec, owner + 8072, 2, super::LIST_PAGING, 1);
        gu!(0x54ecc0, owner + 8072, 0);
        gu!(0x54edec, owner + 8036, u32::from(menu.count), 1, 0);
        gu!(0x54ee34, owner + 8036, u32::from(menu.count), 3);
        gu!(0x557d90, owner + 8036, u32::from(menu.selected));
        gu!(0x65cbc4, owner, 8);
        gu!(0x65cbc4, owner, 12);
        gu!(0x65cba0, owner, 25);
        gu!(0x65e794,);
        let panel = gu!(0x65cb3c, owner, 25);
        if panel == 0 {
            return;
        }
        // Initialize GU's four-row layout and disabled colours once. Keep
        // 590B00 in charge of focus and cursor animation on subsequent frames.
        put(panel + 88, 0u8);
        put(panel + 90, menu.enabled);
        put(panel + 80, read::<u32>(panel + 80) | 4);
        gu!(0x590b84, panel);
        put(panel + 80, read::<u32>(panel + 80) & !4);
        gu!(0x56ea08, panel, 16, 1, c"装备强化".as_ptr() as u32);
        for (i, widget) in [18, 19, 20, 75].into_iter().enumerate() {
            let label = menu.labels[i];
            if label == 0 {
                gu!(0x56e530, panel, widget, 1, 0);
                gu!(0x56e530, panel, widget, 2, 0);
            } else {
                gu!(0x56ea08, panel, widget, 1, label);
                gu!(0x56e6a8, panel, widget, 2, 0, u32::from(menu.icon));
            }
        }
    }
}

pub(crate) fn grouped_input(owner: u32, native: impl FnOnce() -> u32) -> u32 {
    unsafe {
        let phase = read::<u8>(owner + 5);
        let buttons = read::<u32>(owner + 108);
        if phase == GRID {
            MENU.with(|m| *m = None);
            if buttons & 0x7000 == ACCEPT
                && let Some(picker) = menu(owner)
            {
                open(picker);
                gu!(0x54f260, 0, 1);
                return 0;
            }
            return native();
        }
        let Some(mut picker) = MENU.with(|m| m.filter(|v| v.owner == owner)) else {
            return native();
        };
        if phase == PICKER {
            if buttons & BACK != 0 {
                MENU.with(|m| *m = None);
                return native();
            }
            if buttons & ACCEPT == 0 {
                if gu!(0x54ee98, owner + 8036, read::<u32>(owner + 112)) == 0
                    && gu!(0x54ee98, owner + 8072, read::<u32>(owner + 112)) != 0
                    && let Some(w) = DisplayEquipment::owned(picker.item)
                {
                    super::show(owner, 5, w);
                }
                return 0;
            }
            picker.selected = read::<u8>(owner + 8049);
            if picker.selected >= picker.count
                || picker.enabled[usize::from(picker.selected)] == 0
                || selection(owner) != Some(picker.item)
            {
                gu!(0x54f260, 0, 3);
                return 0;
            }
            MENU.with(|m| *m = Some(picker));
            // Hand the original A press to 6F7220's weapon branch. The
            // equipment record stays an independent weapon, never a glaive.
            gu!(0x65cbc4, owner, 25);
            put(owner + 5, GRID);
            return native();
        }
        let result = native();
        if phase == RECIPES && read::<u8>(owner + 5) == GRID {
            MENU.with(|m| *m = None);
            if let Some(mut next) = menu(owner)
                && next.item.id == picker.item.id
            {
                next.selected = picker.selected.min(next.count - 1);
                open(next);
            }
        }
        result
    }
}
