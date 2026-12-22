//! Disufiroa and Guanzorumu integration of the supplied Cyan Sharpness kit, GU 1.4.
mod bridge;
mod okiko;
use core::sync::atomic::{AtomicBool, AtomicU32, Ordering};
use mhgu_sdk::weapon::{EquipmentId, registry::WeaponRegistry};

// ============================================================================
// 1. Extended 8-Tier Sharpness Tables (GOT-redirected in MHGU 1.4 main .data)
// ============================================================================

#[repr(C, align(4))]
struct RawTable([f32; 8]);
#[repr(C, align(4))]
struct ElemTable([f32; 8]);
#[repr(C, align(4))]
struct SweetspotTable([[f32; 6]; 8]);

static RAW_SHARP_8: RawTable = RawTable([0.50, 0.75, 1.00, 1.05, 1.20, 1.32, 1.39, 1.50]);

static ELEM_SHARP_8: ElemTable = ElemTable([0.25, 0.50, 0.75, 1.00, 1.0625, 1.125, 1.20, 1.35]);

static SWEETSPOT_8X6: SweetspotTable = SweetspotTable([
    [0.6, 0.6, 0.7, 1.0, 1.05, 0.3], // 0: Red
    [0.6, 0.6, 0.7, 1.0, 1.05, 0.3], // 1: Orange
    [0.6, 0.6, 0.7, 1.0, 1.05, 0.3], // 2: Yellow
    [1.0, 1.0, 1.0, 1.0, 1.05, 0.3], // 3: Green
    [1.0, 1.0, 1.0, 1.0, 1.05, 0.3], // 4: Blue
    [1.0, 1.0, 1.0, 1.0, 1.05, 0.3], // 5: White
    [1.0, 1.0, 1.0, 1.0, 1.05, 0.3], // 6: Purple
    [1.0, 1.0, 1.0, 1.0, 1.05, 0.3], // 7: Cyan (空斩)
]);

// MHGU 1.4 main GOT slots & original .rodata addresses
const GOT_ELEM_SHARP: u32 = 0x183a9f0;
const GOT_RAW_SHARP: u32 = 0x183a9f4;
const GOT_SWEETSPOT: u32 = 0x183aa00;
const ORIG_ELEM_SHARP: u32 = 0x1624b68;
const ORIG_RAW_SHARP: u32 = 0x1624b4c;
const ORIG_SWEETSPOT: u32 = 0x1624a8c;

// Option A: Frontier MHF-ZZ authentic Cyan (#86F4F4, RGB 134, 244, 244)
const CYAN_R: u32 = 0x86;
const CYAN_G: u32 = 0xF4;
const CYAN_B: u32 = 0xF4;

const TONFA: u16 = 4356;
const CURVE: u32 = 147;
const READY: Ordering = Ordering::Acquire;
static ENABLED: AtomicBool = AtomicBool::new(false);
static CURVE_DATA: [AtomicU32; 5] = [const { AtomicU32::new(0) }; 5];
static PANEL: AtomicU32 = AtomicU32::new(0);
static TONFA_PANEL: AtomicU32 = AtomicU32::new(0);
static PANEL_TITLE: AtomicU32 = AtomicU32::new(0);
static TONFA_TITLE: AtomicU32 = AtomicU32::new(0);
static CURVE_LAYOUT: AtomicU32 = AtomicU32::new(0);
static HUD0_LAYOUT: AtomicU32 = AtomicU32::new(0);
static HUD0_IS_CYAN: AtomicBool = AtomicBool::new(false);
static HUD0_WAS_TINTED: AtomicBool = AtomicBool::new(false);

// Equipment detail (`menu_equipDetail.gui`): detached Cyan bar polygon + per-Pol_bar6 descriptors.
// `DETACHED_CYAN_POLY` is allocated once via `0xa4d0a0` and NEVER linked into any GUI tree,
// so it has its own GPU vertex buffer (`+0xbc`) and can never break `0x5456e4` cleanup.
static DETACHED_CYAN_POLY: AtomicU32 = AtomicU32::new(0);
static IN_DETACHED_DRAW: AtomicBool = AtomicBool::new(false);

