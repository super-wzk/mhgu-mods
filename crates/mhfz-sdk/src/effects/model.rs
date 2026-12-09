//! Adapt Frontier model-particle draws to GU 1.4.

use core::ffi::c_void;
use mhgu_sdk::weapon::style::particle::{self, DrawModel, ModelRenderer};

const SUBMIT: u32 = 0xc90380;
const MODEL_PATH: u32 = 80;
const MODEL_DRAW_RETURNS: [u32; 4] = [0xa95d10, 0xa96458, 0xa96b28, 0xa96fa8];
const FACE_CAMERA_ALONG_Z: u8 = 1 << 2;
const CAMERA_DEPTH_ALONG_VIEW: u8 = 1 << 3;
// FZ HD pixel shader 0x37 encodes linear depth as (view_depth - 7) / 4993.
const FZ_DEPTH_RANGE: f32 = 5000. - 7.;
// Convert Frontier sRGB particle RGB into GU's linear HDR space for
// alpha-blended layers (blend 1), then apply FZ HD shader 0x37's linear 0.7 gain.
// Entry c = round(0.7 * srgb_to_linear(c / 255.0) * 255.0).
#[rustfmt::skip]
const SRGB_07_TO_LINEAR: [u8; 256] = [
      0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   1,   1,   1,   1,   1,   1,
      1,   1,   1,   1,   1,   1,   1,   2,   2,   2,   2,   2,   2,   2,   2,   2,
      3,   3,   3,   3,   3,   3,   3,   4,   4,   4,   4,   4,   4,   5,   5,   5,
      5,   5,   6,   6,   6,   6,   7,   7,   7,   7,   8,   8,   8,   8,   9,   9,
      9,   9,  10,  10,  10,  11,  11,  11,  12,  12,  12,  13,  13,  13,  14,  14,
     14,  15,  15,  15,  16,  16,  17,  17,  17,  18,  18,  19,  19,  20,  20,  20,
     21,  21,  22,  22,  23,  23,  24,  24,  25,  25,  26,  26,  27,  27,  28,  28,
     29,  29,  30,  31,  31,  32,  32,  33,  34,  34,  35,  35,  36,  37,  37,  38,
     39,  39,  40,  41,  41,  42,  43,  43,  44,  45,  45,  46,  47,  48,  48,  49,
     50,  51,  51,  52,  53,  54,  54,  55,  56,  57,  58,  59,  59,  60,  61,  62,
     63,  64,  64,  65,  66,  67,  68,  69,  70,  71,  72,  73,  74,  75,  76,  77,
     77,  78,  79,  80,  81,  82,  83,  85,  86,  87,  88,  89,  90,  91,  92,  93,
     94,  95,  96,  97,  99, 100, 101, 102, 103, 104, 105, 107, 108, 109, 110, 111,
    113, 114, 115, 116, 118, 119, 120, 121, 123, 124, 125, 126, 128, 129, 130, 132,
    133, 134, 136, 137, 138, 140, 141, 143, 144, 145, 147, 148, 150, 151, 153, 154,
    156, 157, 158, 160, 161, 163, 165, 166, 168, 169, 171, 172, 174, 175, 177, 179,
];
static mut GAME_TEXT: u32 = 0;
static mut ORIGINAL_SUBMIT: *const c_void = core::ptr::null();

unsafe fn read<T: Copy>(address: u32, offset: u32) -> T {
    unsafe { ((address + offset) as *const T).read_unaligned() }
}

unsafe extern "C" fn matches(params: u32) -> bool {
    if params == 0 {
        return false;
    }
    let path = unsafe { read::<[u8; 48]>(params, MODEL_PATH) };
    let Some(relative) = path.strip_prefix(b"effect\\frontier_") else {
        return false;
    };
    let tag = relative
        .iter()
        .take_while(|&&byte| byte.is_ascii_lowercase() || byte.is_ascii_digit())
        .count();
    tag != 0
        && relative.get(tag) == Some(&b'\\')
        && relative.get(tag + 1).is_some_and(|&byte| byte != 0)
}

// C90380 takes the first four words in r0-r3, six more on the stack,
// and a specular multiplier in s0.
#[repr(C)]
struct DrawArgs {
    effect: u32,
    context: u32,
    mesh: u32,
    transform: u32,
    color: u32,
    light_gain: u32,
    particle: u32,
    extra_pass: u32,
    uv: u32,
    mode: u32,
}

const _: () =
    assert!(core::mem::offset_of!(DrawArgs, color) == 16 && core::mem::size_of::<DrawArgs>() == 40);

