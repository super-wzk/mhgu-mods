use alloc::vec::Vec;
use core::sync::atomic::{AtomicBool, AtomicU32, Ordering};
use mhgu_sdk::{
    particle::{self, Anchor, Bank, DrawModel, ModelRenderer},
    sync::Shared,
};

const ROUTES: &[u8] = &[0, 0, 1, 0, 1, 0, 1, 0, 2, 0, 1, 0,
    3, 0, 1, 0, 4, 0, 1, 0, 5, 0, 1, 0];
static FORT: Bank = Bank::new(c"effect\\pel\\ash3\\fort_event", ROUTES);
// A native emitter address can be reused before its former owner's next tick.
static SCENERY: Shared<[(u32, u32); 8]> = Shared::new([(0, 0); 8]);
static PRIMARY: Bank = Bank::new(c"effect\\pel\\shen\\projectile", ROUTES);
static SECONDARY: Bank = Bank::new(c"effect\\pel\\shen\\secondary", ROUTES);

#[derive(Clone, Copy)]
struct Packet {
    matrix: [f32; 16],
    color: u32,
    uv: [f32; 2],
    billboard: bool,
}
static LIVE: Shared<Vec<(u32, Option<Packet>)>> = Shared::new(Vec::new());
static OBSERVING: AtomicBool = AtomicBool::new(false);
static RENDERING: AtomicBool = AtomicBool::new(false);
// Retain a single real primary unit for the first emission-to-draw trace.
static TRACED_REQUEST: AtomicBool = AtomicBool::new(false);
static TRACED_UNIT: AtomicU32 = AtomicU32::new(0);
static TRACED_CALLBACK: AtomicBool = AtomicBool::new(false);
static TRACED_DRAW: AtomicBool = AtomicBool::new(false);
static TRACED_SUBMIT: AtomicBool = AtomicBool::new(false);
static RENDERER: ModelRenderer = ModelRenderer { matches, draw };

fn forget(unit: u32) -> bool {
    LIVE.with(|live| {
        let Some(index) = live.iter().position(|&(key, _)| key == unit) else {
            return false;
        };
        live.swap_remove(index);
        true
    })
}

extern "C" fn released(unit: u32) {
    SCENERY.with(|slots| {
        for (current, _) in slots {
            if *current == unit { *current = 0; }
        }
    });
    forget(unit);
}

unsafe fn read<T: Copy>(address: u32, offset: u32) -> T {
    unsafe { ((address + offset) as *const T).read_unaligned() }
}

unsafe extern "C" fn matches(params: u32) -> bool {
    const PREFIX: &[u8] = b"effect\\mod\\shen\\";
    let path = unsafe { core::slice::from_raw_parts((params + 80) as *const u8, 64) };
    if path.starts_with(b"effect\\mod\\ash3\\fort_event_") { return true; }
    path.strip_prefix(PREFIX)
        .is_some_and(|name| name.starts_with(b"projectile_") || name.starts_with(b"secondary_"))
}

unsafe fn packet_for(generator: u32) -> Option<(u32, Packet)> {
    let child: u32 = unsafe { read(generator, 8) };
    if child == 0 {
        return None;
    }
    // emit_tracked allocates the base emitter (328900). Its native child
    // constructor 3273F0 stores the emitter at +210. Follow the emitter's
    // two live child slots, as Lucent does, independent of the child class.
    LIVE.with(|live| {
        live.iter()
            .find(|&&(unit, _)| unsafe {
                read::<u32>(unit, 0x150) == child || read::<u32>(unit, 0x154) == child
            })
            .and_then(|&(unit, packet)| packet.map(|packet| (unit, packet)))
    })
}

unsafe extern "C" fn draw(native: DrawModel, generator: u32, _: u32, context: u32, gain: u32) -> u32 {
    unsafe {
        let sample = packet_for(generator);
        let particle: u32 = read(generator, 0xb0);
        if TRACED_UNIT.load(Ordering::Relaxed) != 0 && !TRACED_CALLBACK.swap(true, Ordering::Relaxed) {
            let child: u32 = read(generator, 8);
            let emitter = sample.map_or(0, |(unit, _)| unit);
            let count: u16 = read(generator, 0xd0);
            forge::log::prelude::info!(
                "shen-gaoren: acid callback child={child:#x} emitter={emitter:#x} particle={particle:#x} count={count}"
            );
        }
        let Some((unit, packet)) = sample else { return 0 };
        if particle == 0 || read::<u32>(particle, 4) != 0 || read::<u16>(generator, 0xd0) != 1 {
            return 0;
        }
        let position = [packet.matrix[12], packet.matrix[13], packet.matrix[14], 0.];
        for (pose, color) in [(0x20, 0xf0), (0x30, 0xf4)] {
            ((particle + pose) as *mut [f32; 4]).write_unaligned(position);
            ((particle + color) as *mut u32).write_unaligned(packet.color);
        }
        if unit == TRACED_UNIT.load(Ordering::Relaxed)
            && !TRACED_DRAW.swap(true, Ordering::Relaxed)
        {
            forge::log::prelude::info!(
                "shen-gaoren: acid draw unit={unit:#x} generator={generator:#x} pos={position:?} rgba={:08x}",
                packet.color
            );
        }
        native(generator, context, gain)
    }
}

