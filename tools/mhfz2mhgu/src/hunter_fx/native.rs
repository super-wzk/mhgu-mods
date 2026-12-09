//! Frontier curves compiled to GU EFL model particles. No playback code is
//! embedded in the plugin: A9958C/A9A280 animate model particles, AFB2BC and
//! AF938C evaluate their vector/colour keys, and AEDE08 owns their lifetime.
use super::{
    CHARGE_AURA_MESH, half,
    sheet::{Sheet, TileSheet},
};
use anyhow::{Context, Result, ensure};
use mhgu_resource::arc::{self, Asset};
use std::collections::BTreeSet;

const EFL: u32 = 0x6d5ae854;
const PEL: u32 = 0x5a525c16;
const FACE_CAMERA_ALONG_Z: u8 = 1 << 2;
const CAMERA_DEPTH_ALONG_VIEW: u8 = 1 << 3;
type V3 = [f32; 3];
type Keys = Vec<(u32, V3)>;

fn word(b: &[u8], p: usize) -> u32 {
    u32::from_le_bytes(b[p..p + 4].try_into().unwrap())
}
fn argb_as_rgba(argb: u32) -> [u8; 4] {
    let [alpha, red, green, blue] = argb.to_be_bytes();
    [red, green, blue, alpha]
}
fn put(b: &mut [u8], p: usize, n: u32) {
    b[p..p + 4].copy_from_slice(&n.to_le_bytes());
}
fn short(b: &mut [u8], p: usize, n: u16) {
    b[p..p + 2].copy_from_slice(&n.to_le_bytes());
}
fn float(b: &mut [u8], p: usize, n: f32) {
    put(b, p, n.to_bits());
}
fn vec(b: &[u8], p: usize) -> V3 {
    core::array::from_fn(|i| f32::from_bits(word(b, p + i * 4)))
}
fn append(b: &mut Vec<u8>, data: &[u8]) -> usize {
    b.resize(b.len().next_multiple_of(16), 0);
    let p = b.len();
    b.extend(data);
    p
}
fn particle_block(data: &mut Vec<u8>, slot: usize, kind: u8, block: &[u8]) {
    let offset = append(data, block) as u32;
    put(data, slot, (offset << 8) | u32::from(kind));
}
fn vector_keys(
    b: &mut Vec<u8>,
    keys: &[(u32, V3)],
    random: V3,
    repeat: bool,
    proportional: bool,
) -> Result<u16> {
    ensure!(
        !keys.is_empty() && keys.len() < 256,
        "invalid EFL vector curve"
    );
    let p = b.len();
    b.extend(((keys.len() as u32) | if repeat { 0x40000000 } else { 0 }).to_le_bytes());
    for &(t, value) in keys {
        b.extend(t.to_le_bytes());
        for (v, r) in value.into_iter().zip(random) {
            let r = if proportional { v * r } else { r };
            b.extend((v - r).to_le_bytes());
            b.extend((r * 2.).to_le_bytes());
        }
    }
    Ok(p.try_into()?)
}
fn sample(keys: &[(u32, V3)], t: u32) -> V3 {
    let mut prev = keys[0];
    for &(frame, value) in &keys[1..] {
        if t <= frame {
            let w = (t.saturating_sub(prev.0) as f32 / (frame - prev.0) as f32).min(1.);
            return core::array::from_fn(|i| prev.1[i] + w * (value[i] - prev.1[i]));
        }
        prev = (frame, value);
    }
    prev.1
}

// 81F4784A samples a short definition's vector at the current 30 Hz tick.
// GU draws the intervening 60 Hz frame too.
fn short_vector_samples(keys: &[(u32, V3)], rate: f32, life: u16, looping: bool) -> Keys {
    let mut samples = Vec::new();
    let period = (keys.last().unwrap().0 as f32 * rate) as u32;
    for frame in 0..=u32::from(life) {
        let mut tick = frame & !1;
        if looping {
            tick %= period.max(1);
        }
        let age = tick as f32 / rate;
        let next = keys.partition_point(|&(time, _)| (time as f32) < age);
        let value = match next {
            0 => keys[0].1,
            n if n == keys.len() => keys[n - 1].1,
            n => {
                let (a, from) = keys[n - 1];
                let (b, to) = keys[n];
                let t = (age - a as f32) / (b - a) as f32;
                core::array::from_fn(|i| from[i] + t * (to[i] - from[i]))
            }
        };
        samples.push((frame, value));
    }
    samples
}

fn wide_curves(def: &[u8], life: u16, mut size: V3, velocity_curve: &[(u32, V3)]) -> (Keys, Keys) {
    let mut position = [0.; 3];
    let mut velocity = vec(def, 20);
    let growth = vec(def, 68);
    let gravity = f32::from_bits(word(def, 92));
    let mut movement = vec![(0, position)];
    let mut scale = vec![(0, size)];
    // FZ HD 113D2190 and 113D2700 integrate once per two bank frames.
    for frame in (0..u32::from(life)).step_by(2) {
        let multiplier = sample(velocity_curve, frame);
        for axis in 0..3 {
            position[axis] += velocity[axis];
            size[axis] = (size[axis] + growth[axis]).max(0.);
        }
        velocity[1] -= gravity;
        for (speed, multiplier) in velocity.iter_mut().zip(multiplier) {
            *speed *= multiplier;
        }
        movement.push((frame + 2, position));
        scale.push((frame + 2, size));
    }
    (movement, scale)
}

// Keep scale and colour at zero until the delayed emission starts.
fn delay_visible_keys<T: Default + Copy>(keys: &mut Vec<(u32, T)>, delay: u32) {
    if delay == 0 {
        return;
    }
    // Frontier clamps to the first value from birth, even if its key is later.
    if keys[0].0 != 0 {
        keys.insert(0, (0, keys[0].1));
    }
    for (frame, _) in keys.iter_mut() {
        *frame += delay;
    }
    if delay > 1 {
        keys.insert(0, (delay - 1, T::default()));
    }
    keys.insert(0, (0, T::default()));
}

fn primary_uv(
    model: &mut Vec<u8>,
    sheet: Option<&Sheet>,
    speed: [f32; 2],
    origin: [f32; 2],
    offsets: &[(u32, V3)],
    stepped: bool,
    delay: u32,
) -> Result<()> {
    if sheet.is_none() && offsets.is_empty() && speed == [0.; 2] && origin == [0.; 2] {
        return Ok(());
    }
    let mut uv = [0; 64];
    float(&mut uv, 32, 1.);
    if let Some(sheet) = sheet {
        for axis in 0..2 {
            let offsets = sheet.uv_offsets();
            ensure!(offsets.len() < 256, "too many primary UV keys");
            put(&mut uv, 48 + axis * 4, model.len().try_into()?);
            // GU's stepped primary UV keys disable interpolation between tiles.
            model.extend((0x18000000 | offsets.len() as u32).to_le_bytes());
            for (age, offset) in offsets.enumerate() {
                model.extend((delay + age as u32).to_le_bytes());
                model.extend(offset[axis].to_le_bytes());
                model.extend(0f32.to_le_bytes());
            }
        }
    } else if !offsets.is_empty() {
        ensure!(offsets.len() < 256, "too many primary UV keys");
        for axis in 0..2 {
            put(&mut uv, 48 + axis * 4, model.len().try_into()?);
            model.extend(
                (offsets.len() as u32 | if stepped { 0x18000000 } else { 0 }).to_le_bytes(),
            );
            for &(age, value) in offsets {
                model.extend((delay + age).to_le_bytes());
                model.extend(value[axis].to_le_bytes());
                model.extend(0f32.to_le_bytes());
            }
        }
    } else {
        // A6B824 initializes primary UVs; A6BC0C advances them per EFL frame.
        for (axis, speed) in speed.into_iter().enumerate() {
            float(&mut uv, axis * 8, origin[axis] - (delay as f32) * speed);
            float(&mut uv, 16 + axis * 8, speed);
        }
    }
    let offset = append(model, &uv).try_into()?;
    short(model, 308, offset);
    Ok(())
}

fn bank_tables(data: &[u8]) -> Result<[&[u8]; 6]> {
    ensure!(half(data, 0)? >= 4, "unsupported Frontier effect bank");
    let mut tail = data.get(28..).context("short effect bank")?;
    let mut tables = [&[][..]; 6];
    for (i, stride) in [112, 24, 16, 16, 56, 140].into_iter().enumerate() {
        (tables[i], tail) = tail
            .split_at_checked(usize::from(half(data, 2 + 2 * i)?) * stride)
            .context("truncated effect table")?;
    }
    Ok(tables)
}

/// A single short controller with equally spaced keys repeating one child selector.
/// 81F46CE6 binds the track; 81F4B76E emits it in world space.
pub fn looping_child(data: &[u8], selector: u16) -> Result<(u16, u32, u32, u32)> {
    let [emitters, _, _, keys, short, _] = bank_tables(data)?;
    let mut result = None;
    for row in emitters.chunks_exact(112) {
        if half(row, 80)? != selector || word(row, 84) & 1 != 0 {
            continue;
        }
        let definition = half(row, 76)?;
        for def in short.chunks_exact(56) {
            let track = half(def, 36)?;
            if half(def, 4)? != definition || track == 0 {
                continue;
            }
            let keys: Vec<_> = keys
                .chunks_exact(16)
                .filter(|k| u16::from_le_bytes([k[6], k[7]]) == track)
                .collect();
            ensure!(
                keys.len() >= 2 && word(keys[0], 0) == 0 && half(keys[0], 4)? & 1 != 0,
                "expected a looping child track starting at zero"
            );
            let period = word(keys[1], 0);
            let child = word(keys[0], 8);
            let rate = f32::from_bits(word(row, 92));
            ensure!(
                period > 0
                    && (rate == 1. || rate < 0.01)
                    && half(row, 88)? == 1
                    && keys
                        .iter()
                        .enumerate()
                        .all(|(i, k)| word(k, 0) == (i as u32).saturating_mul(period) && word(k, 8) == child),
                "unsupported child spacing, selector, count or time scale"
            );
            ensure!(
                result.is_none(),
                "multiple child controllers in selector {selector}"
            );
            result = Some((
                u16::try_from(child)?,
                u32::from(half(row, 78)?),
                period,
                u32::from(half(def, 12)?),
            ));
        }
    }
    result.context("missing looping child track")
}

// A9958C copies this selector into each particle. B007FC selects the
// corresponding blend state instead of using the material's blend state.
#[repr(u32)]
#[derive(Clone, Copy, PartialEq, Eq)]
enum Blend {
    Additive = 0,
    Alpha = 1,
    ReverseSubtract = 6, // BSBlendRevSubBlendAlpha
}

impl Blend {
    fn from_frontier(mode: u8) -> Self {
        // FZ HD 113CEBFA / 113D3329 use the same alpha factors for modes
        // 0 and 2. Mode 2 changes the blend operation to reverse subtract.
        match mode {
            1 => Self::Additive,
            2 => Self::ReverseSubtract,
            _ => Self::Alpha,
        }
    }
}

#[repr(u32)]
#[derive(Clone, Copy)]
enum Facing {
    World = 0,
    Camera = 1,
    CameraYaw = 3,
    CameraPosition = 13,
    CameraAlongZ,
    CameraWithLocalTravel,
}

impl Facing {
    fn from_frontier(flags: u32) -> Self {
        // HD 113CEA0A (short definitions) and 113D3133 (wide) apply the
        // inverse view rotation or its yaw-only basis after local rotation.
        if flags & 1 != 0 {
            Self::Camera
        } else if flags & 2 != 0 {
            Self::CameraYaw
        } else {
            Self::World
        }
    }
}

#[repr(u32)]
#[derive(Clone, Copy)]
enum EulerOrder {
    LocalXyz = 0,
    Legacy = 4,
}

#[derive(Clone)]
struct Layer {
    mesh: u16,
    frames_per_second: f32,
    blend: Blend,
    delay: u16,
    life: u16,
    count: u16,
    position: V3,
    spread: V3,
    rotation: Keys,
    rotation_range: V3,
    proportional_rotation: bool,
    scale: Keys,
    scale_range: V3,
    movement: Keys,
    color: Vec<(u32, [u8; 4])>,
    uv_speed: [f32; 2],
    uv_origin: [f32; 2],
    uv_keys: Keys,
    uv_stepped: bool,
    pulse: bool,
    rotation_order: EulerOrder,
    facing: Facing,
    inherit_joint_rotation: bool,
    camera_depth: Keys,
    draw_flags: u8,
    soft_particle: f32,
}

