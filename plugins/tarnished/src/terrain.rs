//! Terrain queries for the two gravity weapons. Heights are GU world units.
use mhgu_sdk::{character::Character, combat::collision::hurt::HurtScene, geometry::Angle};

/// Cast each wall probe above both local floor samples. A horizontal ray
/// would collide with uphill ground, a single long chord with a crest.
pub fn trace(
    scene: &HurtScene<'_>,
    from: [f32; 3],
    [x, z]: [f32; 2],
    spans: u32,
    max_ledge: f32,
) -> Option<[f32; 3]> {
    const CLEARANCE: f32 = 32.;
    let mut prev = from;
    for i in 1..=spans {
        let t = i as f32 / spans as f32;
        let nx = from[0] + (x - from[0]) * t;
        let nz = from[2] + (z - from[2]) * t;
        let floor = scene.surface_height([nx, prev[1], nz])?;
        if !floor.is_finite() || (floor - prev[1]).abs() > max_ledge {
            return None;
        }
        let start = [prev[0], prev[1] + CLEARANCE, prev[2]];
        let end = [nx, floor + CLEARANCE, nz];
        if scene.terrain(start, end).is_some() {
            return None;
        }
        prev = [nx, floor, nz];
    }
    Some(prev)
}

/// Return this tick's endpoint only if the full path to the caster is clear.
/// Never let a monster on another ledge start moving through a distant wall.
pub fn pull(
    scene: &HurtScene<'_>,
    from: [f32; 3],
    caster: [f32; 3],
    distance: f32,
    travel: f32,
) -> Option<[f32; 3]> {
    let spans = |length| libm::ceilf(length / 20.) as u32;
    let t = travel / distance;
    let x = from[0] + (caster[0] - from[0]) * t;
    let z = from[2] + (caster[2] - from[2]) * t;
    let next = trace(scene, from, [x, z], spans(travel), 24.)?;
    let end = trace(
        scene,
        next,
        [caster[0], caster[2]],
        spans(distance - travel),
        24.,
    )?;
    ((end[1] - caster[1]).abs() <= 24.).then_some(next)
}

/// Fit the ring to the local floor. Ignore a missing side or a drop-off,
/// and reject an isolated step instead of tilting the entire ring over it.
pub fn ring_angles(actor: Character<'_>, [x, y, z]: [f32; 3], yaw: u16) -> Option<[u16; 3]> {
    const ARM: f32 = 64.;
    let slope = |dx: f32, dz: f32| {
        let rise = |sign: f32| {
            let h = actor.floor_at([x + sign * dx, y, z + sign * dz])? - y;
            (h.abs() <= ARM).then_some(sign * h / ARM)
        };
        match (rise(1.), rise(-1.)) {
            (Some(a), Some(b)) if (a - b).abs() <= 0.25 => (a + b) * 0.5,
            (Some(a), None) | (None, Some(a)) => a,
            _ => 0.,
        }
    };
    let dx = slope(ARM, 0.);
    let dz = slope(0., ARM);
    if dx == 0. && dz == 0. {
        return None;
    }
    // Express the gradient in the hunter's yaw frame. Ry * Rx * Rz maps
    // local +Y to the normalized floor normal (-dx, 1, -dz).
    let (sin, cos) = Angle::from_units(yaw).sin_cos();
    let right = dx * cos - dz * sin;
    let forward = dx * sin + dz * cos;
    let pitch = -libm::atanf(forward);
    let roll = libm::atan2f(right, libm::sqrtf(1. + forward * forward));
    Some([
        Angle::from_radians(pitch).units(),
        yaw,
        Angle::from_radians(roll).units(),
    ])
}