// Keep the native submission and material state. These are the two neutral
// type-5 carrier paths whose texture offsets must come from the FU sample.
#[unsafe(no_mangle)]
unsafe extern "C" fn shen_fx_draw_packet(
    generator: u32,
    context: u32,
    transform: *mut [f32; 16],
    uv: *mut [u32; 9],
) {
    unsafe {
        let params: u32 = read(generator, 52);
        if params == 0 || !matches(params) {
            return;
        }
        let Some((unit, packet)) = packet_for(generator) else { return };
        let mut matrix = packet.matrix;
        if packet.billboard {
            if read::<u32>(context, 0xd7c) & !15 == 0 {
                return;
            }
            let inverse_view: unsafe extern "C" fn(*mut [f32; 16], u32) =
                core::mem::transmute(forge::mem::text_addr() + 0xa57e4c);
            let mut basis = [0.; 16];
            inverse_view(&mut basis, context);
            for column in 0..3 {
                for row in 0..3 {
                    matrix[4 * column + row] = basis[row] * packet.matrix[4 * column]
                        + basis[4 + row] * packet.matrix[4 * column + 1]
                        + basis[8 + row] * packet.matrix[4 * column + 2];
                }
            }
        }
        if unit == TRACED_UNIT.load(Ordering::Relaxed)
            && !TRACED_SUBMIT.swap(true, Ordering::Relaxed)
        {
            forge::log::prelude::info!(
                "shen-gaoren: acid submit unit={unit:#x} uv={:?} billboard={}",
                packet.uv, packet.billboard
            );
        }
        transform.write_unaligned(matrix);
        uv.write_unaligned([packet.uv[0].to_bits(), packet.uv[1].to_bits(), 0, 0, 0, 0, 0, 0, 4]);
    }
}

fn bind_renderer() {
    if !OBSERVING.load(Ordering::Acquire) && particle::observe_release(released) {
        OBSERVING.store(true, Ordering::Release);
    }
    if !RENDERING.load(Ordering::Acquire) && particle::bind_model(&RENDERER) {
        RENDERING.store(true, Ordering::Release);
    }
}

#[unsafe(no_mangle)]
extern "C" fn ash_fx_preload() {
    bind_renderer();
    unsafe { FORT.preload(); }
}

#[unsafe(no_mangle)]
extern "C" fn shen_fx_preload() {
    bind_renderer();
    unsafe {
        PRIMARY.preload();
        SECONDARY.preload();
    }
}

#[unsafe(no_mangle)]
unsafe extern "C" fn shen_fx_emit(bank: u32, route: u32, position: *const [f32; 3]) -> u32 {
    let observing = OBSERVING.load(Ordering::Acquire);
    let rendering = RENDERING.load(Ordering::Acquire);
    let primary = bank == 0;
    let bank = match bank { 0 => &PRIMARY, 2 => &FORT, _ => &SECONDARY };
    if primary && !TRACED_REQUEST.swap(true, Ordering::Relaxed) {
        let pel = unsafe { bank.resource() };
        forge::log::prelude::info!(
            "shen-gaoren: acid request selector={route} pel={pel:#x} observer={observing} renderer={rendering}"
        );
    }
    if !observing || !rendering {
        return 0;
    }
    let mut unit = 0;
    unsafe {
        let position = position.read();
        bank.emit_tracked(route as usize, Anchor::World(position, 0), |accepted| {
            LIVE.with(|live| live.push((accepted, None)));
            unit = accepted;
            if primary && TRACED_UNIT.compare_exchange(0, unit, Ordering::Relaxed, Ordering::Relaxed).is_ok() {
                forge::log::prelude::info!(
                    "shen-gaoren: acid emit unit={unit:#x} selector={route} pos={position:?}"
                );
            }
        });
    }
    unit
}

#[unsafe(no_mangle)]
unsafe extern "C" fn shen_fx_publish(
    unit: u32,
    matrix: *const [f32; 16],
    color: u32,
    uv: *const [f32; 2],
    billboard: u32,
) -> i32 {
    let packet = Packet {
        matrix: unsafe { matrix.read() },
        color,
        uv: unsafe { uv.read() },
        billboard: billboard != 0,
    };
    let live_unit = LIVE.with(|live| {
        let Some((_, slot)) = live.iter_mut().find(|(key, _)| *key == unit) else {
            return false;
        };
        *slot = Some(packet);
        true
    });
    if live_unit {
        // GU also uses the emitter pose before dispatching a model draw.
        let position = [packet.matrix[12], packet.matrix[13], packet.matrix[14]];
        unsafe { particle::move_world_unit(unit, position) };
    }
    i32::from(live_unit)
}

#[unsafe(no_mangle)]
extern "C" fn shen_fx_stop(unit: u32) {
    if forget(unit) {
        unsafe { particle::stop_unit(unit) };
    }
}

// Slots 0..3 belong to the gate, slots 4..7 to independent falling stones.
#[unsafe(no_mangle)]
unsafe extern "C" fn ash_model(slot: usize, route: u32, matrix: *const [f32; 16]) {
    let (unit, old) = SCENERY.with(|s| s[slot]);
    if unit != 0 && (matrix.is_null() || old != route) {
        SCENERY.with(|s| s[slot].0 = 0);
        shen_fx_stop(unit);
    }
    if matrix.is_null() { return; }
    let uv = [0., 0.];
    unsafe {
        if unit != 0 && old == route &&
            shen_fx_publish(unit, matrix, 0xffffffff, &uv, 0) != 0 { return; }
        let pos = [(*matrix)[12], (*matrix)[13], (*matrix)[14]];
        let next = shen_fx_emit(2, route, &pos);
        if next != 0 && shen_fx_publish(next, matrix, 0xffffffff, &uv, 0) != 0 {
            SCENERY.with(|s| s[slot] = (next, route));
        }
    }
}

#[unsafe(no_mangle)]
unsafe extern "C" fn ash_plume(position: *const [f32; 3]) {
    unsafe { FORT.emit(5, Anchor::World(position.read(), 0)); }
}