core::arch::global_asm!(
    ".syntax unified",
    ".arm",
    ".fpu vfpv3",
    ".text",
    ".align 2",
    ".global frontier_model_submit",
    ".hidden frontier_model_submit",
    ".hidden frontier_model_packet",
    ".type frontier_model_submit,%function",
    "frontier_model_submit:",
    "push {r0-r4,lr}",
    "mov r0,sp",
    "mov r1,lr",
    "vmov r2,s0",
    "bl frontier_model_packet",
    "add sp,sp,#20",
    "pop {pc}",
    ".global frontier_call_model",
    ".hidden frontier_call_model",
    ".type frontier_call_model,%function",
    "frontier_call_model:",
    "push {r4-r6,lr}",
    "sub sp,sp,#24",
    "mov r6,r0",
    "mov r5,r1",
    "vmov s0,r2",
    "add ip,r6,#16",
    "ldmia ip!,{r0-r3}",
    "stmia sp,{r0-r3}",
    "ldmia ip,{r0,r1}",
    "strd r0,r1,[sp,#16]",
    "ldmia r6,{r0-r3}",
    "blx r5",
    "add sp,sp,#24",
    "pop {r4-r6,pc}",
    options(raw),
);

unsafe extern "C" {
    fn frontier_model_submit();
    fn frontier_call_model(args: *const DrawArgs, original: *const c_void, specular: u32) -> u32;
}

fn face_camera_along_z(matrix: &mut [[f32; 4]; 4], eye: [f32; 4]) {
    let cross =
        |[x, y, z]: [f32; 3], [a, b, c]: [f32; 3]| [y * c - z * b, z * a - x * c, x * b - y * a];
    let length = |[x, y, z]: [f32; 3]| libm::sqrtf(x * x + y * y + z * z);
    let xyz = |[x, y, z, _]: [f32; 4]| [x, y, z];
    let forward = xyz(matrix[2]);
    let axis_length = length(forward);
    if axis_length <= 0. || !axis_length.is_finite() {
        return;
    }
    let axis = forward.map(|v| v / axis_length);
    let sight = core::array::from_fn(|i| eye[i] - matrix[3][i]);
    let side = cross(sight, axis);
    let side_length = length(side);
    if side_length <= 0.01 || !side_length.is_finite() {
        return;
    }
    // Vita 8171A364 rotates the XZ plane around its longitudinal axis.
    let side_axis = side.map(|v| v / side_length);
    let normal_axis = cross(axis, side_axis);
    for (basis, direction) in matrix[..2].iter_mut().zip([side_axis, normal_axis]) {
        let scale = length(xyz(*basis));
        for (component, value) in basis[..3].iter_mut().zip(direction) {
            *component = value * scale;
        }
    }
}

