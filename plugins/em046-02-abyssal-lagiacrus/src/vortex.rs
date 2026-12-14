use mhgu_sdk::{
    particle::{self, DrawModel, ModelRenderer},
    sync::Shared,
};

// Same upper bound as the GU shell manager. Only GU's accepted emitters
// are retained. SDK attack handles are never addresses in this table.
static LIVE: Shared<[(u32, [f32; 3]); 144]> = Shared::new([(0, [0.; 3]); 144]);
static RENDERER: ModelRenderer = ModelRenderer { matches, draw };

pub(super) fn register() -> bool {
    if !particle::bind_model(&RENDERER) {
        forge::log::prelude::error!("abyssal-water: particle renderer unavailable");
        return false;
    }
    true
}

#[unsafe(no_mangle)]
extern "C" fn abyssal_vortex_track(unit: u32, position: &[f32; 3]) {
    LIVE.with(|live| {
        if let Some(index) = live.iter().position(|entry| entry.0 == unit)
            .or_else(|| live.iter().position(|entry| entry.0 == 0))
        {
            live[index] = (unit, *position);
        }
    });
}

#[unsafe(no_mangle)]
extern "C" fn abyssal_vortex_forget(unit: u32) {
    LIVE.with(|live| {
        if let Some(entry) = live.iter_mut().find(|entry| entry.0 == unit) {
            entry.0 = 0;
        }
    });
}

unsafe extern "C" fn matches(params: u32) -> bool {
    let path = unsafe { core::slice::from_raw_parts((params + 80) as *const u8, 64) };
    path.starts_with(b"water\\aafx\\m001\0") || path.starts_with(b"water\\aafx\\m002\0")
}

unsafe extern "C" fn draw(native: DrawModel, generator: u32, _: u32, context: u32, gain: u32) -> u32 {
    let child = unsafe { ((generator + 8) as *const u32).read_unaligned() };
    let particle = unsafe { ((generator + 0xb0) as *const u32).read_unaligned() };
    if child != 0 && particle != 0 {
        let center = LIVE.with(|live| {
            live.iter().find_map(|&(unit, position)| {
                if unit == 0 { return None; }
                let children = unsafe { ((unit + 0x150) as *const [u32; 2]).read_unaligned() };
                children.contains(&child).then_some(position)
            })
        });
        if let Some(position) = center {
            // Keep GU's layer-specific orientation, size, animation and material.
            for offset in [0x20, 0x30] {
                unsafe { ((particle + offset) as *mut [f32; 3]).write_unaligned(position) };
            }
        }
    }
    unsafe { native(generator, context, gain) }
}