impl Layer {
    // The legacy common effects use the hunter's 30 Hz clock.
    fn legacy(mesh: u16, life: u16) -> Self {
        Self {
            mesh,
            frames_per_second: 30.,
            blend: Blend::Additive,
            delay: 0,
            life,
            count: 1,
            position: [0.; 3],
            spread: [0.; 3],
            rotation: vec![(0, [0.; 3])],
            rotation_range: [0.; 3],
            proportional_rotation: false,
            scale: vec![(0, [1.; 3])],
            scale_range: [0.; 3],
            movement: vec![(0, [0.; 3])],
            color: vec![(0, [255; 4])],
            uv_speed: [0.; 2],
            uv_origin: [0.; 2],
            uv_keys: Vec::new(),
            uv_stepped: false,
            pulse: false,
            rotation_order: EulerOrder::Legacy,
            facing: Facing::World,
            inherit_joint_rotation: false,
            camera_depth: Vec::new(),
            draw_flags: 0,
            soft_particle: 0.,
        }
    }
}

pub struct BankOptions {
    pub native_delay: bool,
    pub absolute_ground: bool,
    pub ceiling_mesh_keys: bool,
    pub stepped_uv_keys: bool,
    pub isolated_uv_tiles: bool,
    pub native_depth_test: bool,
    pub repeat_interval: Option<u32>,
}

struct LayerMeta {
    blend: Blend,
    start_frame: u32,
    end_frame: u32,
    color_offset: usize,
    color_keys: usize,
}