const MAX_BAR_SLOTS: usize = 4;
struct CyanBarSlot {
    poly6: AtomicU32,
    owner: AtomicU32,
    purple_px_bits: AtomicU32,
    cyan_end_bits: AtomicU32,
    cyan_color: AtomicU32,
}
impl CyanBarSlot {
    const fn empty() -> Self {
        Self {
            poly6: AtomicU32::new(0),
            owner: AtomicU32::new(0),
            purple_px_bits: AtomicU32::new(0),
            cyan_end_bits: AtomicU32::new(0),
            cyan_color: AtomicU32::new(0),
        }
    }
    fn clear(&self) {
        self.poly6.store(0, Ordering::Relaxed);
        self.owner.store(0, Ordering::Relaxed);
    }
}
static CYAN_BAR_SLOTS: [CyanBarSlot; MAX_BAR_SLOTS] = [
    CyanBarSlot::empty(),
    CyanBarSlot::empty(),
    CyanBarSlot::empty(),
    CyanBarSlot::empty(),
];
static NEXT_BAR_SLOT: AtomicU32 = AtomicU32::new(0);

const VTABLE_POLY_A: u32 = 0x178fc48;
const VTABLE_POLY_B: u32 = 0x176c744;
const VTABLE_TEX: u32 = 0x178fcc8;
const HUD_SHARPNESS_GROUP: u32 = 5;
const DETAIL_SHARPNESS_GROUP: u32 = 2;
const DETAIL_POL_BAR0: u32 = 12;
const DETAIL_POL_BAR6: u32 = 18;
const SKILL_MINDS_EYE: u32 = 87;

#[inline]
unsafe fn read<T: Copy>(ptr: u32, off: u32) -> T {
    unsafe { ((ptr + off) as *const T).read_unaligned() }
}

#[inline]
unsafe fn write<T>(ptr: u32, off: u32, val: T) {
    unsafe { ((ptr + off) as *mut T).write_unaligned(val) };
}

#[inline]
unsafe fn actor_grade(actor: u32) -> u32 {
    if actor == 0 {
        return 0;
    }
    unsafe { read::<u32>(actor, 0x13f0) }
}

#[inline]
unsafe fn local_hunter() -> u32 {
    unsafe {
        let base = forge::mem::text_addr();
        let manager = read::<u32>(base, 0x1885b58);
        if manager == 0 {
            return 0;
        }
        let get_local: unsafe extern "C" fn(u32) -> u32 = core::mem::transmute(base + 0x276278);
        get_local(manager)
    }
}

/// Auto-detect MHGU's live `MtColor` byte order (ABGR vs ARGB) from a known red color.
fn cyan_color_from_red(red_sample: u32) -> u32 {
    let b0 = red_sample & 0xff;
    let b2 = (red_sample >> 16) & 0xff;
    if b0 > b2 {
        // ABGR: memory bytes [R, G, B, A]
        0xff00_0000 | (CYAN_B << 16) | (CYAN_G << 8) | CYAN_R
    } else {
        // ARGB: memory bytes [B, G, R, A]
        0xff00_0000 | (CYAN_R << 16) | (CYAN_G << 8) | CYAN_B
    }
}

unsafe fn cyan_color_global() -> u32 {
    unsafe {
        let base = forge::mem::text_addr();
        let palette = read::<u32>(base, 0x1899458);
        if palette != 0 {
            let get_col: unsafe extern "C" fn(u32, u32) -> u32 =
                core::mem::transmute(base + 0x560e90);
            let red = get_col(palette, 3);
            if (red & 0xff) != ((red >> 16) & 0xff) {
                return cyan_color_from_red(red);
            }
        }
        0xff00_0000 | (CYAN_R << 16) | (CYAN_G << 8) | CYAN_B
    }
}

unsafe fn gui_group(layout: u32, index: u32) -> u32 {
    unsafe {
        let count = read::<u32>(layout, 664);
        if index < count {
            if read::<u32>(layout, 248) == 0 {
                return 0;
            }
        } else if index - count >= read::<u32>(layout, 648) || read::<u32>(layout, 660) == 0 {
            return 0;
        }
        let get_group: unsafe extern "C" fn(u32, u32) -> u32 =
            core::mem::transmute(forge::mem::text_addr() + 0x544fe8);
        get_group(layout, index)
    }
}

unsafe fn gui_member(group_node: u32, part: u32) -> u32 {
    unsafe {
        if group_node == 0 {
            return 0;
        }
        let member_count: unsafe extern "C" fn(u32) -> u32 =
            core::mem::transmute(forge::mem::text_addr() + 0xa38ffc);
        let count = member_count(group_node);
        if part >= count {
            return 0;
        }
        let members = read::<u32>(group_node, 216);
        if members == 0 {
            return 0;
        }
        read::<u32>(members, part * 4)
    }
}