#[unsafe(no_mangle)]
unsafe extern "C" fn frontier_model_packet(
    saved: *const u32,
    return_address: u32,
    specular: u32,
) -> u32 {
    unsafe {
        // The entry stub pushes r0-r4 and lr below the original stack.
        let stack = saved.add(6);
        let [effect, context, mesh, transform] = saved.cast::<[u32; 4]>().read();
        let [color, light_gain, particle, extra_pass, uv, mode] = stack.cast::<[u32; 6]>().read();
        let mut args = DrawArgs {
            effect,
            context,
            mesh,
            transform,
            color,
            light_gain,
            particle,
            extra_pass,
            uv,
            mode,
        };
        let submit = |args: &DrawArgs| frontier_call_model(args, ORIGINAL_SUBMIT, specular);
        let base = GAME_TEXT;
        if !MODEL_DRAW_RETURNS.contains(&return_address.wrapping_sub(base)) {
            return submit(&args);
        }
        // A956D8 saves the generator at sp+0x44 in all four submit branches.
        let generator = *stack.add(0x44 / 4);
        let params: u32 = read(generator, 52);
        if !matches(params) {
            return submit(&args);
        }

        let main_pass = read::<u32>(context, 360) & 0x2080000 == 0;
        let blend = read::<u16>(args.particle, 0) >> 5;
        let color: u32 = read(args.color, 0);
        let color = if main_pass && matches!(blend, 0 | 1) {
            // B007FC maps selector 0 to BSBlendAddAlpha and selector 1 to BSBlendBlendAlpha.
            // Textures are already linearized at conversion time; keep blend 0 at linear 0.7x
            // (multi-layer additive routes are normalized per route in the converter so
            // single-layer additive effects stay visible) and linearize blend 1 particle RGB.
            let [r, g, b, alpha] = color.to_le_bytes();
            let scale = |channel: u8| {
                if blend == 0 {
                    ((u16::from(channel) * 7 + 5) / 10) as u8
                } else {
                    SRGB_07_TO_LINEAR[usize::from(channel)]
                }
            };
            u32::from_le_bytes([scale(r), scale(g), scale(b), alpha])
        } else {
            color
        };
        args.color = (&raw const color) as u32;

        if read::<[u8; 3]>(params, 136) != *b"FZF" {
            return submit(&args);
        }
        let mut matrix: [[f32; 4]; 4] = read(args.transform, 0);
        args.transform = (&raw const matrix) as u32;
        let draw_flags: u8 = read(params, 139);
        let has_view = read::<u32>(context, 0xd7c) & !15 != 0;
        let camera: unsafe extern "C" fn(u32) -> *const [[f32; 4]; 4] =
            core::mem::transmute(base + 0x885824);
        if draw_flags & FACE_CAMERA_ALONG_Z != 0 && has_view {
            face_camera_along_z(&mut matrix, (*camera(context))[3]);
        }
        if draw_flags & CAMERA_DEPTH_ALONG_VIEW != 0 && has_view {
            let offset: f32 = read(params, 272);
            let depth = (*camera(context))[2];
            for (position, direction) in matrix[3][..3].iter_mut().zip(depth) {
                *position += direction * offset;
            }
        }
        for (axis, basis) in matrix[..2].iter_mut().enumerate() {
            // C90380 receives the particle at +24. Reuse the fixed scale
            // samples A9958C stores at particle +272 and +276.
            if draw_flags & (1 << axis) != 0
                && read::<f32>(args.particle, 248 + 4 * axis as u32) >= 0.5
            {
                for component in basis {
                    // MHGURecomp's plugin interpreter rejects NEON VNEG.F32.
                    let mut bits = component.to_bits();
                    core::arch::asm!(
                        "eor {bits}, {bits}, #0x80000000",
                        bits = inout(reg) bits,
                        options(pure, nomem, nostack, preserves_flags),
                    );
                    *component = f32::from_bits(bits);
                }
            }
        }

        let threshold: f32 = read(params, 140);
        let alpha = color >> 24;
        if !(threshold > 0. && threshold.is_finite()) || alpha == 0 || !main_pass || !has_view {
            return submit(&args);
        }

        let view: unsafe extern "C" fn(u32) -> *const [[f32; 4]; 4] =
            core::mem::transmute(base + 0x885804);
        let view = &*view(context);
        let eye = (*camera(context))[3];
        let depth = -(matrix[3][0] * view[0][2]
            + matrix[3][1] * view[1][2]
            + matrix[3][2] * view[2][2]
            + view[3][2]);
        if !depth.is_finite() || depth < 1. {
            return submit(&args);
        }

        let fade_scale = (threshold * FZ_DEPTH_RANGE) / depth;
        if !fade_scale.is_finite() {
            return submit(&args);
        }
        let mut flags: [u32; 2] = read(args.particle, 0);
        // C90B50 selects DSZTest (443) from these flags for translucent
        // submissions. Both samples test the scene's depth without writing it.
        flags[1] &= !0x18;
        args.particle = flags.as_ptr() as u32;
        let original = matrix;
        let near_alpha = alpha / 2;
        let mut result = 0;
        for (fraction, part) in [(0.25, near_alpha), (0.75, alpha - near_alpha)] {
            if part == 0 {
                continue;
            }
            // Test at the midpoints of the FZ fade range. Scaling about
            // the eye keeps the projected footprint the same for both samples.
            let scale = 1. + fraction * fade_scale;
            for (basis, old) in matrix[..3].iter_mut().zip(&original[..3]) {
                for (component, value) in basis[..3].iter_mut().zip(old) {
                    *component = *value * scale;
                }
            }
            for axis in 0..3 {
                matrix[3][axis] = eye[axis] + (original[3][axis] - eye[axis]) * scale;
            }
            let color = (color & 0x00ff_ffff) | (part << 24);
            args.color = (&raw const color) as u32;
            result = submit(&args);
        }
        result
    }
}

unsafe extern "C" fn draw(
    native: DrawModel,
    generator: u32,
    params: u32,
    context: u32,
    gain: u32,
) -> u32 {
    unsafe {
        crate::trail::draw_bound(generator, (params + MODEL_PATH) as *const u8, || {
            native(generator, context, gain)
        })
    }
}

/// Install the shared provider once, after the GU model-particle service.
pub fn install() {
    static RENDERER: ModelRenderer = ModelRenderer { matches, draw };
    if !mhgu_sdk::service::on_game_thread() || !unsafe { crate::trail::install() } {
        return;
    }
    if !particle::bind_model(&RENDERER) {
        return;
    }
    unsafe {
        let base = forge_sys::mem::forge_mem_getMainTextAddr();
        GAME_TEXT = base;
        forge_sys::hook::forge_hook_create(
            (base + SUBMIT) as *const _,
            frontier_model_submit as *const _,
            &raw mut ORIGINAL_SUBMIT,
        );
    }
}
