//! Shell01's PEL 91 has two persistent type-5 generators. PEL 2303
//! uses the same MOD for fragments, but a different mesh group.
extern crate alloc;
use self::alloc::vec::Vec;
use core::sync::atomic::{AtomicBool, AtomicU32, Ordering};
use mhgu_sdk::{
    sync::Shared,
    weapon::style::particle::{self, DrawModel, ModelRenderer},
};

struct Spike {
    shell: u32,
    unit: u32,
    drawn: bool,
    // After stop, the key is only for the release notification. Never
    // dereference it again, even if a delayed generator is still drawn.
    stopped: Option<[u32; 2]>,
}

static SPIKES: Shared<Vec<Spike>> = Shared::new(Vec::new());
static OBSERVING: AtomicBool = AtomicBool::new(false);
static RENDERING: AtomicBool = AtomicBool::new(false);
static RENDERER: ModelRenderer = ModelRenderer { matches, draw };
static SAMPLES: AtomicU32 = AtomicU32::new(0);
static LATE_DRAW: AtomicBool = AtomicBool::new(false);

pub fn bind() {
    if !OBSERVING.load(Ordering::Acquire) && particle::observe_release(released) {
        OBSERVING.store(true, Ordering::Release);
    }
    if OBSERVING.load(Ordering::Acquire) && !RENDERING.load(Ordering::Acquire)
        && particle::bind_model(&RENDERER)
    {
        RENDERING.store(true, Ordering::Release);
    }
}

extern "C" fn released(unit: u32) {
    SPIKES.with(|list| {
        if let Some(i) = list.iter().position(|s| s.unit == unit) {
            list.swap_remove(i);
        }
    });
}

#[unsafe(no_mangle)]
extern "C" fn moru_clear_spikes() {
    SPIKES.with(Vec::clear);
    SAMPLES.store(0, Ordering::Relaxed);
    LATE_DRAW.store(false, Ordering::Relaxed);
}

#[unsafe(no_mangle)]
extern "C" fn moru_track_spike(shell: u32, unit: u32) {
    if OBSERVING.load(Ordering::Acquire) {
        SPIKES.with(|list| {
            list.retain(|s| s.unit != unit && (s.shell != shell || s.stopped.is_some()));
            list.push(Spike { shell, unit, drawn: false, stopped: None });
        });
    }
}

unsafe fn word(base: u32, offset: u32) -> u32 {
    unsafe { ((base + offset) as *const u32).read_unaligned() }
}

// Same GU child pairing as Shen's packet_for. Only read a live parent
// inside the lock shared with its SDK release notification.
unsafe fn children(unit: u32) -> [u32; 2] {
    unsafe { [word(unit, 0x150), word(unit, 0x154)] }
}

#[unsafe(no_mangle)]
extern "C" fn moru_stop_spike(shell: u32, unit: u32) -> u32 {
    let live = SPIKES.with(|list| {
        let s = list.iter_mut().find(|s| s.shell == shell && s.unit == unit && s.stopped.is_none())?;
        let pair = unsafe { children(unit) };
        s.stopped = Some(pair);
        Some((s.drawn, unsafe { word(unit, 12) } & 7, pair))
    });
    let Some((drawn, state, pair)) = live else { return 0 };
    // 43BCC4 skips state 2 if +CA is clear, even though 3FBB30 keeps it.
    // The SDK invokes GU 32A400(unit, 1) directly. Release can be synchronous.
    unsafe { particle::stop_unit(unit) };
    if SAMPLES.fetch_add(1, Ordering::Relaxed) < 3 {
        forge::log::prelude::info!(
            "Moru spike 005 end shell={shell:x} unit={unit:x} state={state} children={pair:x?} drawn={drawn}"
        );
    }
    1
}

unsafe extern "C" fn matches(params: u32) -> bool {
    // Exact em152_003 units 9/10 model selector. Burst unit 9 uses 0x1164.
    const MODEL: &[u8] = b"effect\\mod\\em\\em152\\em152_000\0";
    unsafe {
        core::slice::from_raw_parts((params + 80) as *const u8, MODEL.len()) == MODEL
            && word(params, 0x100) == 0x3064
    }
}

unsafe extern "C" fn draw(native: DrawModel, generator: u32, _: u32, context: u32, gain: u32) -> u32 {
    let child = unsafe { word(generator, 8) };
    let skip = child != 0 && SPIKES.with(|list| {
        for s in list.iter_mut().rev() {
            let pair = s.stopped.unwrap_or_else(|| unsafe { children(s.unit) });
            if pair.contains(&child) {
                s.drawn = true;
                return s.stopped.is_some();
            }
        }
        false
    });
    if skip {
        if !LATE_DRAW.swap(true, Ordering::Relaxed) {
            forge::log::prelude::info!("Moru spike 005 dropped retired child={child:x}");
        }
        return 0;
    }
    unsafe { native(generator, context, gain) }
}