unsafe fn set_obj_color(obj: u32, color: u32) {
    unsafe {
        let set_col: unsafe extern "C" fn(u32, *const u32) =
            core::mem::transmute(forge::mem::text_addr() + 0xa4e074);
        set_col(obj, &color);
    }
}

unsafe fn set_vertex_color(obj: u32, idx: u32, color: u32) {
    unsafe {
        let set_vcol: unsafe extern "C" fn(u32, *const u32, u32) =
            core::mem::transmute(forge::mem::text_addr() + 0xa4e0b8);
        set_vcol(obj, &color, idx);
    }
}

unsafe fn set_poly_size(poly: u32, size: [f32; 2]) {
    unsafe {
        let set_sz: unsafe extern "C" fn(u32, *const f32) =
            core::mem::transmute(forge::mem::text_addr() + 0xa4e214);
        set_sz(poly, size.as_ptr());
    }
}

// Category is a GU equipment record field. w17's catalogue ID lives in
// the extension inventory, while a native cat 17 record is a bow.
// Keep the family tag through combat and both display paths.
const FLAME: u16 = 0x8000;
// Raw-only Harudomerugu. Never forward this family to composite effects.
const SILVER: u16 = 0x4000;
unsafe fn native_record(p: u32) -> u16 {
    if p == 0 {return 0;}
    let cat = unsafe { read::<u16>(p, 4) } & 31;
    match (unsafe { read::<u16>(p, 6) }, cat) {
        (249, 8 | 9 | 10 | 14) => SILVER | cat,
        (234, 10 | 14 | 16 | 17 | 19) => cat,
        (248, 9 | 11 | 14 | 15 | 16 | 17 | 18) => FLAME | cat,
        _ => 0,
    }
}
fn cyan_weapon(code:u16)->bool {
    if code & SILVER != 0 { matches!(code & 31, 8|9|10|14) }
    else if code & FLAME != 0 { matches!(code & 31, 9|14|15|16|18) }
    else {matches!(code, 10|14|16|19|TONFA)}
}
fn weapon(actor: u32) -> u16 {
    if actor == 0 || !mhgu_sdk::service::on_game_thread() {
        return 0;
    }
    unsafe {
        if actor == local_hunter()
            && let Some(reg) = WeaponRegistry::current()
            && let Some(instance) = reg.equipped_instance()
        {
            return if instance.equipment.get() == TONFA {
                TONFA
            } else {
                0
            };
        }
        let holder = read::<u32>(actor, 0x13c4);
        if holder == 0 {
            return 0;
        }
        let slot: unsafe extern "C" fn(u32, u32) -> u32 =
            core::mem::transmute(forge::mem::text_addr() + 0xdf814);
        native_record(slot(holder + 4, 0))
    }
}
fn has_cyan_curve(actor: u32) -> bool {
    ENABLED.load(READY) && cyan_weapon(weapon(actor))
}
fn cyan(actor: u32) -> bool {
    (unsafe { actor_grade(actor) == 7 }) && has_cyan_curve(actor)
}

#[forge::hook(offset = 0x12db78)]
unsafe fn kireaji_get_row(table: u32, kind: u32) -> u32 {
    let row = original!(table, kind);
    if row == 0 || kind != CURVE || !ENABLED.load(READY) {
        return row;
    }
    // Preserve the original row header and final halfword. The SDK's
    // curve reader and GU's F4724 both consume the seven u16s at +4.
    let values = [
        unsafe { read(row, 0) },
        60 | (80 << 16),
        110 | (240 << 16),
        260 | (310 << 16),
        425 | (unsafe { read::<u32>(row, 16) } & 0xffff0000),
    ];
    for (slot, val) in CURVE_DATA.iter().zip(values) {
        slot.store(val, Ordering::Relaxed);
    }
    CURVE_DATA.as_ptr() as u32
}

