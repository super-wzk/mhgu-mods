//! Tarnished weapon categories, bindable Ashes of War, and infusion customization provider.
use crate::{bleed, equipment, infusion};
use core::ffi::{CStr, c_char};
use mhgu_sdk::{
    sync::Shared,
    weapon::{
        customization::{
            self, CustomParams, CustomizationOption, CustomizationProvider,
            EffectiveWeaponStats, PanelInfo,
        },
        trade::Material,
    },
};

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum WeaponCategory {
    StraightSword = 0,
    Greatsword = 1,
    ColossalSword = 2,
    CurvedSword = 3,
    CurvedGreatsword = 4,
    Katana = 5,
    Axe = 6,
    Greataxe = 7,
    Hammer = 8,
    GreatHammer = 9,
    ColossalWeapon = 10,
    Spear = 11,
    Halberd = 12,
    Twinblade = 13,
}

impl WeaponCategory {
    pub const fn from_raw(raw: u8) -> Option<Self> {
        match raw {
            0 => Some(Self::StraightSword),
            1 => Some(Self::Greatsword),
            2 => Some(Self::ColossalSword),
            3 => Some(Self::CurvedSword),
            4 => Some(Self::CurvedGreatsword),
            5 => Some(Self::Katana),
            6 => Some(Self::Axe),
            7 => Some(Self::Greataxe),
            8 => Some(Self::Hammer),
            9 => Some(Self::GreatHammer),
            10 => Some(Self::ColossalWeapon),
            11 => Some(Self::Spear),
            12 => Some(Self::Halberd),
            13 => Some(Self::Twinblade),
            _ => None,
        }
    }

    pub fn from_cstr(name: &CStr) -> Option<Self> {
        match name.to_bytes() {
            b"straight_sword" => Some(Self::StraightSword),
            b"greatsword" => Some(Self::Greatsword),
            b"colossal_sword" => Some(Self::ColossalSword),
            b"curved_sword" => Some(Self::CurvedSword),
            b"curved_greatsword" => Some(Self::CurvedGreatsword),
            b"katana" => Some(Self::Katana),
            b"axe" => Some(Self::Axe),
            b"greataxe" => Some(Self::Greataxe),
            b"hammer" => Some(Self::Hammer),
            b"great_hammer" => Some(Self::GreatHammer),
            b"colossal_weapon" => Some(Self::ColossalWeapon),
            b"spear" => Some(Self::Spear),
            b"halberd" => Some(Self::Halberd),
            b"twinblade" => Some(Self::Twinblade),
            _ => None,
        }
    }

    pub const fn label(self) -> &'static CStr {
        match self {
            Self::StraightSword => c"直剑",
            Self::Greatsword => c"大剑",
            Self::ColossalSword => c"特大剑",
            Self::CurvedSword => c"曲剑",
            Self::CurvedGreatsword => c"大曲剑",
            Self::Katana => c"刀",
            Self::Axe => c"斧",
            Self::Greataxe => c"大斧",
            Self::Hammer => c"槌",
            Self::GreatHammer => c"大槌",
            Self::ColossalWeapon => c"特大武器",
            Self::Spear => c"枪",
            Self::Halberd => c"戟",
            Self::Twinblade => c"双头剑",
        }
    }

    pub const fn panel_label(self) -> &'static CStr {
        match self {
            Self::StraightSword => c"武器类型：直剑",
            Self::Greatsword => c"武器类型：大剑",
            Self::ColossalSword => c"武器类型：特大剑",
            Self::CurvedSword => c"武器类型：曲剑",
            Self::CurvedGreatsword => c"武器类型：大曲剑",
            Self::Katana => c"武器类型：刀",
            Self::Axe => c"武器类型：斧",
            Self::Greataxe => c"武器类型：大斧",
            Self::Hammer => c"武器类型：槌",
            Self::GreatHammer => c"武器类型：大槌",
            Self::ColossalWeapon => c"武器类型：特大武器",
            Self::Spear => c"武器类型：枪",
            Self::Halberd => c"武器类型：戟",
            Self::Twinblade => c"武器类型：双头剑",
        }
    }

    pub const fn bit(self) -> u32 {
        1u32 << (self as u8)
    }
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct CategoryMask(u32);

impl CategoryMask {
    pub const EMPTY: Self = Self(0);

    pub const fn with(self, category: WeaponCategory) -> Self {
        Self(self.0 | category.bit())
    }

    pub const fn contains(self, category: WeaponCategory) -> bool {
        self.0 & category.bit() != 0
    }
}

