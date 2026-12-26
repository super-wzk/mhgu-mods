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
pub enum Near {
    Direct(Point),
    /// A wide stance leaves a gap between the hands as well as under them.
    Wide(Point),
    /// A single blade lands to one side of the hunter's forward line.
    Offset(Point),
}

impl Near {
    fn fill(
        self,
        actor: Character<'_>,
        spine: Segment,
        radius: f32,
        rows: &mut [Segment],
    ) -> usize {
        let [root, tip] = spine;
        let (Self::Direct(offset) | Self::Wide(offset) | Self::Offset(offset)) = self;
        let (near, _) = actor.model_world_offset(offset);
        let gap = sub(root, near);
        let forward = sub(near, actor.position());
        let along = gap[0] * forward[0] + gap[2] * forward[2];
        let distance_sq = dot(gap, gap);
        if !distance_sq.is_finite() || along < 0. {
            return 0;
        }
        if matches!(self, Self::Direct(_)) {
            if distance_sq <= 110. * 110. {
                rows[0] = [near, root];
                return 1;
            }
            return 0;
        }
        // Only bridge a lowered blade. Never connect to a raised sword or
        // a stale wrist after a position correction.
        let reach = 6. * radius;
        if gap[1].abs() > 2. * radius || distance_sq > reach * reach {
            return 0;
        }
        // Project the blade onto the forward line, retaining part of its lateral offset.
        let length_sq = forward[0] * forward[0] + forward[2] * forward[2];
        if length_sq <= 0. {
            return 0;
        }
        let project = |p: Point| {
            let v = sub(p, near);
            let t = (v[0] * forward[0] + v[2] * forward[2]) / length_sq;
            [near[0] + t * forward[0], near[1], near[2] + t * forward[2]]
        };
        let inner = project(root);
        let inset = sub(root, inner);
        if matches!(self, Self::Offset(_)) {
            // Lion's Claw lands off-center. Follow the grip on that side,
            // and cover the inside of the proximal half only once it lands.
            let mid = core::array::from_fn(|i| (root[i] + tip[i]) * 0.5);
            let span = sub(tip, root);
            let target = if (mid[1] - near[1]).abs() <= radius
                && span[0] * forward[0] + span[2] * forward[2] > 0.
            {
                mid
            } else {
                root
            };
            let center = project(target);
            rows[0] = [
                near,
                core::array::from_fn(|i| center[i] + (target[i] - center[i]) / 3.),
            ];
            rows[1] = [core::array::from_fn(|i| near[i] + inset[i] * 0.5), root];
            return 2;
        }
        let end = core::array::from_fn(|i| inner[i] + inset[i] * 0.25);
        rows[0] = [near, end];
        // Keep the two caps overlapping even when the hands spread apart.
        let remaining = sub(root, end);
        if dot(remaining, remaining) > 4. * radius * radius {
            rows[1] = [end, root];
            return 2;
        }
        1
    }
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
    near: Option<Near>,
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
    pub fn new(blade: &'static Blade, address: u32, serial: u16, near: Option<Near>) -> Self {
        Self {
            blade,
            address,
            serial,
            near,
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
        let [base, tip] = self.blade.spine;
        let root = rails[base][0];
        let spine = [root, rails[tip][1]];
        let mut shapes = [spine; COUNT];
        shapes[..3].copy_from_slice(&rails);
        let first = 3 + self.near.map_or(0, |near| {
            near.fill(actor, spine, self.blade.radius, &mut shapes[3..])
        });
        // With both near rows in use, retain a cross-section of the broad
        // or curved tip between the three remaining longitudinal sweeps.
        let edge = (first == 5).then_some([rails[0][1], rails[2][1]]);
        let swept = self.previous.replace(now).is_some_and(|previous| {
            Self::interpolate(previous, now, spine, edge, &mut shapes[first..])
        });
        // With no valid history a close cut still needs its current near
        // segment. Other contacts use GU's bone-bound fallback as usual.
        if !swept && first == 3 {
            return 0;
        }
        unsafe { hit.submit_world_capsules(&shapes, self.blade.radius) }
    }

    fn interpolate(
        previous: Sample,
        now: Sample,
        spine: Segment,
        edge: Option<Segment>,
        shapes: &mut [Segment],
    ) -> bool {
        let movement = sub(now.origin, previous.origin);
        let dt = now.frame - previous.frame;
        // Never bridge a pause, a seek, a zone change or a network correction.
        if !(dt > 0. && dt <= 3.)
            || previous.area != now.area
            || dot(movement, movement) > 100. * 100.
        {
            return false;
        }
        // Recover the relative wrist rotation from its three basis vectors.
        // Interpolating just the tip direction would lift an offset, curved
        // blade out of the plane of a horizontal swing.
        let mut axis = [0.; 3];
        let mut trace = 0.;
        for (a, b) in previous.axes.into_iter().zip(now.axes) {
            let scale = libm::sqrtf(dot(a, a) * dot(b, b));
            if !scale.is_finite() || scale < 1e-5 {
                return false;
            }
            let normal = cross(a, b);
            axis = core::array::from_fn(|j| axis[j] + normal[j] / scale);
            trace += dot(a, b) / scale;
        }
        let cosine = 0.5 * (trace - 1.);
        if !cosine.is_finite() || cosine < -0.95 {
            return false;
        }
        let length = libm::sqrtf(dot(axis, axis));
        let angle = libm::atan2f(length, 2. * cosine);
        let axis = axis.map(|v| v / length.max(1e-6));
        // Rotate both endpoints back from the current pose while the wrist translates.
        let sample = |span: Segment, t: f32| {
            let (sin, cos) = libm::sincosf(-angle * t);
            span.map(|p| {
                let v = sub(p, now.wrist);
                let tangent = cross(axis, v);
                let along = dot(axis, v) * (1. - cos);
                core::array::from_fn(|j| {
                    let pivot = now.wrist[j] + (previous.wrist[j] - now.wrist[j]) * t;
                    pivot + cos * v[j] + sin * tangent[j] + along * axis[j]
                })
            })
        };
        let shapes = if let Some(edge) = edge {
            let (cross_section, rest) = shapes.split_first_mut().unwrap();
            *cross_section = sample(edge, 0.5);
            rest
        } else {
            shapes
        };
        let intervals = (shapes.len() + 1) as f32;
        for (i, segment) in shapes.iter_mut().enumerate() {
            *segment = sample(spine, (i + 1) as f32 / intervals);
        }
        true
    }
}