#[forge::hook(offset = 0x2864c4)]
unsafe fn has_skill(actor: u32, skill: u32) -> u32 {
    if skill == SKILL_MINDS_EYE && cyan(actor) {
        return 1;
    }
    original!(actor, skill)
}
#[forge::hook(offset = 0x62bb0c)]
unsafe fn slash_gauge_update(widget: u32) -> u32 {
    let layout = if widget != 0 {
        unsafe { read::<u32>(widget, 36) }
    } else {
        0
    };
    let actor = unsafe { local_hunter() };
    let is_cyan = cyan(actor);

    if layout != 0 {
        HUD0_LAYOUT.store(layout, Ordering::Relaxed);
        HUD0_IS_CYAN.store(is_cyan, Ordering::Relaxed);
    }

    if is_cyan {
        // Drive `Anm_sharp` with `sharp_5` / `sharp_5a` (white blade base) for clean Cyan tint.
        unsafe { write::<u32>(actor, 0x13f0, 5) };
        let out = original!(widget);
        unsafe { write::<u32>(actor, 0x13f0, 7) };
        out
    } else {
        original!(widget)
    }
}

/// Tint ONLY currently visible `Anm_sharp` children, preserving every vertex's alpha so
/// hidden flash/edge masks (`Txt_sharpefx`, `Txt_sharpEdge`) remain completely transparent.
unsafe fn tint_sharpness_group_preserve_alpha(layout: u32, tint_color: u32, restore_white: bool) {
    unsafe {
        let base = forge::mem::text_addr();
        let node = gui_group(layout, HUD_SHARPNESS_GROUP);
        if node == 0 {
            return;
        }
        let member_count: unsafe extern "C" fn(u32) -> u32 = core::mem::transmute(base + 0xa38ffc);
        let count = member_count(node);
        let members = read::<u32>(node, 216);
        if members == 0 || count == 0 || count > 32 {
            return;
        }
        let m0 = tint_color & 0xff;
        let m1 = (tint_color >> 8) & 0xff;
        let m2 = (tint_color >> 16) & 0xff;

        for i in 0..count {
            let child = read::<u32>(members, i * 4);
            if child == 0 {
                continue;
            }
            let vt = read::<u32>(child, 0).wrapping_sub(base);
            if !matches!(vt, VTABLE_POLY_A | VTABLE_POLY_B | VTABLE_TEX) {
                continue;
            }
            // Skip hidden nodes (bit 0 = visible) or completely transparent masks (`Txt_sharpefx`)
            if read::<u32>(child, 84) & 1 == 0 {
                continue;
            }
            let orig = read::<[u32; 4]>(child, 0xa4);
            if orig.iter().all(|&c| (c >> 24) == 0) {
                continue;
            }
            for (k, &c) in orig.iter().enumerate() {
                let a = c & 0xff00_0000;
                if a == 0 {
                    continue;
                }
                let out_col = if restore_white {
                    a | 0x00ff_ffff
                } else {
                    let c0 = ((c & 0xff) * m0) / 255;
                    let c1 = (((c >> 8) & 0xff) * m1) / 255;
                    let c2 = (((c >> 16) & 0xff) * m2) / 255;
                    a | c0 | (c1 << 8) | (c2 << 16)
                };
                set_vertex_color(child, k as u32, out_col);
            }
        }
    }
}

#[forge::hook(offset = 0x544358)]
unsafe fn hud_finish(layout: u32) -> u32 {
    let out = original!(layout);
    if layout != 0 && layout == HUD0_LAYOUT.load(Ordering::Relaxed) {
        if HUD0_IS_CYAN.load(Ordering::Relaxed) {
            unsafe {
                let col = cyan_color_global();
                tint_sharpness_group_preserve_alpha(layout, col, false);
            }
            HUD0_WAS_TINTED.store(true, Ordering::Relaxed);
        } else if HUD0_WAS_TINTED.swap(false, Ordering::Relaxed) {
            unsafe { tint_sharpness_group_preserve_alpha(layout, 0xffff_ffff, true) };
        }
    }
    out
}

// ============================================================================
// 7. Hooks: Equipment Detail / Smithy / Status Cyan Bar (Detached Polygon)
// ============================================================================

fn clear_bar_slot(poly6: u32) {
    for slot in &CYAN_BAR_SLOTS {
        if slot.poly6.load(Ordering::Relaxed) == poly6 {
            slot.clear();
        }
    }
}

