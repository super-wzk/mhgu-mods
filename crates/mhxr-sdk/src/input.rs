//! Explore input timing adapted from knivesphere's Accel Axe.
use mhgu_sdk::weapon::style::Input;

pub const STICK_DEADZONE: i16 = 48;

#[derive(Clone, Copy, PartialEq, Eq)]
enum FlickPhase {
    Neutral,
    FirstPush,
    Release,
    SecondPush,
    CorrectDirection,
}

#[derive(Clone, Copy)]
struct FlickCandidate {
    phase: FlickPhase,
    direction: u16,
    strength: i16,
    remaining: f32,
}

const EMPTY_CAND: FlickCandidate = FlickCandidate {
    phase: FlickPhase::Neutral,
    direction: 0,
    strength: 0,
    remaining: 0.0,
};

#[derive(Clone, Copy)]
pub struct StickFlick {
    cands: [FlickCandidate; 3],
}

impl StickFlick {
    pub const EMPTY: Self = Self {
        cands: [EMPTY_CAND; 3],
    };

    fn reset(&mut self) {
        self.cands = [EMPTY_CAND; 3];
    }

    pub fn update(&mut self, input: &Input, raw_elapsed: f32) -> bool {
        let mut first_push_available = true;
        for c in &mut self.cands {
            if c.update(input, raw_elapsed, &mut first_push_available) {
                self.reset();
                return true;
            }
        }
        false
    }
}

impl FlickCandidate {
    fn update(&mut self, input: &Input, elapsed: f32, first_push_available: &mut bool) -> bool {
        use FlickPhase::*;
        // 0.50 seconds = 30.0 frames @ 60Hz!
        const WINDOW: f32 = 30.0;
        const CORRECTION: f32 = 10.0;
        const PUSH: i16 = 76;

        let strength = input.stick_strength;
        let angle = input.stick_angle;
        let neutral = strength < STICK_DEADZONE;

        if self.phase == Neutral && neutral {
            self.phase = FirstPush;
        }
        if self.phase == FirstPush && strength >= PUSH {
            if !*first_push_available {
                self.phase = Neutral;
                return false;
            }
            *first_push_available = false;
            self.phase = Release;
            self.direction = angle;
            self.strength = strength;
            self.remaining = WINDOW;
        }

        let delta = angle.wrapping_sub(self.direction);
        let reversed = (0x6800..=0x9800).contains(&delta);
        let near = delta <= 0x3000 || delta >= 0xd000;
        let same_dir = delta <= 0x2400 || delta >= 0xdc00; // ±50° same-direction tolerance

        if self.phase == Release {
            if !neutral && !reversed {
                if strength > self.strength {
                    self.strength = strength;
                    self.direction = angle;
                }
                if near {
                    self.wait(elapsed, Neutral);
                } else {
                    self.phase = Neutral;
                }
                return false;
            }
            self.phase = SecondPush;
            self.remaining = WINDOW;
        }
        if self.phase == SecondPush {
            if strength < PUSH || reversed {
                self.wait(elapsed, if neutral { FirstPush } else { Neutral });
                return false;
            }
            self.phase = CorrectDirection;
            self.remaining = CORRECTION;
        }
        if self.phase == CorrectDirection {
            if neutral {
                self.phase = FirstPush;
            } else if strength < PUSH {
                self.wait(elapsed, Neutral);
            } else if same_dir {
                return true;
            } else if near {
                self.wait(elapsed, Neutral);
            } else {
                self.phase = Neutral;
            }
        }
        false
    }

    fn wait(&mut self, elapsed: f32, expired: FlickPhase) {
        if self.remaining > 0.0 {
            self.remaining = (self.remaining - elapsed).max(0.0);
        } else if elapsed > 0.0 {
            self.phase = expired;
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn sample(strength: i16, angle: u16) -> Input {
        Input {
            stick_angle: angle,
            stick_strength: strength,
            common: [0; 4],
            weapon: [0; 4],
            auxiliary_pressed: 0,
        }
    }

    #[test]
    fn double_push_requires_release_and_same_direction() {
        for delta in [1., 2.] {
            let mut flick = StickFlick::EMPTY;
            assert!(!flick.update(&sample(0, 0), delta));
            assert!(!flick.update(&sample(90, 0), delta));
            assert!(!flick.update(&sample(90, 0), delta));
            assert!(!flick.update(&sample(0, 0), delta));
            assert!(!flick.update(&sample(75, 0), delta));
            assert!(flick.update(&sample(76, 0), delta));
            assert!(!flick.update(&sample(90, 0), delta));
            assert!(!flick.update(&sample(0, 0), delta));
            assert!(!flick.update(&sample(90, 0), delta));
            assert!(!flick.update(&sample(0, 0), delta));
            assert!(!flick.update(&sample(90, 0x4000), delta));
        }
    }
}
