//! Skip only completely empty interpolation pairs on em242 silver tracks.
//! No hook or stored live object. Our models use the ordinary type-5 path,
//! not blade-strip skinning. Shared FZR birth and FZF submit still run.
use mhgu_sdk::particle::{self, DrawModel, ModelRenderer};

#[inline]
unsafe fn get<T: Copy>(base: u32, offset: u32) -> T {
    unsafe { ((base + offset) as *const T).read_unaligned() }
}

unsafe extern "C" fn matches(params: u32) -> bool {
    // Match only our six banks, including their original first-selector IDs.
    const PREFIX: &[u8] = b"effect\\frontier_em242_00\\m";
    unsafe {
        if params == 0 || get::<u32>(params, 80) != u32::from_le_bytes(*b"effe")
            || get::<[u8; PREFIX.len()]>(params, 80) != *PREFIX
            || get::<[u8; 3]>(params, 116) != *b"FZR"
            || get::<u16>(params, 126) != 11
            || get::<[u8; 4]>(params, 136) != *b"FZF0" {
            return false;
        }
        let group = get::<u32>(params, 120);
        if group >> 16 != 0xfd09 { return false; }
        matches!(group as u16, 530..=618 | 745..=833 | 947 | 976 | 2258..=2291 | 2684..=2717)
    }
}

#[inline]
unsafe fn zero(node: u32, offset: u32) -> bool {
    let [x,y,z] = unsafe { get::<[u32;3]>(node,offset) };
    (x|y|z) & 0x7fff_ffff == 0
}

unsafe extern "C" fn draw(
    native: DrawModel, generator: u32, _: u32, context: u32, gain: u32,
) -> u32 {
    unsafe {
        // A95754 / A9577C: first live node and its next link.
        // A95A58..A95AA0: draw interpolates node+208 and node+224.
        // Never cull a boundary sample, a second node, or a live nonzero axis.
        let node = get::<u32>(generator,176);
        if node != 0 && get::<u32>(node,4) == 0
            && zero(node,208) && zero(node,224) {
            return 0;
        }
        native(generator,context,gain)
    }
}

pub fn install() {
    static RENDERER: ModelRenderer = ModelRenderer { matches, draw };
    // If this SDK service is unavailable the native path still has the
    // original zero-scale keys and the packed lists remain usable.
    let _ = particle::bind_model(&RENDERER);
}