fn set_bar_slot(poly6: u32, owner: u32, purple_px: f32, cyan_end_px: f32, cyan_color: u32) {
    for slot in &CYAN_BAR_SLOTS {
        let cur = slot.poly6.load(Ordering::Relaxed);
        if cur == poly6 || cur == 0 {
            slot.owner.store(owner, Ordering::Relaxed);
            slot.purple_px_bits
                .store(purple_px.to_bits(), Ordering::Relaxed);
            slot.cyan_end_bits
                .store(cyan_end_px.to_bits(), Ordering::Relaxed);
            slot.cyan_color.store(cyan_color, Ordering::Relaxed);
            slot.poly6.store(poly6, Ordering::Release);
            return;
        }
    }
    let idx = (NEXT_BAR_SLOT.fetch_add(1, Ordering::Relaxed) as usize) % MAX_BAR_SLOTS;
    let slot = &CYAN_BAR_SLOTS[idx];
    slot.owner.store(owner, Ordering::Relaxed);
    slot.purple_px_bits
        .store(purple_px.to_bits(), Ordering::Relaxed);
    slot.cyan_end_bits
        .store(cyan_end_px.to_bits(), Ordering::Relaxed);
    slot.cyan_color.store(cyan_color, Ordering::Relaxed);
    slot.poly6.store(poly6, Ordering::Release);
}

unsafe fn get_or_create_detached_poly() -> u32 {
    let existing = DETACHED_CYAN_POLY.load(Ordering::Acquire);
    if existing != 0 {
        return existing;
    }
    unsafe {
        let create_poly: unsafe extern "C" fn() -> u32 =
            core::mem::transmute(forge::mem::text_addr() + 0xa4d0a0);
        let poly = create_poly();
        if poly != 0 {
            DETACHED_CYAN_POLY.store(poly, Ordering::Release);
        }
        poly
    }
}

// SDK details_with_stats sends the registered title before preparing
// its zero-filled record. Only that panel is eligible for scratch reads.
#[forge::hook(offset = 0x56ea08)]
unsafe fn panel_identity(panel: u32, group: u32, part: u32, name: u32) -> u32 {
    if group == 17 && part == 3 && panel != 0 {
        // JSON registrations belong to the SDK. Capture its static title
        // pointer without relying on locale or dereferencing foreign text.
        PANEL_TITLE.store(name, Ordering::Relaxed);
        TONFA_PANEL.store(if name != 0 { panel } else { 0 }, Ordering::Release);
    }
    original!(panel, group, part, name)
}
unsafe fn displayed(panel: u32, record: u32) -> u16 {
    let cat = unsafe { native_record(record) };
    if cat != 0 || panel == 0 || record == 0 || panel != TONFA_PANEL.load(READY) {
        return cat;
    }
    // Bind the title only inside records::with_record, using the registered
    // model and the unique stat tuple of 4356. Recheck each comparison side.
    let name = PANEL_TITLE.load(READY);
    let bound = TONFA_TITLE.load(READY);
    if name == 0 || (bound != 0 && name != bound) {
        return 0;
    }
    let Some((entry, level)) = WeaponRegistry::current().and_then(|r| {
        let id = EquipmentId::new(TONFA)?;
        if r.model(id)?.model != c"weapon\\disu107\\w17\\wh673" {
            return None;
        }
        Some((r.equipment(id)?, r.level(id, 0)?))
    }) else {
        return 0;
    };
    unsafe {
        let stat = |off| {
            core::mem::transmute::<u32, unsafe extern "C" fn(u32) -> u32>(
                forge::mem::text_addr() + off,
            )(record)
        };
        let get = |off| {
            core::mem::transmute::<u32, unsafe extern "C" fn(u32, u32) -> u32>(
                forge::mem::text_addr() + off,
            )
        };
        if read::<u32>(record, 4) == 0
            && level.sharpness_type as u32 == CURVE
            && stat(0xdb7e0) == level.attack as u32
            && stat(0xdb88c) == level.affinity as u32
            && stat(0xdb900) == level.sharpness_level as u32
            && get(0xdb984)(record, 0) == entry.elements[0].id() as u32
            && get(0xdba5c)(record, 0) == level.element_values[0] as u32
        {
            TONFA_TITLE.store(name, Ordering::Release);
            return TONFA;
        }
    }
    0
}
// 57FA00 prepares attack before 57FA0C draws sharpness. Native
// element labels arrive too late (57FB50) to identify this bar.
#[forge::hook(offset = 0x585910)]
unsafe fn prepare_bar(panel: u32, record: u32, other: u32, group: u32, a: u32, b: u32) -> u32 {
    let result = original!(panel, record, other, group, a, b);
    crate::gear::mark_display(panel, unsafe { crate::gear::displayed(panel, record) });
    result
}
fn mark_display(panel: u32, cat: u16) {
    let own = cyan_weapon(cat);
    PANEL.store(if own { panel } else { 0 }, Ordering::Relaxed);
    CURVE_LAYOUT.store(
        if own && panel != 0 {
            unsafe { read(panel, 36) }
        } else {
            0
        },
        Ordering::Release,
    );
}

