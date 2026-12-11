use mhgu_sdk::monster::context::MotionSegment;

pub(super) const fn clip(number: u16) -> MotionSegment<'static> {
    MotionSegment {
        clip: number,
        markers: crate::combat::markers(number),
        transition: MotionSegment::ON_END,
    }
}

macro_rules! clips {
    ($($number:expr),+ $(,)?) => { const { &[ $(clip($number)),+ ] } }
}

pub const WAIT: &[MotionSegment<'static>] = clips![1];
pub const DEATH: &[MotionSegment<'static>] = clips![68];
pub const REAR_UP: &[MotionSegment<'static>] = &[MotionSegment {
    markers: &[0, 40, 56, 112, 194],
    ..clip(54)
}];
pub const FLINCH: &[MotionSegment<'static>] = clips![61];
pub const LEFT_DOWN: &[MotionSegment<'static>] = clips![69, 70, 71];
pub const RIGHT_DOWN: &[MotionSegment<'static>] = clips![74, 75, 72];

// Species 95 uses the old action handlers at 826EE6CC. Trace the primary
// motion table (826F4740) with the Supremacy predicate enabled.
pub fn sequence(group: u8, slot: u8) -> &'static [MotionSegment<'static>] {
    match (group, slot) {
        (0, 1) => WAIT,
        (0, 5) => clips![55],
        (3, 1) => clips![16, 105, 22],
        (3, 2) => clips![16, 110, 22],
        (3, 3) => clips![16, 112, 22],
        (3, 6) => clips![16, 114],
        (3, 9) => clips![16, 115],
        (3, 12) => clips![116],
        (3, 15) => {
            const {
                &[
                    MotionSegment {
                        transition: 40,
                        ..clip(17)
                    },
                    clip(121),
                    clip(51),
                ]
            }
        }
        (3, 17 | 40) => clips![119, 120],
        (3, 19) => {
            const {
                &[
                    MotionSegment {
                        transition: 140,
                        ..clip(124)
                    },
                    clip(51),
                ]
            }
        }
        (3, 20) => {
            const {
                &[
                    MotionSegment {
                        transition: 90,
                        ..clip(118)
                    },
                    clip(118),
                ]
            }
        }
        (3, 26) => clips![122],
        (3, 27) => clips![123],
        (3, 28) => clips![128],
        (3, 29) => clips![129],
        (3, 30) => clips![130],
        (3, 31) => clips![136],
        (3, 32) => clips![137],
        (3, 33) => clips![138],
        (3, 34) => {
            const {
                &[
                    clip(16),
                    MotionSegment {
                        transition: 48,
                        ..clip(155)
                    },
                    clip(156),
                    clip(157),
                    clip(22),
                ]
            }
        }
        (3, 35) => clips![158],
        (3, 36) => clips![16, 142, 143, 144, 22],
        (3, 37) => clips![16, 140, 140, 140, 22],
        (3, 38) => clips![16, 141, 145, 22],
        (3, 39) => clips![163, 163, 163, 51],
        (3, 60) => clips![165],
        (3, 61) => clips![166],
        (3, 62) => clips![167, 51],
        (3, 63) => clips![168],
        (3, 64) => clips![165],
        (3, 67) => clips![16, 141, 145],
        _ => &[],
    }
}