pub struct AshOfWar {
    pub id: u16,
    pub name: &'static CStr,
    pub bind_label: &'static CStr,
    pub panel_label: &'static CStr,
    pub compatible: CategoryMask,
}

pub const LIONS_CLAW_ID: u16 = 1;

// EquipParamGem 10000: swords (excluding small/thrusting), axes, and hammers.
const LIONS_CLAW_COMPATIBLE: CategoryMask = CategoryMask::EMPTY
    .with(WeaponCategory::StraightSword)
    .with(WeaponCategory::Greatsword)
    .with(WeaponCategory::ColossalSword)
    .with(WeaponCategory::CurvedSword)
    .with(WeaponCategory::CurvedGreatsword)
    .with(WeaponCategory::Katana)
    .with(WeaponCategory::Axe)
    .with(WeaponCategory::Greataxe)
    .with(WeaponCategory::Hammer)
    .with(WeaponCategory::GreatHammer)
    .with(WeaponCategory::ColossalWeapon);

pub static ASHES: &[AshOfWar] = &[AshOfWar {
    id: LIONS_CLAW_ID,
    name: c"狮子斩",
    bind_label: c"战灰：狮子斩",
    panel_label: c"战灰：狮子斩",
    compatible: LIONS_CLAW_COMPATIBLE,
}];

pub const fn decode_id(params: CustomParams) -> u16 {
    u16::from_le_bytes([params[0], params[1]])
}

pub const fn with_ash(mut params: CustomParams, id: u16) -> CustomParams {
    let [lo, hi] = id.to_le_bytes();
    params[0] = lo;
    params[1] = hi;
    params
}

pub fn resolve_for_category(
    category: WeaponCategory,
    params: CustomParams,
) -> Option<&'static AshOfWar> {
    let id = decode_id(params);
    if id == 0 {
        return None;
    }
    ASHES
        .iter()
        .find(|ash| ash.id == id && ash.compatible.contains(category))
}

pub unsafe fn bound_slot_for_actor(actor: u32, binding: equipment::Binding) -> Option<u8> {
    let params = unsafe { customization::params_for_actor(actor) }?;
    let ash = resolve_for_category(binding.category, params)?;
    binding.set.graph.ash_slot(ash.id)
}

// Ring buffers keep consecutive panel() queries (main + comparison candidate) from aliasing.
struct RingBuf<const SLOTS: usize, const CAP: usize> {
    next: usize,
    bufs: [[u8; CAP]; SLOTS],
}

impl<const SLOTS: usize, const CAP: usize> RingBuf<SLOTS, CAP> {
    const fn new() -> Self {
        Self {
            next: 0,
            bufs: [[0; CAP]; SLOTS],
        }
    }

    fn write(&mut self, fill: impl FnOnce(&mut dyn FnMut(&[u8]))) -> *const c_char {
        let slot = self.next;
        self.next = (self.next + 1) % SLOTS;
        let buf = &mut self.bufs[slot];
        let mut len = 0usize;
        let mut push = |bytes: &[u8]| {
            let room = buf.len().saturating_sub(1 + len);
            let n = bytes.len().min(room);
            buf[len..len + n].copy_from_slice(&bytes[..n]);
            len += n;
        };
        fill(&mut push);
        buf[len] = 0;
        buf.as_ptr().cast::<c_char>()
    }
}

static PRIMARY_BUF: Shared<RingBuf<4, 96>> = Shared::new(RingBuf::new());
static DETAILS_BUF: Shared<RingBuf<4, 512>> = Shared::new(RingBuf::new());

fn push_u16(mut value: u16, push: &mut dyn FnMut(&[u8])) {
    let mut digits = [0u8; 5];
    let mut i = digits.len();
    loop {
        i -= 1;
        digits[i] = b'0' + (value % 10) as u8;
        value /= 10;
        if value == 0 {
            break;
        }
    }
    push(&digits[i..]);
}

fn format_primary(category: WeaponCategory, inf: &'static infusion::Infusion) -> *const c_char {
    if inf.id == infusion::STANDARD_ID {
        return category.panel_label().as_ptr();
    }
    PRIMARY_BUF.with(|ring| {
        ring.write(|push| {
            push(category.label().to_bytes());
            push("｜质变：".as_bytes());
            push(inf.name.to_bytes());
        })
    })
}