pub struct Compiler {
    common: Vec<u8>,
    model_flags: u32,
    joint: Vec<u8>,
    proof: [u8; 160],
    rows: Vec<u8>,
    count: u16,
    routes: Vec<u8>,
    assets: Vec<Asset>,
    layer_meta: Vec<LayerMeta>,
    pub meshes: BTreeSet<usize>,
    pub sheets: Vec<Sheet>,
    pub tile_sheets: Vec<TileSheet>,
    namespace: String,
    object_bank: u16,
    extra_bank: Option<u16>,
    native_delay: bool,
    absolute_ground: bool,
    ceiling_mesh_keys: bool,
    stepped_uv_keys: bool,
    isolated_uv_tiles: bool,
    native_depth_test: bool,
    repeat_interval: Option<u32>,
}
impl Compiler {
    pub fn new(weapon: &[arc::Entry<'_>], mut proof: [u8; 160], namespace: &str) -> Result<Self> {
        let efl = weapon
            .iter()
            .find(|e| e.kind == EFL && e.name == r"effect\pl\w00\w00_000")
            .context("missing native model-particle template")?
            .unpack()?;
        ensure!(
            efl.starts_with(b"EFL\0\x06\x03\x12\x20"),
            "unexpected EFL version"
        );
        let data = &efl[48..];
        ensure!(word(data, 4) & 255 == 5, "expected a native model particle");
        let c = (word(data, 0) >> 8) as usize;
        ensure!(
            word(data, c) == word(&proof, 72),
            "EFL and PEL generator masks differ"
        );
        let m = (word(data, 4) >> 8) as usize;
        // GU reads a joint-offset table immediately after the particle list.
        // The first retail joint is an identity transform with no curves.
        let lists = usize::from(half(&efl, 16)?);
        let j = word(data, lists * 16) as usize;
        ensure!(
            data[j + 104..j + 112] == [0; 8],
            "expected a native joint without external curves"
        );
        proof[..32].fill(0);
        for i in 0..3 {
            float(&mut proof, 32 + i * 4, 1.);
        }
        proof[54] = 0; // native parent/joint attachment
        proof[56] = 2; // world orientation, independent of joint rotation
        proof[58] = 0; // end with child particles
        Ok(Self {
            common: data[c..c + 192].to_vec(),
            model_flags: word(
                data.get(m..m + 320)
                    .context("short native model particle")?,
                0,
            ) & 0x00ff_ffff,
            joint: data[j..j + 112].to_vec(),
            proof,
            rows: vec![],
            count: 0,
            routes: vec![],
            assets: vec![],
            layer_meta: vec![],
            meshes: BTreeSet::new(),
            sheets: Vec::new(),
            tile_sheets: Vec::new(),
            namespace: namespace.to_owned(),
            object_bank: 0,
            extra_bank: None,
            native_delay: namespace == "frontier_ms",
            absolute_ground: false,
            ceiling_mesh_keys: false,
            stepped_uv_keys: false,
            isolated_uv_tiles: false,
            native_depth_test: false,
            repeat_interval: None,
        })
    }
    fn layer(&mut self, mut layer: Layer, sheet: Option<Sheet>) -> Result<()> {
        self.meshes.insert(usize::from(layer.mesh));
        let id = self.count;
        self.count = self
            .count
            .checked_add(1)
            .context("too many effect layers")?;
        let path = format!(r"effect\{}\e{id}", self.namespace);
        // One particle directory entry, followed by one joint offset.
        let mut data = vec![0; 20];
        let mut common = self.common.clone();
        // One native emission, with no LOD thinning of required feedback.
        put(&mut common, 8, word(&self.common, 8) | 4);
        if let Some(interval) = self.repeat_interval {
            ensure!(interval >= 1, "repeat_interval must be >= 1");
            let max_live =
                (u32::from(layer.life).div_ceil(interval) + 1) * u32::from(layer.count);
            short(&mut common, 12, u16::try_from(max_live)?);
            put(&mut common, 72, layer.count.into());
            put(&mut common, 76, 0);
            put(&mut common, 80, 1);
            put(&mut common, 84, interval - 1);
        } else {
            short(&mut common, 12, layer.count);
            put(&mut common, 72, layer.count.into());
            put(&mut common, 76, 1);
            put(&mut common, 80, 1);
            put(&mut common, 84, 0);
        }
        // Native box emission, independently randomized per particle.
        common[120] = u8::from(layer.spread != [0.; 3]);
        for (i, range) in layer.spread.into_iter().enumerate() {
            float(&mut common, 96 + i * 8, range);
            float(&mut common, 100 + i * 8, 0.);
        }
        particle_block(&mut data, 0, 0, &common);
        let mut model = vec![0; 320];
        put(&mut model, 0, self.model_flags | (layer.blend as u32) << 24);
        float(&mut model, 28, 1.);
        float(&mut model, 32, 1.);
        float(&mut model, 40, 1.);
        let mesh = if let Some(sheet) = &sheet {
            sheet.path(&self.namespace)
        } else if self.isolated_uv_tiles && layer.uv_stepped && !layer.uv_keys.is_empty() {
            let tiles = TileSheet::new(id, layer.mesh, &mut layer.uv_keys)?;
            let path = tiles.path(&self.namespace);
            self.tile_sheets.push(tiles);
            path
        } else {
            format!(r"effect\{}\m{}", self.namespace, layer.mesh)
        };
        model[80..80 + mesh.len()].copy_from_slice(mesh.as_bytes());
        let (native_facing, draw_flags) = match layer.facing {
            Facing::CameraWithLocalTravel => (Facing::Camera, layer.draw_flags),
            Facing::CameraAlongZ => (Facing::World, layer.draw_flags | FACE_CAMERA_ALONG_Z),
            facing => (facing, layer.draw_flags),
        };
        if draw_flags != 0 || layer.soft_particle > 0. {
            // Private fields after the NUL-terminated model path and FZD1 data.
            ensure!(mesh.len() < 48, "model name overlaps Frontier draw fields");
            model[136..139].copy_from_slice(b"FZF");
            model[139] = draw_flags;
            float(&mut model, 140, layer.soft_particle);
        }
        // A949F8 reads the Euler order and axis 6 disables travel alignment.
        put(
            &mut model,
            256,
            0x60 | layer.rotation_order as u32 | (native_facing as u32) << 8,
        );
        let depth = &layer.camera_depth;
        if depth.iter().any(|&(_, v)| v[2] != 0.) {
            // A956D8 moves the final model origin along the camera-to-particle ray.
            if draw_flags & CAMERA_DEPTH_ALONG_VIEW != 0 {
                float(&mut model, 272, depth[0].1[2]);
            } else {
                put(&mut model, 268, 1 << 28);
                float(&mut model, 272, -depth[0].1[2]);
            }
            if depth.len() > 1 {
                // The native model name ends at its NUL. The private suffix
                // locates the depth keys without altering the model path.
                ensure!(mesh.len() < 48, "model name overlaps its depth keys");
                model[128..132].copy_from_slice(b"FZD1");
                let offset = model.len() as u32;
                put(&mut model, 132, offset);
                model.extend((depth.len() as u32).to_le_bytes());
                for &(frame, value) in depth {
                    model.extend((frame + u32::from(layer.delay)).to_le_bytes());
                    model.extend((-value[2]).to_le_bytes());
                }
            }
        }
        // The gunlance blast and magnetic guard sparks have delayed births.
        // GU can retire an all-zero model before its envelope becomes visible.
        let native_delay = self.native_delay;
        // Signed ranges become native [minimum, width] random curves.
        let delay = if native_delay {
            0
        } else {
            u32::from(layer.delay)
        };
        for (frame, _) in &mut layer.rotation {
            *frame += delay;
        }
        let rot = vector_keys(
            &mut model,
            &layer.rotation,
            layer.rotation_range,
            false,
            layer.proportional_rotation,
        )?;
        short(&mut model, 304, rot);
        delay_visible_keys(&mut layer.scale, delay);
        // Random scale is factored into each authored key, not resampled per frame.
        let sc = vector_keys(
            &mut model,
            &layer.scale,
            layer.scale_range,
            layer.pulse,
            true,
        )?;
        short(&mut model, 306, sc);
        let col: u16 = model.len().try_into()?;
        if sheet.is_some() {
            layer.color = vec![(0, [255; 4])];
        }
        delay_visible_keys(&mut layer.color, delay);
        ensure!(
            !layer.color.is_empty() && layer.color.len() < 256,
            "invalid EFL colour curve"
        );
        let color_keys = layer.color.len();
        model.extend((color_keys as u32 | 0x200).to_le_bytes());
        for (t, rgba) in layer.color {
            model.extend(t.to_le_bytes());
            model.extend(rgba);
            model.extend(rgba);
        }
        short(&mut model, 66, col);
        primary_uv(
            &mut model,
            sheet.as_ref(),
            layer.uv_speed,
            layer.uv_origin,
            &layer.uv_keys,
            layer.uv_stepped,
            delay,
        )?;
        self.sheets.extend(sheet);
        particle_block(&mut data, 4, 5, &model);
        // Native lifetime envelope; the authored colour curve supplies alpha.
        let duration = delay + u32::from(layer.life);
        let mut life = vec![0; 16];
        put(&mut life, 4, duration);
        particle_block(&mut data, 8, 0x12, &life);
        let moving = layer.movement.iter().any(|&(_, v)| v != [0.; 3]);
        let mut movement = vec![0; 128];
        put(&mut movement, 0, 4);
        if moving {
            ensure!(duration < 255, "effect travel curve too long");
            let vertical = layer
                .movement
                .iter()
                .all(|&(_, v)| v[0] == 0. && v[2] == 0.);
            let mut directions = vec![(0, [0.; 3])];
            let mut speeds = Vec::new();
            // GU 9BD8E0 rotates the chosen axis, then A64DD8 applies speed.
            put(&mut movement, 4, if vertical { 2 << 8 } else { 0 });
            for t in 0..=duration {
                let age = t.saturating_sub(delay);
                let delta = if t < delay {
                    glam::Vec3::ZERO
                } else {
                    glam::Vec3::from(sample(&layer.movement, age + 1))
                        - glam::Vec3::from(sample(&layer.movement, age))
                };
                let speed = if vertical { delta.y } else { delta.length() };
                if !vertical && speed > 0. {
                    let angles = [
                        0.,
                        (-delta.z / speed).clamp(-1., 1.).asin(),
                        delta.y.atan2(delta.x),
                    ];
                    if t == 0 {
                        directions[0].1 = angles;
                    } else {
                        directions.push((t, angles));
                    }
                }
                speeds.push(speed);
            }
            let direction = vector_keys(&mut movement, &directions, [0.; 3], false, false)?;
            short(&mut movement, 56, direction);
            let offset: u16 = movement.len().try_into()?;
            movement.extend((duration + 1).to_le_bytes());
            for (t, speed) in speeds.into_iter().enumerate() {
                movement.extend((t as u32).to_le_bytes());
                movement.extend(speed.to_le_bytes());
                movement.extend(0f32.to_le_bytes());
            }
            short(&mut movement, 58, offset);
        }
        particle_block(&mut data, 12, u8::from(moving), &movement);
        // The PEL supplies the event's world transform. AEB390 reads this
        // local translation, so the five uppercut emitters turn with the swing.
        let mut joint = self.joint.clone();
        if native_delay {
            // AEB390 loads the initial wait and A5ABC4 counts it before birth.
            put(&mut joint, 100, u32::from(layer.delay));
        }
        if matches!(layer.facing, Facing::Camera | Facing::CameraYaw)
            && draw_flags & CAMERA_DEPTH_ALONG_VIEW == 0
        {
            // GU joint mode 2 transforms the origin by the parent but keeps
            // the local basis. Inheriting yaw here would turn billboards edge-on.
            put(&mut joint, 0, (word(&self.joint, 0) & !0xf000) | 0x2000);
        }
        for (axis, value) in layer.position.into_iter().enumerate() {
            float(&mut joint, 32 + axis * 4, value);
        }
        let j = append(&mut data, &joint);
        put(&mut data, 16, j.try_into()?);
        let mut efl = vec![0; 48];
        efl[..4].copy_from_slice(b"EFL\0");
        put(&mut efl, 4, 0x20120306);
        put(&mut efl, 8, data.len().try_into()?);
        float(&mut efl, 12, layer.frames_per_second);
        short(&mut efl, 16, 1);
        short(&mut efl, 18, 1);
        put(&mut efl, 20, 0x100);
        let model_offset = (word(&data, 4) >> 8) as usize;
        efl.extend(data);
        let start_frame = u32::from(layer.delay);
        let end_frame = start_frame + u32::from(layer.life).max(1);
        self.layer_meta.push(LayerMeta {
            blend: layer.blend,
            start_frame,
            end_frame,
            color_offset: 48 + model_offset + usize::from(col),
            color_keys,
        });
        self.assets.push(Asset {
            name: path.clone(),
            kind: EFL,
            data: efl,
        });
        self.rows.push(path.len().try_into()?);
        self.rows.extend(path.bytes());
        self.rows.push(0);
        let mut proof = self.proof;
        // 31C3A8 property 7 supplies the orientation mode to 31D92C.
        // Mode 0 uses the current joint rotation on every live update.
        if layer.inherit_joint_rotation {
            proof[56] = 0;
        }
        short(&mut proof, 48, id);
        self.rows.extend(proof);
        Ok(())
    }
    fn mesh_track(&mut self, mut layer: Layer, keys: &[(u32, u16)], seed: u32) -> Result<()> {
        ensure!(
            layer.count == 1,
            "animated mesh emitter has multiple particles"
        );
        // Each EFL holds a single model. Bake one transform for the source
        // emitter so successive models cannot jump between random positions.
        let mut noise = seed;
        let mut signed_sample = || {
            noise = noise.wrapping_mul(1_664_525).wrapping_add(1_013_904_223);
            (noise >> 8) as f32 * (2. / 16_777_216.) - 1.
        };
        for index in 0..3 {
            layer.position[index] += layer.spread[index] * signed_sample();
            let rotation = layer.rotation_range[index] * signed_sample();
            let scale = 1. + layer.scale_range[index] * signed_sample();
            for (_, key) in &mut layer.rotation {
                key[index] += rotation;
            }
            for (_, key) in &mut layer.scale {
                key[index] *= scale;
            }
        }
        layer.spread = [0.; 3];
        layer.rotation_range = [0.; 3];
        layer.scale_range = [0.; 3];

        let life = u32::from(layer.life);
        for (i, &(start, mesh)) in keys.iter().enumerate() {
            let end = keys.get(i + 1).map_or(life, |&(time, _)| time);
            let mut window = layer.clone();
            window.mesh = mesh;
            window.life = end.try_into()?;
            if start != 0 {
                let scale = sample(&window.scale, start);
                window.scale.retain(|&(time, _)| time > start);
                window.scale.insert(0, (start, scale));
                if start > 1 {
                    window.scale.insert(0, (start - 1, [0.; 3]));
                }
                window.scale.insert(0, (0, [0.; 3]));
            }
            self.layer(window, None)?;
        }
        Ok(())
    }

    fn normalize_additive_route(&mut self, start: usize, end: usize) {
        // Additive layers (BSBlendAddAlpha) accumulate without LDR 1.0 clamping in GU's
        // HDR buffer. Keep 1-4 layer additive routes at full brightness and apply a gentle
        // floor (0.55x) on heavy multi-layer routes so scattered sparks/arcs stay clear
        // while dense cannon/dome overlaps avoid bloom blowout.
        let mut peak = 0usize;
        for m in &self.layer_meta[start..end] {
            if m.blend != Blend::Additive {
                continue;
            }
            let t = m.start_frame;
            let active = self.layer_meta[start..end]
                .iter()
                .filter(|o| o.blend == Blend::Additive && o.start_frame <= t && t < o.end_frame)
                .count();
            peak = peak.max(active);
        }
        if peak <= 4 {
            return;
        }
        let scale = (4.0 / peak as f32).powf(0.45).max(0.55);
        for (idx, meta) in self.layer_meta[start..end].iter().enumerate() {
            if meta.blend != Blend::Additive {
                continue;
            }
            let efl = &mut self.assets[start + idx].data;
            let base = meta.color_offset + 4;
            for k in 0..meta.color_keys {
                let p = base + k * 12;
                for c in 0..3 {
                    let ch = efl[p + 4 + c];
                    let scaled = if ch == 0 {
                        0
                    } else {
                        ((f32::from(ch) * scale).round() as u8).max(1)
                    };
                    efl[p + 4 + c] = scaled;
                    efl[p + 8 + c] = scaled;
                }
            }
        }
    }

    fn route(&mut self, start: u16) {
        self.normalize_additive_route(usize::from(start), usize::from(self.count));
        self.routes.extend(start.to_le_bytes());
        self.routes.extend((self.count - start).to_le_bytes());
    }
    /// Select the FZ mesh bank supplied by the caller. All emitted layers must use it.
    /// Place meshes from a second source bank in the upper half of the output ID space.
    pub fn use_extra_bank(&mut self, id: u16) {
        self.extra_bank = Some(id);
    }

    pub fn use_object_bank(&mut self, id: u16) {
        self.object_bank = id;
    }

    pub fn bank(&mut self, data: &[u8], bank: u16, selectors: &[u16]) -> Result<()> {
        self.moving_bank(data, bank, selectors, 0.)
    }

    pub fn configured_bank(
        &mut self,
        data: &[u8],
        bank: u16,
        selector: u16,
        options: BankOptions,
    ) -> Result<()> {
        let previous = (
            self.native_delay,
            self.absolute_ground,
            self.ceiling_mesh_keys,
            self.stepped_uv_keys,
            self.isolated_uv_tiles,
            self.native_depth_test,
            self.repeat_interval,
        );
        self.native_delay |= options.native_delay;
        self.absolute_ground = options.absolute_ground;
        self.ceiling_mesh_keys = options.ceiling_mesh_keys;
        self.stepped_uv_keys = options.stepped_uv_keys;
        self.isolated_uv_tiles = options.isolated_uv_tiles;
        self.native_depth_test = options.native_depth_test;
        self.repeat_interval = options.repeat_interval;
        let result = self.bank(data, bank, &[selector]);
        (
            self.native_delay,
            self.absolute_ground,
            self.ceiling_mesh_keys,
            self.stepped_uv_keys,
            self.isolated_uv_tiles,
            self.native_depth_test,
            self.repeat_interval,
        ) = previous;
        result
    }

    pub fn delayed_bank(&mut self, data: &[u8], bank: u16, selectors: &[u16]) -> Result<()> {
        let previous = self.native_delay;
        self.native_delay = true;
        let result = self.bank(data, bank, selectors);
        self.native_delay = previous;
        result
    }

    /// Schedule the second route separately so it can sample its own anchor.
    pub fn split_delayed_bank(
        &mut self,
        data: &[u8],
        bank: u16,
        selector: u16,
        lead: u16,
    ) -> Result<()> {
        let previous = self.native_delay;
        self.native_delay = true;
        let result = self
            .bank_layers(data, bank, &[selector], 0., &[], 0..=lead - 1)
            .and_then(|()| self.bank_layers(data, bank, &[selector], 0., &[], lead..=u16::MAX));
        self.native_delay = previous;
        result
    }

    pub fn delayed_bank_with_offsets(
        &mut self,
        data: &[u8],
        bank: u16,
        selector: u16,
    ) -> Result<Vec<u8>> {
        let first = self.assets.len();
        self.delayed_bank(data, bank, &[selector])?;
        let mut offsets = Vec::new();
        for asset in &mut self.assets[first..] {
            // Separate the EFL joint translation from its inherited orientation.
            let body = &mut asset.data[48..];
            let origin = word(body, 16) as usize + 32;
            let position = &mut body[origin..origin + 12];
            offsets.extend_from_slice(position);
            position.fill(0);
        }
        Ok(offsets)
    }

    pub fn moving_bank(
        &mut self,
        data: &[u8],
        bank: u16,
        selectors: &[u16],
        forward_per_tick: f32,
    ) -> Result<()> {
        self.bank_layers(data, bank, selectors, forward_per_tick, &[], 0..=u16::MAX)
    }

    // Combine repeated emissions on the same joint into one native route.
    pub fn staggered_bank(
        &mut self,
        data: &[u8],
        bank: u16,
        selector: u16,
        emissions: &[(u16, V3)],
    ) -> Result<()> {
        self.bank_layers(data, bank, &[selector], 0., emissions, 0..=u16::MAX)
    }

    fn bank_layers(
        &mut self,
        data: &[u8],
        bank: u16,
        selectors: &[u16],
        forward_per_tick: f32,
        emissions: &[(u16, V3)],
        delays: core::ops::RangeInclusive<u16>,
    ) -> Result<()> {
        let [emitters, vectors, colors, mesh_keys, short_defs, wide_defs] = bank_tables(data)?;
        let vector_curve = |id, initial, time_scale: f32| -> Keys {
            let mut keys: Keys = vectors
                .chunks_exact(24)
                .skip_while(|k| u16::from(k[18]) != id)
                .take_while(|k| u16::from(k[18]) == id)
                .map(|k| ((word(k, 12) as f32 * time_scale) as u32, vec(k, 0)))
                .collect();
            if keys.is_empty() {
                keys.push((0, initial));
            }
            keys
        };
        for &selector in selectors {
            let first = self.count;
            for (emitter, row) in emitters.chunks_exact(112).enumerate() {
                let delay = half(row, 78)?;
                if half(row, 80)? != selector || !delays.contains(&delay) {
                    continue;
                }
                let before = self.count;
                let definition = half(row, 76)?;
                let emitter_flags = word(row, 84);
                let wide = emitter_flags & 1 != 0;
                let (defs, stride) = if wide {
                    (wide_defs, 140)
                } else {
                    (short_defs, 56)
                };
                let rotation_offset = vec(row, 24);
                let base_scale = vec(row, 48);
                let scale_spread = vec(row, 60);
                // 81F482A4 passes row+92 to the child. 113CCAF0 and
                // 113CDE18 use the same multiplier for key times and lifetime.
                let rate = f32::from_bits(word(row, 92));
                let time_scale = if rate >= 0.01 { rate } else { 1. };
                for def in defs.chunks_exact(stride) {
                    if half(def, 4)? != definition {
                        continue;
                    }
                    let source_bank = half(def, 6)?;
                    let base: u16 = if source_bank == self.object_bank {
                        0
                    } else if Some(source_bank) == self.extra_bank {
                        0x8000
                    } else {
                        anyhow::bail!("unmapped object bank {source_bank}");
                    };
                    let mesh_id = |id: u16| -> Result<u16> {
                        ensure!(
                            self.extra_bank.is_none() || id < 0x8000,
                            "object bank mesh ID exceeds split namespace"
                        );
                        Ok(base | id)
                    };
                    // 113CFE32 evaluates the short definition's local rotation
                    // curve in degrees. Other rotation curves use radians.
                    let local_rotation_id = if wide { 0 } else { half(def, 38)? };
                    let rotation_id = if local_rotation_id != 0 {
                        local_rotation_id
                    } else {
                        half(def, 16)?
                    };
                    let source_life = half(def, 12)?;
                    if bank == 4037 && matches!(selector, 45 | 93) && source_life == 0 {
                        // 81F4F9B6 expires this layer before its first draw.
                        continue;
                    }
                    let life = ((f32::from(source_life) * time_scale).ceil() as u16).max(1);
                    // 81F4784A samples the local curve once per Frontier tick. Preserve
                    // the held pose and fractional key times on the pierce and sprint slash.
                    let tick_rotation = self.namespace == "frontier_sa"
                        || matches!((bank, selector), (4010, 10 | 12 | 13 | 38) | (4038, 5));
                    let mut rotation = if tick_rotation && local_rotation_id != 0 {
                        let keys = vector_curve(rotation_id, [0.; 3], 1.);
                        let looping = vectors
                            .chunks_exact(24)
                            .find(|key| u16::from(key[18]) == rotation_id)
                            .is_some_and(|key| key[16] & 1 != 0);
                        short_vector_samples(&keys, time_scale, life, looping)
                    } else {
                        vector_curve(rotation_id, [0.; 3], time_scale)
                    };
                    if bank == 4037
                        && local_rotation_id != 0
                        && vectors
                            .chunks_exact(24)
                            .find(|key| u16::from(key[18]) == local_rotation_id)
                            .is_some_and(|key| key[16] & 1 != 0)
                    {
                        // AFB2BC interpolates a repeating curve's final segment back to
                        // its first value. Keep the authored full turns as an unwrapped ramp.
                        let [(0, start), (period, end)] = rotation.as_mut_slice() else {
                            anyhow::bail!("expected a two-key magnetic effect rotation");
                        };
                        ensure!(*period != 0, "zero magnetic rotation period");
                        let cycles = f32::from(life) / *period as f32;
                        for (&from, to) in start.iter().zip(end) {
                            let turn = *to - from;
                            ensure!(
                                turn % 360. == 0.,
                                "magnetic rotation must loop by a whole turn"
                            );
                            *to = from + turn * cycles;
                        }
                        *period = u32::from(life);
                    }
                    for (_, angles) in &mut rotation {
                        if local_rotation_id != 0 {
                            *angles = angles.map(f32::to_radians);
                        }
                        for (angle, offset) in angles.iter_mut().zip(rotation_offset) {
                            *angle += offset;
                        }
                    }
                    let ck = half(def, if wide { 110 } else { 32 })?;
                    let mut color: Vec<_> = colors
                        .chunks_exact(16)
                        .skip_while(|k| u16::from(k[6]) != ck)
                        .take_while(|k| u16::from(k[6]) == ck)
                        // Source 113CCAF0 reads R,G,B,A at offsets 8..11.
                        // GU's native colour curve has the same byte order.
                        .map(|k| {
                            (
                                (word(k, 0) as f32 * time_scale) as u32,
                                [k[8], k[9], k[10], k[11]],
                            )
                        })
                        .collect();
                    if color.is_empty() {
                        color.push((0, [255; 4]));
                    }
                    // 113D1B30 / 113D0690 advance UV once per two bank frames.
                    let uv_mode = def[if wide { 108 } else { 22 }];
                    let mut uv_origin = [0.; 2];
                    let mut uv_keys = Vec::new();
                    let uv_stepped = uv_mode == 4
                        || wide && (5..=6).contains(&uv_mode)
                        || !wide && uv_mode == 7 && self.stepped_uv_keys;
                    let scroll_axes = match uv_mode {
                        0 => [false, false],
                        1 => [true, true],
                        2 => [true, false],
                        3 => [false, true],
                        4..=6 if uv_stepped => {
                            // HD 113D1CF0 / 113D1DC0 / 113D1E45 step a tiled
                            // texture over the authored, time-scaled period. Vita
                            // 81F4BAA4 mode 4 reads the short definition at +24/+28.
                            let (tiles, period) = if wide {
                                (half(def, 112)?, f32::from(half(def, 114)?))
                            } else {
                                (half(def, 24)?, word(def, 28) as i32 as f32)
                            };
                            let tiles = u32::from(tiles);
                            ensure!(tiles > 0, "empty UV atlas");
                            let span = ((period * time_scale) as u32).max(1);
                            let dwell = span / tiles;
                            ensure!(dwell > 0, "zero UV atlas tile duration");
                            let side = if uv_mode == 4 { tiles.isqrt() } else { tiles };
                            for frame in (0..=u32::from(life)).step_by(2) {
                                let index = frame / dwell;
                                let tile = index % tiles;
                                let [x, y] = match uv_mode {
                                    4 if !wide => [index % side, tile / side],
                                    4 => [tile % side, tile / side],
                                    5 => [tile, 0],
                                    _ => [0, tile],
                                };
                                let value = [x as f32 / side as f32, y as f32 / side as f32, 0.];
                                if uv_keys.last().is_none_or(|&(_, prior)| prior != value) {
                                    uv_keys.push((frame, value));
                                }
                            }
                            [false, false]
                        }
                        7 if !wide => {
                            // 113D0A17 samples a vector UV offset at particle age.
                            let id = word(def, 24).try_into()?;
                            let keys = vector_curve(id, [0.; 3], time_scale);
                            let [u, v, _] = keys[0].1;
                            if keys.iter().all(|(_, p)| p[..2] == [u, v]) {
                                uv_origin = [u, v];
                            } else {
                                uv_keys = keys;
                            }
                            [false, false]
                        }
                        mode if wide => anyhow::bail!("unsupported wide Frontier UV mode {mode}"),
                        mode => anyhow::bail!("unsupported Frontier UV mode {mode}"),
                    };
                    let mut uv_speed = [0.; 2];
                    for (axis, enabled) in scroll_axes.into_iter().enumerate() {
                        if !enabled {
                            continue;
                        }
                        let period = if wide {
                            let period = half(def, 112 + 2 * axis)?;
                            ensure!(period != 0, "zero wide UV scroll period");
                            f32::from(period)
                        } else {
                            let period = word(def, 24 + 4 * axis) as i32;
                            ensure!(period != 0, "zero UV scroll period");
                            period as f32
                        };
                        uv_speed[axis] = 0.5 / (period * time_scale);
                    }
                    let mesh = mesh_id(half(def, 8)?)?;
                    let flags = word(def, 0);
                    let movement_id = half(def, 14)?;
                    let short_ground = !wide && (bank == 4035 || self.absolute_ground);
                    // 113D05F0 (short) and 113D20E0 (wide) replace RGB with
                    // the map dust colour. Use the same map 0 tint for both.
                    if (wide || short_ground || bank == 4006) && flags & 0x40 != 0 {
                        for (_, [r, g, b, _]) in &mut color {
                            [*r, *g, *b] = [126, 118, 109];
                        }
                    }
                    let (movement, scale) = if wide {
                        let velocity = vector_curve(movement_id, [1.; 3], time_scale);
                        wide_curves(def, life, base_scale, &velocity)
                    } else {
                        let scale = vector_curve(half(def, 18)?, [1.; 3], time_scale)
                            .into_iter()
                            .map(|(t, v)| (t, core::array::from_fn(|i| v[i] * base_scale[i])))
                            .collect();
                        let movement = if matches!(bank, 4016..=4019) && movement_id != 0 {
                            let keys = vector_curve(movement_id, [0.; 3], 1.);
                            let looping = vectors
                                .chunks_exact(24)
                                .find(|key| u16::from(key[18]) == movement_id)
                                .is_some_and(|key| key[16] & 1 != 0);
                            short_vector_samples(&keys, time_scale, life, looping)
                        } else {
                            vector_curve(movement_id, [0.; 3], time_scale)
                        };
                        (movement, scale)
                    };
                    // 81E98634 moves the parent of the vacuum ring. A GU world
                    // emitter samples its anchor once, so add the parent's travel.
                    let movement = if forward_per_tick != 0. {
                        (0..=u32::from(life))
                            .map(|frame| {
                                let mut offset = sample(&movement, frame);
                                offset[2] += forward_per_tick * (frame / 2) as f32;
                                (frame, offset)
                            })
                            .collect()
                    } else {
                        movement
                    };
                    let mut position = vec(row, 0);
                    if short_ground
                        || (!wide && matches!(bank, 4016..=4019))
                        || (!wide && self.namespace == "frontier_ls" && matches!(bank, 4007 | 4036))
                    {
                        // 113CF31B samples the absolute offset. GU travel
                        // integrates deltas, so seed the emitter at its first key.
                        for (origin, offset) in position.iter_mut().zip(movement[0].1) {
                            *origin += offset;
                        }
                    }
                    // Keep the existing shockwave and ready atlases. The other
                    // bank layers use native colour keys like the other weapons.
                    let sheet = (bank == 4022 && matches!(selector, 5 | 6 | 10 | 16 | 21))
                        .then(|| Sheet::new(self.count, mesh, life, &color, uv_speed));
                    let facing = match Facing::from_frontier(flags) {
                        // The particle inherits actor yaw for travel while its
                        // billboard separately faces the camera.
                        Facing::Camera
                            if (wide || short_ground)
                                && movement.iter().any(|(_, p)| *p != [0.; 3]) =>
                        {
                            Facing::CameraPosition
                        }
                        facing => facing,
                    };
                    let camera_depth = if !wide {
                        vector_curve(half(def, 34)?, [0.; 3], time_scale)
                    } else {
                        Vec::new()
                    };
                    let layer = Layer {
                        mesh,
                        // 113CE033 advances two bank frames per 30 Hz simulation tick.
                        frames_per_second: 60.,
                        blend: Blend::from_frontier(def[if wide { 107 } else { 21 }]),
                        delay: delay - delays.start(),
                        life,
                        count: half(row, 88)?,
                        position,
                        spread: vec(row, 12),
                        rotation,
                        rotation_range: vec(row, 36),
                        proportional_rotation: false,
                        scale,
                        scale_range: core::array::from_fn(|i| {
                            if base_scale[i] == 0. {
                                0.
                            } else {
                                scale_spread[i] / base_scale[i]
                            }
                        }),
                        movement,
                        color,
                        uv_speed,
                        uv_origin,
                        uv_keys,
                        uv_stepped,
                        pulse: false,
                        // FZ 81F4E4C2 and 81F4FF30 apply local X, Y, Z in sequence.
                        rotation_order: EulerOrder::LocalXyz,
                        facing,
                        // FZ 817BD7A0 mode 0 takes the live joint basis for the
                        // attached 4014/4015 (w12) and 4022 (w00) motion effects.
                        // 81216E36, 81E70430 and 811F5D2E also use joint bases.
                        inherit_joint_rotation: matches!(
                            (bank, selector),
                            (4010, 12 | 13)
                                | (4014, 2 | 3)
                                | (4015, 4 | 13)
                                | (4022, 9 | 12)
                                | (4016..=4019, 8)
                                | (4023, 5)
                                | (4007, 8..=10)
                        ),
                        camera_depth,
                        // FZ 81F482A4 samples independent X/Y mirror signs.
                        draw_flags: (emitter_flags as u8 >> 2) & 3,
                        // FZ HD 113CEC2B / 113D3354 select the soft-particle draw.
                        soft_particle: if self.native_depth_test {
                            0.
                        } else {
                            f32::from_bits(word(def, if wide { 128 } else { 40 }))
                        },
                    };
                    let mesh_key = half(def, 10)?;
                    let mut keys = vec![(0, mesh)];
                    let mut previous_key = None;
                    for key in mesh_keys.chunks_exact(16) {
                        if half(key, 6)? != mesh_key {
                            continue;
                        }
                        let id = word(key, 8) as i32;
                        if !self.ceiling_mesh_keys && bank != 4023 && (bank, selector) != (4010, 38)
                        {
                            if let Ok(id) = u16::try_from(id) {
                                self.meshes.insert(usize::from(mesh_id(id)?));
                            }
                            continue;
                        }
                        let time = (word(key, 0) as f32 * time_scale) as u32;
                        // 81F4ED5E uses the first key whose time >= age. The
                        // next mesh appears on the following two-frame Vita tick.
                        let frame = if self.ceiling_mesh_keys {
                            previous_key
                                .replace(time)
                                .map_or(0, |past| 2 * (past / 2 + 1))
                        } else {
                            time
                        };
                        let Ok(id) = u16::try_from(id) else { continue };
                        let id = mesh_id(id)?;
                        if frame >= u32::from(life) {
                            continue;
                        }
                        let last = keys.last_mut().unwrap();
                        if frame == last.0 {
                            last.1 = id;
                        } else if last.1 != id {
                            ensure!(frame > last.0, "mesh keys out of order");
                            keys.push((frame, id));
                        }
                    }
                    if !emissions.is_empty() {
                        ensure!(
                            sheet.is_none() && keys.len() == 1,
                            "staggered layers need a fixed mesh"
                        );
                        for &(delay, offset) in emissions {
                            let mut layer = layer.clone();
                            layer.delay = layer
                                .delay
                                .checked_add(delay)
                                .context("effect delay overflow")?;
                            for (position, offset) in layer.position.iter_mut().zip(offset) {
                                *position += offset;
                            }
                            self.layer(layer, None)?;
                        }
                    } else if keys.len() > 1 {
                        ensure!(sheet.is_none(), "animated mesh with an atlas");
                        let seed = u32::from(bank) << 16 | emitter as u32;
                        let count = layer.count;
                        for particle in 0..count {
                            let single = Layer {
                                count: 1,
                                ..layer.clone()
                            };
                            self.mesh_track(
                                single,
                                &keys,
                                seed.wrapping_add(u32::from(particle) * 65537),
                            )?;
                        }
                    } else {
                        self.layer(
                            Layer {
                                mesh: keys[0].1,
                                ..layer
                            },
                            sheet,
                        )?;
                    }
                }
                ensure!(
                    self.count > before,
                    "missing definition for emitter {selector}"
                );
            }
            ensure!(self.count > first, "missing Frontier emitter {selector}");
            self.route(first);
        }
        Ok(())
    }
    pub fn charge(&mut self) -> Result<()> {
        let first = self.count;
        for kind in 0..2 {
            for mirrored in [false, true] {
                let rate = [364., 127.][kind] * core::f32::consts::TAU / 65536.;
                let y = if mirrored { core::f32::consts::PI } else { 0. };
                self.layer(
                    Layer {
                        // FZ 81FCADFA draws the m66 sprite with source-alpha addition.
                        blend: [Blend::Additive, Blend::Alpha][kind],
                        rotation: vec![(0, [0., y, 0.]), (600, [0., y, 600. * rate])],
                        rotation_range: [0., 0., core::f32::consts::PI],
                        scale: if kind == 0 {
                            vec![(0, [2., 2., 1.]), (2, [3., 3., 1.]), (4, [2., 2., 1.])]
                        } else {
                            vec![(0, [2., 2., 1.]), (90, [5., 5., 1.])]
                        },
                        color: if kind == 0 {
                            vec![
                                (0, [0; 4]),
                                (30, [255, 192, 64, 96]),
                                (90, [255, 192, 64, 96]),
                            ]
                        } else {
                            vec![(0, [224, 32, 32, 0]), (90, [224, 32, 32, 96])]
                        },
                        pulse: kind == 0,
                        facing: Facing::Camera,
                        ..Layer::legacy([CHARGE_AURA_MESH, 72][kind], 600)
                    },
                    None,
                )?;
            }
        }
        self.route(first);
        for level in 1..=4 {
            let first = self.count;
            let factor = 0.5 + 0.25 * level as f32;
            for kind in 0..2 {
                let scale: &[(u32, f32)] = if kind == 0 {
                    &[(0, 6.), (3, 3.), (12, 2.)]
                } else {
                    &[(0, 0.2), (2, 1.), (8, 1.5)]
                };
                self.layer(
                    Layer {
                        blend: [Blend::Additive, Blend::Alpha][kind],
                        rotation_range: if kind == 0 {
                            [0., 0., core::f32::consts::PI]
                        } else {
                            [0.; 3]
                        },
                        scale: scale
                            .iter()
                            .map(|&(t, s)| (t, [s * factor, s * factor, factor]))
                            .collect(),
                        color: vec![
                            (0, [255, 176, 176, 255]),
                            (if kind == 0 { 3 } else { 2 }, [255, 176, 176, 255]),
                            (if kind == 0 { 12 } else { 8 }, [64, 0, 0, 16]),
                        ],
                        facing: Facing::Camera,
                        ..Layer::legacy([CHARGE_AURA_MESH, 88][kind], [12, 8][kind])
                    },
                    None,
                )?;
            }
            self.route(first);
        }
        Ok(())
    }

    // FZ family 41. Types 0, 4 and 17 use meshes 827BFD4C, lifetimes
    // 827BFD58 and delays 827BFD64. Type 4 omits layers 3 and 5–7.
    pub fn charged_slash(&mut self) -> Result<()> {
        self.sword_flash(4)
    }

    pub fn sword_flash(&mut self, kind: u8) -> Result<()> {
        let blue = kind == 17;
        let bright = if blue { [128, 128, 255, 255] } else { [255; 4] };
        let fade = |mut color: [u8; 4]| {
            color[3] = 0;
            color
        };
        let middle = if blue {
            [128, 0, 255, 16]
        } else {
            [255, 0, 0, 16]
        };
        let dark = if blue { [128, 0, 0, 16] } else { middle };
        let first = self.count;
        for (mesh, delay, life, scales, colors) in [
            (
                81,
                0,
                6,
                &[(0, 1.), (6, 5.)][..],
                &[(0, bright), (6, fade(bright))][..],
            ),
            (
                81,
                2,
                12,
                &[(0, 2.), (12, 0.5)][..],
                &[(0, bright), (4, middle), (12, [0; 4])][..],
            ),
            (
                66,
                4,
                10,
                &[(0, 10.), (4, 4.), (10, 1.)][..],
                &[(0, bright), (6, dark), (10, [0; 4])][..],
            ),
            (
                88,
                2,
                6,
                &[(0, 0.5), (6, 1.2)][..],
                &[(0, [0, 0, 0, 255]), (4, [0, 0, 0, 255]), (6, [0; 4])][..],
            ),
        ] {
            if kind == 4 && mesh == 88 {
                continue;
            }
            let mut flash = Layer::legacy(mesh, life);
            flash.delay = delay;
            if mesh == 88 {
                flash.blend = Blend::Alpha;
            }
            flash.facing = Facing::Camera;
            flash.scale = scales.iter().map(|&(t, s)| (t, [s, s, 1.])).collect();
            flash.color = colors.to_vec();
            if mesh == 66 {
                flash.rotation_range[2] = core::f32::consts::PI;
            }
            self.layer(flash, None)?;
        }
        self.route(first);
        let first = self.count;
        let mut ring = Layer::legacy(42, 4);
        ring.delay = if kind == 4 { 2 } else { 5 };
        ring.scale = vec![(0, [4., 1., 4.]), (4, [12., 1., 12.])];
        ring.color = vec![
            (0, [bright[0], bright[1], bright[2], 128]),
            (4, fade(bright)),
        ];
        self.layer(ring, None)?;
        self.route(first);
        if kind != 4 {
            for delay in [5, 9, 13] {
                for direction in [1., -1.] {
                    let first = self.count;
                    let mut streak = Layer::legacy(38, 8);
                    streak.delay = delay;
                    // Source 81FC9E0A truncates (5461 + rand12) / 8, giving a
                    // speed of 682..1194 angle units/tick, with a separate sign bit.
                    let mean = 938. * core::f32::consts::TAU / 65536.;
                    streak.rotation.push((8, [0., 0., 8. * direction * mean]));
                    streak.proportional_rotation = true;
                    streak.rotation_range[2] = direction * 256. / 938.;
                    streak.scale = vec![(0, [4., 4., 1.]), (8, [6., 6., 1.])];
                    streak.color = vec![
                        (
                            0,
                            if blue {
                                [0, 0, 255, 128]
                            } else {
                                [255, 0, 0, 128]
                            },
                        ),
                        (8, [0; 4]),
                    ];
                    self.layer(streak, None)?;
                    self.route(first);
                }
            }
        }
        Ok(())
    }

    pub fn parry_impact(&mut self) -> Result<()> {
        // 81F86288 starts at -4, advances two units/tick, and draws meshes
        // 1..15 once each after crossing zero (81F867C0, subtype 13).
        let first = self.count;
        for mesh in 1..=15 {
            let mut layer = Layer::legacy(mesh, 1);
            layer.delay = mesh + 1;
            layer.scale = vec![(0, [1.5; 3])];
            layer.color = vec![(0, [255, 128, 128, 255])];
            layer.facing = Facing::Camera;
            self.layer(layer, None)?;
        }
        // 81FA1032 subtype 17 chooses a spark variant again on each of two
        // ticks. Runtime selects one route per tick. The ray is independent.
        let mut ray = Layer::legacy(21, 5);
        ray.scale = vec![
            (0, [0.; 3]),
            (1, [1.5; 3]),
            (2, [4.5, 4.5, 1.5]),
            (5, [6., 6., 1.5]),
        ];
        ray.color = vec![
            (0, [255, 128, 128, 0]),
            (1, [255, 128, 128, 255]),
            (2, [255, 128, 128, 255]),
            (5, [255, 128, 128, 51]),
        ];
        ray.camera_depth = vec![(0, [0., 0., 20.])];
        ray.position[1] = 10.;
        ray.spread = [2.; 3];
        self.layer(ray, None)?;
        self.route(first);
        for delay in 0..2 {
            for mesh in 32..=34 {
                let first = self.count;
                let mut spark = Layer::legacy(mesh, 1);
                spark.delay = delay;
                spark.facing = Facing::Camera;
                spark.rotation_range[2] = core::f32::consts::PI;
                let size = 1.5 * f32::from(delay + 1);
                spark.scale = vec![(0, [size, size, 1.5])];
                spark.color = vec![(0, [255, 128, 128, 255])];
                spark.camera_depth = vec![(0, [0., 0., 15.])];
                spark.position[1] = 10.;
                spark.spread = [2.; 3];
                self.layer(spark, None)?;
                self.route(first);
            }
        }
        Ok(())
    }

    fn surface_spray(&mut self, size: f32, soft_particle: f32) -> Result<()> {
        let white = [255; 4];
        // 81F90ADA type 5: six surface sprites, alternating a four-tick delay.
        for i in 0..6 {
            let mut surface = Layer::legacy(26, 20);
            surface.facing = Facing::Camera;
            surface.blend = Blend::Alpha;
            surface.soft_particle = soft_particle;
            surface.delay = 4 * (i % 2);
            surface.spread = [5.12 * size * f32::from(i), 0., 5.12 * size * f32::from(i)];
            surface.scale = [
                (0, 1.3, 0.7),
                (1, 1.3, 0.7),
                (4, 2.28, 2.28),
                (9, 2.88, 2.8),
                (13, 3.46, 2.9),
                (20, 3.9, 2.75),
            ]
            .map(|(t, x, y)| (t, [size * x, size * y, size]))
            .to_vec();
            surface.color = vec![(0, white), (9, white), (20, [255, 255, 255, 25])];
            self.layer(surface, None)?;
        }
        Ok(())
    }

    pub fn footfalls(&mut self, soft_particle: f32) -> Result<()> {
        let first = self.count;
        self.surface_spray(0.45, soft_particle)?;
        self.route(first);
        // 81F9A86C uses common mesh 74. Normal contacts create one
        // particle, while type 7 (a full-body slide) creates five.
        self.contact_dust(1, soft_particle)?;
        self.contact_dust(5, soft_particle)
    }

    pub fn sharpen(&mut self) -> Result<()> {
        // The contact cues share Frontier spark meshes at the wrist.
        let first = self.count;
        for (mesh, speed, up) in [(32, -8., 9.), (33, 7., 11.), (34, 2., 14.)] {
            let mut spark = Layer::legacy(mesh, 7);
            spark.facing = Facing::Camera;
            spark.rotation_range[2] = core::f32::consts::PI;
            spark.scale = vec![(0, [0.8; 3]), (7, [0.35; 3])];
            spark.color = vec![(0, [255, 209, 136, 255]), (7, [255, 143, 44, 0])];
            spark.movement = (0..=7)
                .map(|tick| {
                    let t = tick as f32;
                    (tick, [t * speed, t * (up - t), t * 5.])
                })
                .collect();
            self.layer(spark, None)?;
        }
        self.route(first);

        // FZ family 21 in 81F994F8 / 81F9A86C. Six layers use the
        // scale and alpha tables at 82C86650–82C86808.
        let first = self.count;
        let scales: [&[(u32, f32, f32)]; 6] = [
            &[(0, 0.75, 0.75), (6, 2.4, 2.4), (14, 3.5, 3.5)],
            &[(0, 2., 2.), (5, 10., 10.), (16, 12., 12.)],
            &[(0, 3., 3.), (9, 3., 3.), (16, 0., 0.)],
            &[(0, 7.5, 7.5), (4, 7.5, 7.5), (9, 4.5, 4.5), (16, 0., 0.)],
            &[(0, 1., 2.), (4, 0.75, 20.), (13, 0.4, 18.)],
            &[(0, 2., 1.), (4, 20., 0.75), (13, 18., 0.4)],
        ];
        let opacity = [
            (6, 14, 26),
            (5, 16, 26),
            (9, 16, 0),
            (9, 16, 0),
            (6, 13, 0),
            (6, 13, 0),
        ];
        let previous = self.native_delay;
        self.native_delay = true;
        for (i, (scale, (hold, end, alpha))) in scales.into_iter().zip(opacity).enumerate() {
            let mut layer = Layer::legacy(if i == 0 { 65 } else { 64 }, end as u16);
            // 81F99FA4 starts the last layer at -2. All six layers share
            // the generator's angle; independent ranges break the cross.
            layer.delay = if i == 5 { 2 } else { 0 };
            let size = if i == 0 { 2. } else { 1. };
            layer.scale = scale
                .iter()
                .map(|&(t, x, y)| (t, [x * size, y * size, size]))
                .collect();
            layer.color = vec![
                (0, [191, 191, 255, 255]),
                (hold, [191, 191, 255, 255]),
                (end, [191, 191, 255, alpha]),
            ];
            layer.facing = Facing::Camera;
            layer.draw_flags = CAMERA_DEPTH_ALONG_VIEW;
            layer.camera_depth = vec![(0, [0., 0., 30.])];
            let step = 182. * core::f32::consts::TAU / 65536.;
            // The normal billboard inherits the world pose's shared Z
            // angle. The first native tick already evaluates age 1.
            let start = f32::from(layer.delay);
            layer.rotation[0].1[2] = start * step;
            layer
                .rotation
                .push((end, [0., 0., (start + end as f32) * step]));
            self.layer(layer, None)?;
        }
        self.native_delay = previous;
        self.route(first);
        Ok(())
    }

    pub fn contact_dust(&mut self, count: u16, soft_particle: f32) -> Result<()> {
        let first = self.count;
        let mut dust = Layer::legacy(74, 16);
        dust.count = count;
        dust.blend = Blend::Alpha;
        dust.spread = if count > 1 { [30., 0., 30.] } else { [0.; 3] };
        dust.facing = Facing::Camera;
        dust.soft_particle = soft_particle;
        dust.scale = vec![(0, [0.55; 3]), (16, [1.5; 3])];
        dust.color = vec![(0, [255, 255, 255, 130]), (16, [255, 255, 255, 0])];
        dust.movement.push((16, [0., 32., 0.]));
        self.layer(dust, None)?;
        self.route(first);
        Ok(())
    }

    pub fn gunlance_shell_feedback(&mut self) -> Result<()> {
        // Type 31/3 and 31/7 launch spent casings from the breech.
        let first = self.count;
        let mut casing = Layer::legacy(151, 22);
        casing.blend = Blend::Alpha;
        casing.scale = vec![(0, [0.7; 3])];
        casing.spread = [4., 4., 8.];
        casing.rotation_range = [1.; 3];
        casing.rotation.push((22, [5., 3., 1.]));
        casing.movement = (0..=22)
            .map(|age| {
                let t = age as f32;
                (age, [3.6 * t, 12. * t - 0.68 * t * t, -1.4 * t])
            })
            .collect();
        casing.color = vec![
            (0, [205, 172, 118, 255]),
            (16, [205, 172, 118, 255]),
            (22, [205, 172, 118, 0]),
        ];
        self.layer(casing, None)?;
        self.route(first);

        self.wyvern_charge()?;

        // Local equivalents of the 4004 chambering layers.
        for (mesh, life, size, tint) in [
            (66, 12, 1.1, [255, 209, 135, 126]), // one shell inserted
            (74, 19, 0.9, [187, 178, 163, 96]),  // chamber vapour
        ] {
            let first = self.count;
            let mut layer = Layer::legacy(mesh, life);
            layer.facing = Facing::Camera;
            let end = u32::from(life);
            layer.scale = vec![(0, [size * 0.6; 3]), (4, [size; 3]), (end, [size * 1.3; 3])];
            let clear = [tint[0], tint[1], tint[2], 0];
            layer.color = vec![(0, clear), (3, tint), (end, clear)];
            layer.soft_particle = if mesh == 74 { 0.03 } else { 0.01 };
            if mesh == 74 {
                layer.blend = Blend::Alpha;
                layer.movement = vec![(0, [0.; 3]), (end, [0., 28., 8.])];
            }
            self.layer(layer, None)?;
            self.route(first);
        }

        // FZ 31/6 and 31/8 run four short afterburn layers in succession.
        let first = self.count;
        for delay in [0, 6, 12, 18] {
            let mut smoke = Layer::legacy(74, 19);
            smoke.delay = delay;
            smoke.facing = Facing::Camera;
            smoke.blend = Blend::Alpha;
            smoke.soft_particle = 0.03;
            smoke.spread = [12., 5., 12.];
            smoke.scale = vec![(0, [0.45; 3]), (19, [1.35; 3])];
            smoke.color = vec![
                (0, [212, 201, 181, 0]),
                (3, [212, 201, 181, 74]),
                (19, [212, 201, 181, 0]),
            ];
            smoke.movement = vec![(0, [0.; 3]), (19, [0., 44., 12.])];
            self.layer(smoke, None)?;
        }
        self.route(first);

        // Type 31/0 (81FC3396). The muzzle flash uses meshes 16, 17 and 81
        // with the scale and color curves at 82C8B038..82C8B130.
        for size in [0.8, 1.2, 2.] {
            let first = self.count;
            for (mesh, facing, peak, start, middle, end) in [
                (16, Facing::World, 2, [0.; 3], [6., 6., 1.], [3., 3., 1.]),
                (
                    17,
                    Facing::CameraAlongZ,
                    2,
                    [0.; 3],
                    [3., 1., 2.],
                    [1., 1., 5.],
                ),
                (81, Facing::Camera, 3, [1.; 3], [6., 6., 1.], [6., 6., 1.]),
            ] {
                // 81FC1280 keeps all three layers alive for six source ticks.
                let mut flash = Layer::legacy(mesh, 6);
                flash.facing = facing;
                flash.inherit_joint_rotation = true;
                flash.soft_particle = 0.01;
                let sized = |scale: V3| scale.map(|axis| axis * size);
                flash.scale = vec![(0, sized(start)), (peak, sized(middle))];
                flash.color = if mesh == 81 {
                    vec![(0, [255; 4]), (3, [48, 16, 64, 16])]
                } else {
                    flash.scale.insert(1, (1, sized(start)));
                    flash.scale.push((6, sized(end)));
                    vec![
                        (0, [255, 255, 255, 0]),
                        (2, [255; 4]),
                        (6, [48, 16, 64, 16]),
                    ]
                };
                self.layer(flash, None)?;
            }
            self.route(first);
        }
        Ok(())
    }

    pub fn wyvern_blast(&mut self, chamber_bank: &[u8]) -> Result<()> {
        let previous = self.native_delay;
        self.native_delay = true;
        // Vita 81FC250A, type 31/1 variant 3. The three groups reuse the
        // same source positions at 82C8B2E8. 8100C160 rotates that offset
        // by 0x3f0bd989 radians (about 31.3°) before the node 14 transform.
        let (sin, cos) = f32::from_bits(0x3f0bd989).sin_cos();
        let first = self.count;
        for (mesh, delay, distance, size) in [
            (74, 14, 320., 1.4),
            (74, 17, 480., 1.6),
            (74, 20, 640., 1.6),
            (78, 8, 320., 1.4),
            (78, 11, 480., 1.6),
            (78, 14, 640., 1.6),
            (94, 6, 320., 1.4),
            (94, 9, 480., 1.6),
            (94, 12, 640., 1.6),
            (78, 5, 160., 1.2),
            (94, 3, 160., 1.2),
        ] {
            let spread = if mesh == 74 { [25.; 3] } else { [0.; 3] };
            let layer = Self::gunlance_blast_layer(
                mesh,
                delay,
                [distance * sin, 0., distance * cos],
                size,
                spread,
                50,
            );
            self.layer(layer, None)?;
        }
        self.route(first);

        self.gunlance_smoke(60)?;
        // 81E482A0 -> 812025C2 submits 4004:5 at node 14 for chambered fire.
        // 81E482A0 selects 0–4 from the damaging weapon attribute.
        self.bank(chamber_bank, 4004, &[5, 0, 1, 2, 3, 4])?;
        // Type 31/1 variant 2 samples this spread from -150 rather than
        // centering it at zero, then rotates the sample around the Y axis.
        let first = self.count;
        for (mesh, delays) in [(74, [10, 14, 19]), (78, [4, 8, 13])] {
            for (delay, size) in delays.into_iter().zip([1., 1.2, 1.5]) {
                // The caller samples the same three positions for smoke, flashes and audio.
                let spread = if mesh == 74 { [25.; 3] } else { [0.; 3] };
                let layer = Self::gunlance_blast_layer(mesh, delay, [0.; 3], size, spread, 48);
                self.layer(layer, None)?;
            }
        }
        self.route(first);
        // 81FC250A type 31/1 variants 0 and 1. The three distances are
        // shared by each group; the delays and scales differ by layer.
        for (parent_life, groups) in [
            (38, &[(74, [4, 6, 8], [0.6, 0.5, 0.4])][..]),
            (
                46,
                &[
                    (74, [10, 13, 16], [0.3, 0.6, 1.]),
                    (78, [4, 7, 10], [0.3, 0.6, 1.]),
                    (94, [2, 5, 8], [0.3, 0.6, 1.]),
                ],
            ),
        ] {
            let first = self.count;
            for &(mesh, delays, sizes) in groups {
                for ((delay, size), distance) in
                    delays.into_iter().zip(sizes).zip([80., 160., 240.])
                {
                    let spread = if mesh == 74 { [25.; 3] } else { [0.; 3] };
                    let layer = Self::gunlance_blast_layer(
                        mesh,
                        delay,
                        [distance * sin, 0., distance * cos],
                        size,
                        spread,
                        parent_life,
                    );
                    self.layer(layer, None)?;
                }
            }
            self.route(first);
        }
        // 81FA9078 uses delays 40, 40, 46 and 60 for arguments 0..3.
        self.gunlance_smoke(40)?;
        self.gunlance_smoke(46)?;
        self.bank(chamber_bank, 4004, &[7])?;
        self.gunlance_impact()?;
        self.native_delay = previous;
        Ok(())
    }

    // 816EFCC4 case 28 starts 14/0 and 14/8 at unit scale. 81F9B6FE
    // samples the curves from local age one. The main flash and dust
    // use independent lifetimes, even though they share the contact point.
    fn gunlance_impact(&mut self) -> Result<()> {
        let first = self.count;
        let mut emit = |mesh, delay, scales: &[(u32, f32)], fade, life, depth| -> Result<()> {
            let mut layer = Layer::legacy(mesh, life);
            layer.delay = delay;
            layer.facing = Facing::Camera;
            layer.rotation_range[2] = std::f32::consts::PI;
            layer.scale = scales.iter().map(|&(t, s)| (t, [s, s, 1.])).collect();
            layer.color = vec![
                (1, [255; 4]),
                (fade, [255; 4]),
                (life.into(), [255, 255, 255, 0]),
            ];
            layer.camera_depth = vec![(0, [0., 0., depth])];
            if mesh == 78 {
                // 827B8FF8 advances through the 4x4 atlas at these ages.
                layer.uv_stepped = true;
                layer.uv_keys = [1, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 15, 17, 19, 21]
                    .into_iter()
                    .enumerate()
                    .map(|(tile, age)| (age, [(tile % 4) as f32 / 4., (tile / 4) as f32 / 4., 0.]))
                    .collect();
            }
            if matches!(mesh, 77 | 79) {
                layer.blend = Blend::Alpha;
                if mesh == 77 {
                    layer.uv_origin[1] = 0.25;
                }
                layer
                    .movement
                    .push((life.into(), [0., f32::from(life) * 0.75575, 0.]));
            }
            self.layer(layer, None)
        };
        emit(78, 0, &[(1, 7. / 15.), (3, 1.)], 22, 27, 10.)?;
        emit(80, 0, &[(1, 1.), (2, 2.5), (3, 3.), (6, 2.6)], 3, 8, 20.)?;
        emit(88, 0, &[(1, 0.5), (4, 2.25), (9, 4.)], 4, 9, 0.)?;
        for delay in 3..=6 {
            emit(78, delay, &[(1, 7. / 15.), (3, 1.)], 22, 27, 10.)?;
        }
        for kind in 0..4 {
            let (middle, fade, end) = if kind & 2 == 0 {
                (10, 40, 80)
            } else {
                (8, 28, 60)
            };
            let mesh = if kind & 1 == 0 { 77 } else { 79 };
            emit(
                mesh,
                6,
                &[(1, 0.9), (middle, 1.), (fade, 1.15), (end, 1.25)],
                fade,
                end as u16,
                0.,
            )?;
        }
        self.route(first);
        Ok(())
    }

    fn gunlance_smoke(&mut self, delay: u16) -> Result<()> {
        // Vita 81FA920E samples curves 15 and 16 at ages 1..20.
        // 81FAA428 doubles the type 18/12 scale and draws mesh 20.
        let first = self.count;
        for i in 0..5 {
            let mut smoke = Layer::legacy(20, 20);
            smoke.delay = delay + 3 * i;
            // 81FAA428 uses the default SRC_ALPHA / INV_SRC_ALPHA draw for type 12.
            smoke.blend = Blend::Alpha;
            smoke.facing = Facing::Camera;
            smoke.rotation_range[2] = std::f32::consts::PI;
            smoke.scale = vec![(0, [0.5; 3]), (20, [2.; 3])];
            smoke.color = vec![(0, [255; 4]), (10, [255; 4]), (20, [255, 255, 255, 0])];
            smoke.movement.push((20, [0., 10., 0.]));
            self.layer(smoke, None)?;
        }
        self.route(first);
        Ok(())
    }

    fn gunlance_blast_layer(
        mesh: u16,
        delay: u16,
        position: V3,
        size: f32,
        spread: V3,
        parent_life: u16,
    ) -> Layer {
        let (last_frame, start, end, color) = match mesh {
            74 => (
                30,
                10.,
                12.,
                vec![
                    (0, [192, 96, 0, 0]),
                    (3, [192, 96, 0, 255]),
                    (10, [0, 0, 0, 255]),
                    (30, [0; 4]),
                ],
            ),
            78 => (
                25,
                1.,
                1.5,
                vec![(0, [255; 4]), (15, [255; 4]), (25, [0; 4])],
            ),
            _ => (
                3,
                10.,
                12.,
                vec![(0, [255, 223, 159, 255]), (3, [128, 64, 0, 16])],
            ),
        };
        // Vita first draws age zero on the delay tick. GU first draws at
        // particle age one, one tick after its native wait expires.
        let life = (last_frame + 1).min(parent_life - delay + 1);
        let mut layer = Layer::legacy(mesh, life);
        layer.delay = delay - 1;
        layer.facing = Facing::Camera;
        layer.position = position;
        layer.spread = spread;
        layer.color = color
            .into_iter()
            .map(|(age, color)| (age + 1, color))
            .collect();
        layer.scale = vec![
            (1, [start * size, start * size, 1.]),
            (u32::from(last_frame + 1), [end * size, end * size, 1.]),
        ];
        if mesh == 78 {
            // 81FC1280 advances the tile and moves this child along the launch axis.
            let (sin, cos) = f32::from_bits(0x3f0bd989).sin_cos();
            let travel = 10. * f32::from(life) / f32::from(parent_life);
            layer
                .movement
                .push((u32::from(life), [sin * travel, 0., cos * travel]));
            layer.facing = Facing::CameraWithLocalTravel;
            layer.inherit_joint_rotation = true;
            layer.uv_stepped = true;
            layer.uv_keys = (0..16)
                .map(|tile| {
                    (
                        tile + 1,
                        [(tile % 4) as f32 / 4., (tile / 4) as f32 / 4., 0.],
                    )
                })
                .collect();
        }
        if mesh == 74 {
            layer.blend = Blend::Alpha;
            // Mode 2 keeps the billboard basis in world space, so this rise stays vertical.
            let rise = 80. * f32::from(life) / f32::from(parent_life);
            layer.movement.push((u32::from(life), [0., rise, 0.]));
        }
        layer
    }

    fn wyvern_charge(&mut self) -> Result<()> {
        // Type 31/4 variant 0 (827BF144): the main flame and its halo
        // use the warm 827BEF18 ramp and the 827BF3C8 / 827BF3FC scales.
        let first = self.count;
        let mut flame = Layer::legacy(17, 50);
        flame.facing = Facing::CameraAlongZ;
        flame.inherit_joint_rotation = true;
        flame.scale = vec![
            (0, [0.4, 1., 0.5]),
            (45, [0.5, 1., 2.]),
            (50, [0.8, 1., 2.]),
        ];
        let mut halo = Layer::legacy(81, 50);
        halo.facing = Facing::Camera;
        halo.scale = vec![(0, [0.3, 0.3, 1.]), (50, [0.6, 0.6, 1.])];
        for mut layer in [flame, halo] {
            let sizes = layer.scale;
            layer.scale = (0..=50)
                .map(|age| {
                    let pulse = if age % 2 == 0 { 1. } else { 1.2 };
                    (age, sample(&sizes, age).map(|size| size * pulse))
                })
                .collect();
            layer.color = [0x00c08040, 0xffc08040, 0x802020a0]
                .into_iter()
                .zip([0, 35, 50])
                .map(|(color, age)| (age, argb_as_rgba(color)))
                .collect();
            layer.soft_particle = 0.01;
            self.layer(layer, None)?;
        }
        self.route(first);
        Ok(())
    }

    pub fn gunlance_blade(&mut self) -> Result<()> {
        // Type 31/4. Vita 827BF144 selects the two core layers by element.
        // 81FBE17C evaluates separate colour keys at 0, 15, 30, 40 and 50.
        let palettes = [
            [
                [0x00ff967c, 0x96ffb47c, 0x96ff965e, 0x96ff7c30, 0x00ff5e00],
                [0x00ff967c, 0x5effb47c, 0x5eff965e, 0x5eff7c30, 0x00ff5e00],
            ],
            [
                [0x0066aaff, 0x966699ff, 0x9699ccff, 0x9688aaff, 0x004488ff],
                [0x0066aaff, 0x5e6699ff, 0x5e99ccff, 0x5e88aaff, 0x004488ff],
            ],
            [
                [0x0096c8ff, 0x9696c8ff, 0x9696b4ff, 0x969696ff, 0x00965eff],
                [0x0096c8ff, 0x5e96c8ff, 0x5e96b4ff, 0x5e9696ff, 0x00965eff],
            ],
            [
                [0x00ff7c5e, 0x96ff305e, 0x96ff4030, 0x96ff0000, 0x00ff0000],
                [0x00c8ff00, 0x4896c8ff, 0x485ee6ff, 0x48005e96, 0x00005e5e],
            ],
            [
                [0x005ee6ff, 0x9696c8ff, 0x967cb4ff, 0x965e96ff, 0x00007cff],
                [0x005ee6ff, 0x5e96c8ff, 0x5e7cb4ff, 0x5e5e96ff, 0x00007cff],
            ],
            [
                [0x00ffb47c, 0x96ffc896, 0x96ffe6c8, 0x96ffc8b4, 0x00ffb47c],
                [0x00ffb47c, 0x5effc896, 0x5effe6c8, 0x5effc8b4, 0x00ffb47c],
            ],
        ];
        // The original table has separate delayed slots for every element.
        // Reuse the overlay's existing particle meshes for the secondary
        // effects, with spacing and size fitted to GU's gunlance.
        let accents: &[&[(u16, u16)]] = &[
            &[(94, 0), (94, 5), (54, 0), (54, 5), (54, 10)], // fire
            &[(94, 0), (94, 5), (93, 0), (93, 5), (93, 10)], // water
            &[(38, 0), (38, 5), (32, 0), (66, 0)],           // thunder
            &[(94, 0), (94, 5), (32, 0), (36, 0)],           // dragon
            &[(38, 0), (38, 5), (16, 0), (16, 3), (16, 6)],  // ice
            &[(94, 0), (94, 5), (38, 0), (38, 5), (65, 0), (65, 5)], // raw/status
        ];
        let flame_size = [
            (0, [0.4, 1., 0.5]),
            (45, [0.5, 1., 2.]),
            (50, [0.8, 1., 2.]),
        ];
        let glow_size = [(0, [0.3, 0.3, 1.]), (50, [0.6, 0.6, 1.])];
        for (index, ([core, halo], accessories)) in palettes.into_iter().zip(accents).enumerate() {
            let first = self.count;
            // Vita 81FBE3D4 / 81FBE5BC. Model 17 uses unit multipliers;
            // model 121 uses row factors (5, 1, 9) from 827BF144.
            let (mesh, width, length) = if index == 0 {
                (17, 1., 1.)
            } else {
                (121, 5., 9.)
            };
            let mut flame = Layer::legacy(mesh, 50);
            let mut glow = Layer::legacy(81, 50);
            for (layer, sizes, multipliers, colors) in [
                (&mut flame, flame_size.as_slice(), [width, 1., length], core),
                (&mut glow, glow_size.as_slice(), [1.; 3], halo),
            ] {
                // 81FBE17C alternates the scale multiplier between 1.0 and 1.2.
                layer.scale = (0..=50)
                    .map(|age| {
                        let pulse = if age % 2 == 0 { 1. } else { 1.2 };
                        let size = sample(sizes, age);
                        (
                            age,
                            core::array::from_fn(|axis| size[axis] * multipliers[axis] * pulse),
                        )
                    })
                    .collect();
                layer.color = [0, 15, 30, 40, 50]
                    .into_iter()
                    .zip(colors.map(argb_as_rgba))
                    .collect();
                layer.soft_particle = 0.01;
            }
            flame.inherit_joint_rotation = true;
            flame.facing = Facing::CameraAlongZ;
            glow.facing = Facing::Camera;
            self.layer(flame, None)?;
            self.layer(glow, None)?;
            self.route(first);

            let first = self.count;
            for (slot, &(mesh, delay)) in accessories.iter().enumerate() {
                let (life, size) = match mesh {
                    32 => (10, 0.45), // short branched sparks
                    93 => (22, 0.9),  // water rings
                    65 => (20, 1.1),  // small motes
                    _ => (18, 0.55),
                };
                let mut layer = Layer::legacy(mesh, life);
                layer.delay = delay;
                layer.soft_particle = 0.03;
                layer.facing = Facing::Camera;
                layer.blend = if mesh == 93 {
                    Blend::Alpha
                } else {
                    Blend::Additive
                };
                let side = if slot % 2 == 0 { -1. } else { 1. };
                // These particles retain the live attachment while their
                // local movement and scale curves advance.
                layer.position = [side * 12., 0., 0.];
                layer.rotation_range[2] = core::f32::consts::PI;
                layer.movement = vec![(0, [0.; 3]), (u32::from(life), [side * 28., 30., 0.])];
                layer.scale = vec![(0, [size; 3]), (u32::from(life), [size * 1.6; 3])];
                let [r, g, b, _] = argb_as_rgba(halo[2]);
                layer.color = vec![
                    (0, [r, g, b, 0]),
                    (2, [r, g, b, 72]),
                    (u32::from(life), [r, g, b, 0]),
                ];
                self.layer(layer, None)?;
            }
            self.route(first);
        }
        Ok(())
    }

    pub fn spirit_full(&mut self) -> Result<()> {
        // 81F8F096 draws meshes 84, 37 and 88 for type 0. Type 1
        // overlays four instances of 38, spaced by three FZ ticks.
        let first = self.count;
        for (mesh, life, peak, alpha) in [(84, 30, 1.4, 176), (37, 36, 2., 144), (88, 30, 1.2, 96)]
        {
            let mut flash = Layer::legacy(mesh, life);
            flash.facing = Facing::Camera;
            if mesh == 88 {
                flash.blend = Blend::Alpha;
            }
            flash.scale = vec![(0, [0.4; 3]), (4, [peak; 3]), (u32::from(life), [0.9; 3])];
            flash.color = vec![
                (0, [255, 210, 210, alpha]),
                (6, [255, 96, 96, alpha]),
                (u32::from(life), [255, 64, 64, 0]),
            ];
            self.layer(flash, None)?;
        }
        self.route(first);
        let first = self.count;
        for delay in [0, 3, 6, 9] {
            let mut streak = Layer::legacy(38, 22);
            streak.delay = delay;
            streak.facing = Facing::Camera;
            streak.rotation_range = [0., 0., core::f32::consts::PI];
            streak.scale = vec![(0, [0.5; 3]), (22, [1.5; 3])];
            streak.color = vec![(0, [255, 88, 88, 128]), (22, [255, 88, 88, 0])];
            self.layer(streak, None)?;
        }
        self.route(first);
        Ok(())
    }

    pub fn discharge_water(&mut self) -> Result<()> {
        // 811F6460 invokes common types 4 and 5 with scale 2.5.
        let first = self.count;
        let mut ring = Layer::legacy(93, 25);
        ring.rotation_range[1] = core::f32::consts::PI;
        ring.rotation
            .push((25, [0., 25. * 128. * core::f32::consts::TAU / 65536., 0.]));
        ring.scale = [(0, 1.14), (7, 2.), (25, 3.5)]
            .map(|(t, v)| (t, [2.5 * v, 2.5, 2.5 * v]))
            .to_vec();
        ring.color = vec![(0, [255; 4]), (13, [255; 4]), (25, [255, 255, 255, 25])];
        self.layer(ring, None)?;
        self.surface_spray(2.5, 0.)?;
        self.route(first);
        self.blade_strip(501)
    }

    // 8102AC68/8102AD08 draws object 151 (21140 / 140) on the left hand.
    // The clip lifetime is controlled by the weapon, including hit stop.
    pub fn switch_axe_cartridge(&mut self) -> Result<()> {
        let first = self.count;
        let mut model = Layer::legacy(151, 32767);
        model.blend = Blend::Alpha;
        model.scale = vec![(0, [1.3; 3])];
        model.rotation = vec![(0, [0., -core::f32::consts::FRAC_PI_6, 0.])];
        self.layer(model, None)?;
        self.route(first);
        Ok(())
    }

    pub fn round_force_ring(&mut self) -> Result<()> {
        let first = self.count;
        // Mesh 175 is the horizontal, radius-100 band in the SnS vacuum effect.
        // The world emitter scales it by the tier's reach / 100.
        let mut ring = Layer::legacy(175, 34);
        ring.frames_per_second = 60.;
        ring.scale = vec![(0, [0.10, 0.48, 0.10]), (30, [0.88, 0.48, 0.88])];
        ring.color = vec![(0, [255; 4]), (28, [255; 4]), (34, [255, 255, 255, 0])];
        self.layer(ring, None)?;
        self.route(first);
        Ok(())
    }

    pub fn blade_strip(&mut self, mesh: u16) -> Result<()> {
        let first = self.count;
        let mut trail = Layer::legacy(mesh, 2);
        trail.blend = Blend::Alpha;
        self.layer(trail, None)?;
        self.route(first);
        Ok(())
    }

    pub fn ground_impacts(&mut self) -> Result<()> {
        let white = [255; 4];
        let first = self.count;
        self.surface_spray(2., 0.)?;
        self.route(first);
        // The dry branch of 81F82A3C throws nine pieces of mesh 43. Use
        // samples from its velocity ranges and its per-tick gravity.
        let first = self.count;
        for i in 0..9 {
            let mut piece = Layer::legacy(43, 30);
            piece.blend = Blend::Alpha;
            let vx = (6. + 0.6 * ((3 * i + 2) % 10) as f32)
                * if matches!(i % 4, 1 | 2) { -1. } else { 1. };
            let vz = (6. + 0.6 * ((7 * i + 1) % 10) as f32)
                * if matches!(i % 4, 1 | 3) { -1. } else { 1. };
            let vy = 10. + 0.8 * ((7 * i) % 10) as f32;
            piece.movement = (0..=30)
                .map(|t| {
                    let n = t as f32;
                    (t, [vx * n, vy * n * (1. - (n - 1.) / 15.), vz * n])
                })
                .collect();
            let turn = core::f32::consts::TAU * 30. / 65536.;
            piece.rotation = vec![(0, [0.; 3]), (30, [512. * turn, 576. * turn, 768. * turn])];
            piece.rotation_range = [core::f32::consts::PI; 3];
            self.layer(piece, None)?;
        }
        self.route(first);
        // Type 10 starts three flashes along the strike, with rising clouds
        // and a second debris pass once each flash finishes.
        let first = self.count;
        for (index, (distance, delay)) in [(0., 0), (50., 1), (100., 2)].into_iter().enumerate() {
            let mut flash = Layer::legacy(0, 4);
            flash.position[2] = distance;
            flash.delay = delay;
            flash.facing = Facing::Camera;
            flash.rotation[0].1[2] = core::f32::consts::FRAC_PI_2;
            flash.scale = vec![(0, [0.1, 1.5, 1.]), (2, [5., 3., 1.]), (4, [3., 5., 1.])];
            flash.color = vec![(0, [255, 255, 255, 128]), (4, [255, 255, 255, 16])];
            self.layer(flash, None)?;
            let mut cloud = Layer::legacy([72, 74, 72][index], 30);
            cloud.blend = Blend::Alpha;
            cloud.delay = [2, 4, 6][index];
            cloud.position[2] = distance;
            cloud.facing = Facing::Camera;
            cloud.scale = vec![(0, [1.; 3]), (5, [6., 6., 1.]), (30, [10., 10., 1.])];
            cloud.color = vec![(0, white), (15, white), (30, [255, 255, 255, 0])];
            cloud.movement.push((30, [0., 15., 0.]));
            cloud.rotation_range[2] = core::f32::consts::PI;
            self.layer(cloud, None)?;
            let mut debris = Layer::legacy(141, 30);
            debris.blend = Blend::Alpha;
            debris.position[2] = distance;
            debris.delay = 5 + delay + [0, 1, 2][index];
            debris.rotation_range[2] = core::f32::consts::PI;
            debris.scale = vec![(0, [0.1; 3]), (5, [0.4; 3]), (30, [0.7; 3])];
            debris.movement = (0..=30)
                .map(|t| {
                    let n = t as f32;
                    (t, [0., 15. * n - 1.5 * n * (n - 1.), 0.])
                })
                .collect();
            self.layer(debris, None)?;
        }
        self.route(first);
        Ok(())
    }

    pub fn dual_blades(&mut self, params: &[u8]) -> Result<()> {
        // After 4021:1, keep the common routes in the order used by fx.rs.
        // 81F867C0 selects one of three sparks and draws 76 at the blade.
        for mesh in 32..=34 {
            let first = self.count;
            let mut spark = Layer::legacy(mesh, 4);
            spark.position = [0., 0., 50.];
            spark.facing = Facing::Camera;
            spark.scale = vec![
                (0, [0.5, 0.5, 1.]),
                (1, [0.5, 0.5, 1.]),
                (2, [1.; 3]),
                (4, [0.2, 0.2, 1.]),
            ];
            self.layer(spark, None)?;
            let mut rays = Layer::legacy(76, 12);
            rays.color.push((12, [255, 255, 255, 0]));
            self.layer(rays, None)?;
            self.route(first);
        }

        // Type 18 uses the mesh 66 curves selected by 81F8CCCA.
        // Each layer is anchored by the runtime to its alternating blade.
        let first = self.count;
        for size in [0.5, 0.55, 0.6, 0.65] {
            let mut flash = Layer::legacy(CHARGE_AURA_MESH, 15);
            flash.facing = Facing::Camera;
            flash.rotation_range[2] = core::f32::consts::PI;
            flash.scale = vec![
                (0, [1.2 * size, 1.2 * size, size]),
                (14, [1.5 * size, 1.5 * size, size]),
            ];
            flash.color = [
                (0, 0x80ff3333),
                (4, 0xffff8080),
                (7, 0xffff3333),
                (14, 0x00ff8080),
            ]
            .map(|(tick, argb)| (tick, argb_as_rgba(argb)))
            .to_vec();
            self.layer(flash, None)?;
        }
        self.route(first);

        // 81F89FAC type 1: the timed white trail at the sharpening slash.
        let first = self.count;
        let slash = Layer::legacy(501, 8);
        self.layer(slash, None)?;
        self.route(first);

        self.dual_blade_glows(params, false)?;
        let colors = [
            [255, 51, 51, 255],
            [255, 100, 20, 255],
            argb_as_rgba(word(params, 176)),
        ];
        for hand in [502, 503] {
            for color in colors {
                let first = self.count;
                // FZ 81F8B4F8 type 3 selects 81F81F7E(2): src-alpha, one.
                let mut trail = Layer::legacy(hand, 6);
                trail.color = vec![(0, color)];
                self.layer(trail, None)?;
                self.route(first);
            }
        }
        Ok(())
    }

    pub fn dual_blade_glows(&mut self, params: &[u8], left: bool) -> Result<()> {
        use core::f32::consts::{FRAC_PI_2, PI};
        let colors = [
            [255, 51, 51, 51],
            [255, 100, 20, 51],
            argb_as_rgba(word(params, 172)),
        ];
        for color in colors {
            let first = self.count;
            let mut glow = Layer::legacy(59, 8);
            // 81F871F8 turns the mesh 90 degrees about each blade's local X.
            // For node 18 it first adds a half turn about the blade's local Z.
            glow.rotation = vec![(0, [FRAC_PI_2, 0., if left { PI } else { 0. }])];
            glow.rotation_order = EulerOrder::LocalXyz;
            glow.inherit_joint_rotation = true;
            // Both hands use the same additive blend as the strips (81F87696).
            glow.color = vec![(0, color), (6, color), (8, [0; 4])];
            self.layer(glow, None)?;
            self.route(first);
        }
        Ok(())
    }

    pub fn dual_blade_swing(&mut self) -> Result<()> {
        // 817BCEE4 sends types 1/2 to 81F89FAC for up to 27 logic ticks.
        for hand in [504, 505] {
            let first = self.count;
            self.layer(Layer::legacy(hand, 27), None)?;
            self.route(first);
        }
        Ok(())
    }

    pub fn finish(mut self) -> (Vec<Asset>, Vec<u8>) {
        let mut pel = b"PEL\0".to_vec();
        for n in [15u32, 0, u32::from(self.count)] {
            pel.extend(n.to_le_bytes());
        }
        pel.extend(self.rows);
        pel.extend(0u32.to_le_bytes());
        self.assets.push(Asset {
            name: format!(r"effect\{}\particles", self.namespace),
            kind: PEL,
            data: pel,
        });
        (self.assets, self.routes)
    }
}