// Width is a hard-float s0 argument. Capture it before the Rust ABI,
// then restore s0 for the original trampoline, with no soft-float shim.
static WIDTH_ORIG: AtomicU32 = AtomicU32::new(0);
#[unsafe(naked)]
unsafe extern "C" fn bar_width() {
    core::arch::naked_asm!(".arm","vmov r3,s0","b {draw}", draw=sym width);
}
#[unsafe(naked)]
unsafe extern "C" fn original_width(_: u32, _: u32, _: u32, _: u32, _: u32) -> u32 {
    core::arch::naked_asm!(".arm", "vmov s0,r3", "ldr ip,[sp]", "bx ip");
}
extern "C" fn width(layout: u32, group: u32, part: u32, bits: u32) -> u32 {
    let result = unsafe { original_width(layout, group, part, bits, WIDTH_ORIG.load(READY)) };
    if group != DETAIL_SHARPNESS_GROUP || part != DETAIL_POL_BAR6 || layout == 0 {
        return result;
    }
    let own = CURVE_LAYOUT.swap(0, Ordering::AcqRel) == layout;
    let panel = PANEL.swap(0, Ordering::Relaxed);
    unsafe {
        let group = gui_group(layout, group);
        let poly6 = gui_member(group, part);
        if poly6 == 0 {
            return result;
        }
        clear_bar_slot(poly6);
        if own && panel != 0 && read::<u32>(panel, 36) == layout && ENABLED.load(READY) {
            let poly0 = gui_member(group, DETAIL_POL_BAR0);
            if poly0 == 0 {
                return result;
            }
            let bar_full_w = read::<f32>(panel, 192);
            let pol6_w = f32::from_bits(bits);
            let pol6_h = read::<f32>(poly6, 0xb8);
            let scale = bar_full_w / 450.;
            let purple_px = (355. * scale) as u32 as f32;
            let cyan_end_px = pol6_w.min((425. * scale) as u32 as f32);
            if cyan_end_px > purple_px + 0.5 && pol6_h > 0. {
                let red = read::<u32>(poly0, 0xa4);
                let col = if red & 255 != ((red >> 16) & 255) {
                    cyan_color_from_red(red)
                } else {
                    cyan_color_global()
                };
                let owner = read::<u32>(poly6, 116);
                set_poly_size(poly6, [purple_px, pol6_h]);
                set_bar_slot(poly6, owner, purple_px, cyan_end_px, col);
            }
        }
    }
    result
}
#[forge::hook(offset = 0xa4e7b4)]
unsafe fn polygon_draw(poly: u32, ctx: u32) -> u32 {
    if poly != 0 && !IN_DETACHED_DRAW.load(Ordering::Relaxed) {
        for slot in &CYAN_BAR_SLOTS {
            if slot.poly6.load(Ordering::Acquire) == poly {
                unsafe {
                    if read::<u32>(poly, 116) != slot.owner.load(Ordering::Relaxed) {
                        slot.clear();
                        break;
                    }
                    let purple_px = f32::from_bits(slot.purple_px_bits.load(Ordering::Relaxed));
                    let cyan_end_px = f32::from_bits(slot.cyan_end_bits.load(Ordering::Relaxed));
                    let orig_h = read::<f32>(poly, 0xb8);
                    let cyan_w = cyan_end_px - purple_px;
                    if !purple_px.is_finite()
                        || !cyan_end_px.is_finite()
                        || !orig_h.is_finite()
                        || cyan_w <= 0.5
                    {
                        break;
                    }

                    // Always enforce Pol_bar6 width == purple_px at draw time so Purple never
                    // bleeds into [purple_px .. cyan_end_px].
                    let cur_w = read::<f32>(poly, 0xb4);
                    if (cur_w - purple_px).abs() > 0.25 {
                        set_poly_size(poly, [purple_px, orig_h]);
                    }

                    let align = read::<u32>(poly, 0xa0);
                    let cyan_col = slot.cyan_color.load(Ordering::Relaxed);
                    let cyan_poly = get_or_create_detached_poly();

                    if (align & 3) == 0 && cyan_poly != 0 {
                        // Draw Purple [0 .. purple_px] first
                        let res = original!(poly, ctx);

                        // Then draw Cyan strip [purple_px .. cyan_end_px] right beside/on top of it
                        let mut mat = read::<[f32; 16]>(poly, 0x10);
                        mat[12] += purple_px * mat[0];
                        mat[13] += purple_px * mat[1];
                        mat[14] += purple_px * mat[2];
                        write::<[f32; 16]>(cyan_poly, 0x10, mat);
                        write::<u32>(cyan_poly, 0x54, read::<u32>(poly, 0x54));
                        write::<u32>(cyan_poly, 0xa0, align);
                        let tail_state = read::<[u32; 13]>(poly, 0xcc);
                        write::<[u32; 13]>(cyan_poly, 0xcc, tail_state);

                        set_obj_color(cyan_poly, cyan_col);
                        set_poly_size(cyan_poly, [cyan_w, orig_h]);

                        IN_DETACHED_DRAW.store(true, Ordering::Relaxed);
                        original!(cyan_poly, ctx);
                        IN_DETACHED_DRAW.store(false, Ordering::Relaxed);
                        return res;
                    } else if cyan_poly != 0 {
                        // Fallback for non-left-aligned polygons: draw full Cyan behind Purple
                        let mat = read::<[u32; 16]>(poly, 0x10);
                        write::<[u32; 16]>(cyan_poly, 0x10, mat);
                        write::<u32>(cyan_poly, 0x54, read::<u32>(poly, 0x54));
                        write::<u32>(cyan_poly, 0xa0, align);
                        let tail_state = read::<[u32; 13]>(poly, 0xcc);
                        write::<[u32; 13]>(cyan_poly, 0xcc, tail_state);

                        set_obj_color(cyan_poly, cyan_col);
                        set_poly_size(cyan_poly, [cyan_end_px, orig_h]);

                        IN_DETACHED_DRAW.store(true, Ordering::Relaxed);
                        original!(cyan_poly, ctx);
                        IN_DETACHED_DRAW.store(false, Ordering::Relaxed);
                    }
                }
                break;
            }
        }
    }
    original!(poly, ctx)
}

