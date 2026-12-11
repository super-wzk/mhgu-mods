use core::sync::atomic::{AtomicBool, Ordering};
use mhgu_sdk::{
    sync::Shared,
    weapon::style::particle::{self, Anchor, Bank, DrawModel, ModelRenderer},
};

const ROUTES: &[u8] = &[0, 0, 1, 0, 1, 0, 1, 0];
static BANKS: [Bank; 4] = [
    Bank::new(c"effect\\pel\\yama\\storm", ROUTES),
    Bank::new(c"effect\\pel\\yama\\mist_a", ROUTES),
    Bank::new(c"effect\\pel\\yama\\mist_b", ROUTES),
    Bank::new(c"effect\\pel\\yama\\dust", ROUTES),
];
static READY: AtomicBool = AtomicBool::new(false);
static RENDERER: ModelRenderer = ModelRenderer { matches, draw };
#[derive(Clone, Copy)]
struct Packet {
    matrix: [f32; 16],
    color: u32,
    billboard: bool,
}

#[derive(Clone, Copy)]
struct Emitter {
    unit: u32,
    token: u32,
    packet: Option<Packet>,
}
static UNITS: Shared<[Option<Emitter>; 32]> = Shared::new([None; 32]);
static MATRIX: Shared<Option<(u32, [f32; 16])>> = Shared::new(None);

unsafe extern "C" {
    fn yama_fx_billboard(camera: u32, matrix: *mut [f32; 16]) -> u32;
}

fn forget(unit: u32) -> bool {
    UNITS.with(|units| {
        let Some(slot) = units.iter_mut().find(|slot| slot.is_some_and(|entry| entry.unit == unit)) else { return false };
        *slot = None;
        true
    })
}

extern "C" fn released(unit: u32) {
    forget(unit);
}

unsafe fn read<T: Copy>(address: u32, offset: u32) -> T {
    unsafe { ((address + offset) as *const T).read_unaligned() }
}

unsafe extern "C" fn matches(params: u32) -> bool {
    const PREFIX: &[u8] = b"effect\\mod\\yama\\";
    let path = unsafe { core::slice::from_raw_parts((params + 80) as *const u8, 64) };
    path.strip_prefix(PREFIX)
        .is_some_and(|name| name.starts_with(b"storm_") || name.starts_with(b"mist_"))
}

unsafe extern "C" fn draw(native: DrawModel, generator: u32, _: u32, camera: u32, gain: u32) -> u32 {
    // Same tracked emitter to live child match as the Lucent and Shen renderers.
    let child: u32 = unsafe { read(generator, 8) };
    if child == 0 {
        return 0;
    }
    let packet = UNITS.with(|units| {
        units.iter().flatten().find_map(|entry| {
            if unsafe {
                read::<u32>(entry.unit, 0x150) == child || read::<u32>(entry.unit, 0x154) == child
            } {
                entry.packet
            } else {
                None
            }
        })
    });
    let Some(Packet { mut matrix, color, billboard }) = packet else { return 0 };
    let particle: u32 = unsafe { read(generator, 0xb0) };
    if particle == 0 || unsafe { read::<u32>(particle, 4) != 0 || read::<u16>(generator, 0xd0) != 1 } {
        return 0;
    }
    if billboard && unsafe { yama_fx_billboard(camera, &mut matrix) } == 0 {
        return 0;
    }
    let position = [matrix[12], matrix[13], matrix[14], 0.];
    for (pose, lane_color) in [(0x20, 0xf0), (0x30, 0xf4)] {
        unsafe {
            ((particle + pose) as *mut [f32; 4]).write_unaligned(position);
            ((particle + lane_color) as *mut u32).write_unaligned(color);
        }
    }
    let previous = MATRIX.with(|current| current.replace((generator, matrix)));
    let result = unsafe { native(generator, camera, gain) };
    MATRIX.with(|current| *current = previous);
    result
}

#[unsafe(no_mangle)]
unsafe extern "C" fn yama_fx_matrix(output: *mut [f32; 16], generator: u32) -> u32 {
    MATRIX.with(|slot| {
        let Some((owner, matrix)) = slot else { return 0 };
        if *owner != generator {
            return 0;
        }
        unsafe { output.write_unaligned(*matrix) };
        1
    })
}

#[unsafe(no_mangle)]
extern "C" fn yama_fx_ready(bank: u32) -> u32 {
    if !READY.load(Ordering::Acquire) {
        if !particle::observe_release(released) || !particle::bind_model(&RENDERER) {
            return 0;
        }
        READY.store(true, Ordering::Release);
    }
    let bank = &BANKS[bank as usize - 1];
    unsafe {
        bank.preload();
        u32::from(bank.resource() != 0)
    }
}

#[unsafe(no_mangle)]
unsafe extern "C" fn yama_fx_emit(bank: u32, route: u32, token: u32, index: usize, xyz: *const [f32; 3]) -> u32 {
    let mut unit = 0;
    unsafe {
        BANKS[bank as usize - 1].emit_tracked(route as usize, Anchor::World(xyz.read_unaligned(), 0), |accepted| {
            UNITS.with(|units| {
                let slot = &mut units[index];
                if slot.is_none() {
                    *slot = Some(Emitter { unit: accepted, token, packet: None });
                    unit = accepted;
                }
            });
            if unit == 0 {
                particle::stop_unit(accepted);
            }
        });
    }
    unit
}

#[unsafe(no_mangle)]
extern "C" fn yama_fx_live(index: usize, unit: u32, token: u32) -> u32 {
    u32::from(UNITS.with(|units| units[index].is_some_and(|entry| entry.unit == unit && entry.token == token)))
}

#[unsafe(no_mangle)]
unsafe extern "C" fn yama_fx_publish(index: usize, unit: u32, token: u32, matrix: *const [f32; 16], color: u32, billboard: u32) -> u32 {
    let matrix = unsafe { matrix.read_unaligned() };
    if !UNITS.with(|units| {
        let Some(entry) = units[index].as_mut() else { return false };
        if entry.unit != unit || entry.token != token {
            return false;
        }
        entry.packet = Some(Packet { matrix, color, billboard: billboard != 0 });
        true
    }) {
        return 0;
    }
    unsafe { particle::move_world_unit(unit, [matrix[12], matrix[13], matrix[14]]) };
    1
}

#[unsafe(no_mangle)]
extern "C" fn yama_fx_stop(unit: u32) {
    if forget(unit) {
        unsafe { particle::stop_unit(unit) };
    }
}