fn format_details_suffix(
    category: WeaponCategory,
    inf: &'static infusion::Infusion,
    ash: Option<&'static AshOfWar>,
    bleed_base: Option<u16>,
) -> *const c_char {
    DETAILS_BUF.with(|ring| {
        ring.write(|push| {
            push("武器类型：".as_bytes());
            push(category.label().to_bytes());
            push("\n质变：".as_bytes());
            push(inf.name.to_bytes());
            if inf.art_gauge_bonus {
                push("（狩技积攒×1.2）".as_bytes());
            }
            if let Some(base) = bleed_base {
                push("\n出血基础值：".as_bytes());
                push_u16(base, push);
            }
            push("\n战灰：".as_bytes());
            push(ash.map_or("无".as_bytes(), |a| a.name.to_bytes()));
        })
    })
}

unsafe extern "C" fn panel(
    equipment_id: u16,
    upgrade: u16,
    params: *const CustomParams,
    out: *mut PanelInfo,
) -> bool {
    if params.is_null() || out.is_null() {
        return false;
    }
    let Some(binding) = equipment::resolve_id(equipment_id) else {
        return false;
    };
    let params = unsafe { *params };
    let ash = resolve_for_category(binding.category, params);
    let inf = infusion::resolve(params);
    let secondary = ash.map_or(c"战灰：无", |a| a.panel_label);
    let bleed_base = binding
        .set
        .bleed
        .then(|| bleed::level_bleed_base(equipment_id, upgrade))
        .flatten();
    unsafe {
        out.write(PanelInfo {
            primary: format_primary(binding.category, inf),
            secondary_label: secondary.as_ptr(),
            secondary_value: -1,
            details_suffix: format_details_suffix(binding.category, inf, ash, bleed_base),
        });
    }
    true
}

unsafe extern "C" fn list_options(
    equipment_id: u16,
    _upgrade: u16,
    params: *const CustomParams,
    out: *mut CustomizationOption,
    capacity: usize,
) -> usize {
    if params.is_null() || out.is_null() || capacity == 0 {
        return 0;
    }
    let Some(binding) = equipment::resolve_id(equipment_id) else {
        return 0;
    };
    let params = unsafe { *params };
    let current_ash = resolve_for_category(binding.category, params).map_or(0, |a| a.id);
    let current_inf = infusion::resolve(params).id;
    unsafe { out.write(CustomizationOption::section(c"战灰")) };
    let mut count = 1usize;

    for ash in ASHES {
        if !ash.compatible.contains(binding.category)
            || binding.set.graph.ash_slot(ash.id).is_none()
        {
            continue;
        }
        if count >= capacity {
            break;
        }
        unsafe {
            out.add(count).write(CustomizationOption {
                label: ash.bind_label.as_ptr(),
                zenny: 0,
                materials: [Material::EMPTY; 4],
                next_params: with_ash(params, ash.id),
                active: current_ash == ash.id,
            });
        }
        count += 1;
    }
    if current_ash != 0 && count < capacity {
        unsafe {
            out.add(count).write(CustomizationOption {
                label: c"卸下战灰".as_ptr(),
                zenny: 0,
                materials: [Material::EMPTY; 4],
                next_params: with_ash(params, 0),
                active: false,
            });
        }
        count += 1;
    }

    if count >= capacity {
        return count;
    }
    unsafe { out.add(count).write(CustomizationOption::section(c"质变")) };
    count += 1;
    for inf in infusion::INFUSIONS {
        if count >= capacity {
            break;
        }
        unsafe {
            out.add(count).write(CustomizationOption {
                label: inf.option_label.as_ptr(),
                zenny: 0,
                materials: [Material::EMPTY; 4],
                next_params: infusion::with_infusion(params, inf.id),
                active: current_inf == inf.id,
            });
        }
        count += 1;
    }
    if current_inf != infusion::STANDARD_ID && count < capacity {
        unsafe {
            out.add(count).write(CustomizationOption {
                label: infusion::STANDARD.option_label.as_ptr(),
                zenny: 0,
                materials: [Material::EMPTY; 4],
                next_params: infusion::with_infusion(params, infusion::STANDARD_ID),
                active: false,
            });
        }
        count += 1;
    }
    count
}

unsafe extern "C" fn resolve_stats(
    equipment_id: u16,
    _upgrade: u16,
    params: *const CustomParams,
    stats: *mut EffectiveWeaponStats,
) {
    if params.is_null() || stats.is_null() {
        return;
    }
    let Some(binding) = equipment::resolve_id(equipment_id) else {
        return;
    };
    let inf = infusion::resolve(unsafe { *params });
    infusion::apply(binding.category, inf, unsafe { &mut *stats });
}

pub static PROVIDER: CustomizationProvider = CustomizationProvider {
    panel: Some(panel),
    list_options: Some(list_options),
    resolve_stats: Some(resolve_stats),
};