pub(super) fn install() {
    let base = forge::mem::text_addr();
    let slots = [
        (
            GOT_RAW_SHARP,
            ORIG_RAW_SHARP,
            RAW_SHARP_8.0.as_ptr() as u32,
            7,
        ),
        (
            GOT_ELEM_SHARP,
            ORIG_ELEM_SHARP,
            ELEM_SHARP_8.0.as_ptr() as u32,
            7,
        ),
        (
            GOT_SWEETSPOT,
            ORIG_SWEETSPOT,
            SWEETSPOT_8X6.0.as_ptr() as u32,
            42,
        ),
    ];
    unsafe {
        if slots.iter().any(|&(off, orig, new, n)| {
            read::<u32>(base, off) != base + orig
                || (0..n).any(|i| read::<u32>(base + orig, 4 * i) != read::<u32>(new, 4 * i))
        }) {
            forge::log::prelude::error!("em107 incompatible sharpness tables");
            return;
        }
        for (slot, _, new, _) in slots {
            write(base, slot, new)
        }
        if slots
            .iter()
            .any(|&(off, _, new, _)| read::<u32>(base, off) != new)
        {
            return;
        }
        let mut trampoline = core::ptr::null();
        forge::sys::hook::forge_hook_create(
            (base + 0x546afc) as *const _,
            bar_width as *const _,
            &mut trampoline,
        );
        WIDTH_ORIG.store(trampoline as u32, Ordering::Release);
    }
    forge::install_hook!(base, kireaji_get_row);
    forge::install_hook!(base, has_skill);
    forge::install_hook!(base, slash_gauge_update);
    forge::install_hook!(base, hud_finish);
    forge::install_hook!(base, polygon_draw);
    forge::install_hook!(base, panel_identity);
    forge::install_hook!(base, prepare_bar);
    bridge::install(base);
    okiko::install(base);
    ENABLED.store(true, Ordering::Release);
}
