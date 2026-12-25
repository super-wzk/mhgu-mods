//! Supplement the wrist-bound HTS during a live blade contact. A single
//! expansion and hit serial cover both the current edge and the intervening arc.
use mhgu_sdk::{character::Character, combat::collision::Contact};

pub const COUNT: usize = 9;
type Point = [f32; 3];
type Segment = [Point; 2];

pub struct Blade {
    pub joint: u16,
    pub rails: [Segment; 3],
    pub spine: [usize; 2],
    pub radius: f32,
}

#[derive(Clone, Copy)]
struct Sample {
    frame: f32,
    area: u8,
    origin: Point,
    wrist: Point,
    axes: [Point; 3],
}

pub struct Sweep {
    blade: &'static Blade,
    address: u32,
    serial: u16,
    previous: Option<Sample>,
}

fn sub(a: Point, b: Point) -> Point {
    core::array::from_fn(|i| a[i] - b[i])
}

fn dot(a: Point, b: Point) -> f32 {
    a[0] * b[0] + a[1] * b[1] + a[2] * b[2]
}

fn cross(a: Point, b: Point) -> Point {
    [
        a[1] * b[2] - a[2] * b[1],
        a[2] * b[0] - a[0] * b[2],
        a[0] * b[1] - a[1] * b[0],
    ]
}

impl Sweep {
    pub fn new(blade: &'static Blade, address: u32, serial: u16) -> Self {
        Self {
            blade,
            address,
            serial,
            previous: None,
        }
    }

    /// Called only from GU's 1696FC hook. Zero keeps the native HTS path.
    pub unsafe fn expand(&mut self, actor: Character<'_>, hit: Contact<'_>) -> u32 {
        if hit.as_raw() != self.address || hit.hit_serial() != self.serial || !hit.enabled() {
            return 0;
        }
        let Some(m) = actor.joint_transform(self.blade.joint) else {
            self.previous = None;
            return 0;
        };
        let rails = self.blade.rails.map(|rail| {
            rail.map(|[x, y, z]| {
                core::array::from_fn(|i| x * m[i] + y * m[i + 4] + z * m[i + 8] + m[i + 12])
            })
        });
        let now = Sample {
            frame: actor.motion_sample(),
            area: actor.area(),
            origin: actor.position(),
            wrist: [m[12], m[13], m[14]],
            axes: [0, 4, 8].map(|i| [m[i], m[i + 1], m[i + 2]]),
        };
        let Some(previous) = self.previous.replace(now) else {
            return 0;
        };
        let movement = sub(now.origin, previous.origin);
        let dt = now.frame - previous.frame;
        // Never bridge a pause, a seek, a zone change or a network correction.
        if !(dt > 0. && dt <= 3.)
            || previous.area != now.area
            || dot(movement, movement) > 100. * 100.
        {
            return 0;
        }
        // Recover the relative wrist rotation from its three basis vectors.
        // Interpolating just the tip direction would lift an offset, curved
        // blade out of the plane of a horizontal swing.
        let mut axis = [0.; 3];
        let mut trace = 0.;
        for (a, b) in previous.axes.into_iter().zip(now.axes) {
            let scale = libm::sqrtf(dot(a, a) * dot(b, b));
            if !scale.is_finite() || scale < 1e-5 {
                return 0;
            }
            let normal = cross(a, b);
            axis = core::array::from_fn(|j| axis[j] + normal[j] / scale);
            trace += dot(a, b) / scale;
        }
        let cosine = 0.5 * (trace - 1.);
        if !cosine.is_finite() || cosine < -0.95 {
            return 0;
        }
        let length = libm::sqrtf(dot(axis, axis));
        let angle = libm::atan2f(length, 2. * cosine);
        let axis = axis.map(|v| v / length.max(1e-6));
        let [base, tip] = self.blade.spine;
        let spine = [rails[base][0], rails[tip][1]].map(|p| sub(p, now.wrist));
        let mut shapes = [[[0.; 3]; 2]; COUNT];
        shapes[..3].copy_from_slice(&rails);
        for (i, segment) in shapes[3..].iter_mut().enumerate() {
            // Rotate both endpoints back from the current pose around the
            // same axis while the wrist translates, including straight thrusts.
            let t = (i + 1) as f32 / (COUNT - 2) as f32;
            let (sin, cos) = libm::sincosf(-angle * t);
            *segment = spine.map(|v| {
                let tangent = cross(axis, v);
                let along = dot(axis, v) * (1. - cos);
                core::array::from_fn(|j| {
                    let pivot = now.wrist[j] + (previous.wrist[j] - now.wrist[j]) * t;
                    pivot + cos * v[j] + sin * tangent[j] + along * axis[j]
                })
            });
        }
        unsafe { hit.submit_world_capsules(&shapes, self.blade.radius) }
    }
}
