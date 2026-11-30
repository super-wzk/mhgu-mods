use crate::program::{self, param};
use mhgu_sdk::{
    sync::Shared,
    weapon::style::{
        action::melee::PartContact,
        hud::{GaugePlate, METER_SPRITES, Meter, MeterSprite, MeterTrack, Signal},
    },
};

const UNIT: u16 = param(1420);
const SEGMENTS: u16 = param(1422);
const CAP: u16 = UNIT * SEGMENTS;
pub static ART: GaugePlate =
    GaugePlate::new(0x465a5446, cr"GUI\frontier_tf\gauge", [0.; 4]).with_cells(5, [96, 32]);
#[derive(Default)]
struct Gauges {
    actor: u32,
    form: u8,
    combo: u16,
    ex: u16,
    decay: f32,
    decay_max: f32,
    evade_bonus: f32,
    landed_hit: bool,
    resonance: f32,
    resonance_peak: f32,
    ex_enabled: bool,
    evaded: [Option<u16>; 32],
    next_evade: usize,
}
const EMPTY: Gauges = Gauges {
    actor: 0,
    form: program::INITIAL_FORM,
    combo: 0,
    ex: 0,
    decay: 0.,
    decay_max: 0.,
    evade_bonus: 0.,
    landed_hit: false,
    resonance: 0.,
    resonance_peak: 0.,
    ex_enabled: true,
    evaded: [None; 32],
    next_evade: 0,
};
static LOCAL: Shared<Gauges> = Shared::new(EMPTY);

impl Gauges {
    fn tier(&self) -> u16 {
        self.combo / UNIT
    }
    fn build(&mut self, base: u32, evade: bool) {
        let level = u32::from(self.tier());
        let levels = u32::from(SEGMENTS);
        let timer =
            (level * u32::from(param(1514)) + (levels - level) * u32::from(param(1512))) / levels;
        self.decay = (timer * 2) as f32;
        self.decay_max = self.decay;
        self.combo = self
            .combo
            .saturating_add(
                (base * u32::from(param(if evade { 1506 } else { 1504 })) / 1000) as u16,
            )
            .min(CAP);
        if !self.ex_enabled && self.resonance == 0. {
            return;
        }
        self.ex = self
            .ex
            .saturating_add((base * u32::from(program::gain(self.tier(), evade)) / 1000) as u16)
            .min(CAP);
    }
}

pub fn reset(actor: u32) {
    LOCAL.with(|g| *g = Gauges { actor, ..EMPTY });
}
pub fn form(form: u8) {
    LOCAL.with(|g| g.form = form);
}
// 81ECA402 gives form changes and dodges a quarter-speed clock. While
// airborne, the launch clips have a further quarter rate and attacks a half rate.
pub fn tick(elapsed: f32, id: Option<u8>, clip: u16, airborne: bool, roll: bool) {
    LOCAL.with(|g| {
        // 81ED20A8, 81ED2022 and 81ED1F1C disable EX gain throughout the fist dance.
        g.ex_enabled = !matches!(id, Some(57 | 58 | 118..=126 | 137 | 138));
        if g.evade_bonus > 0. {
            g.evade_bonus = if unsafe { mhgu_sdk::weapon::style::action::weapon_drawn(g.actor) } {
                (g.evade_bonus - elapsed).max(0.)
            } else {
                0.
            };
        }
        let active = elapsed.min(g.resonance);
        g.resonance -= active;
        let slow = roll
            || matches!(
                id,
                Some(6 | 7 | 35 | 39 | 46 | 59 | 63 | 67 | 75..=81 | 84 | 85 | 100..=113 | 136)
            );
        let air_rate = if !airborne {
            1.
        } else if matches!(
            (id, clip),
            (Some(11 | 23), 1022)
                | (Some(12), 1023)
                | (Some(40 | 114), 1024)
                | (Some(41 | 115), 1025)
                | (Some(42 | 116), 1026)
                | (Some(43 | 117), 1027)
        ) {
            0.25
        } else {
            0.5
        };
        g.decay -= (elapsed - active) * air_rate * if slow { 0.25 } else { 1. };
        if g.decay <= 0. {
            g.decay = 0.;
            g.combo = 0;
        }
    });
}

pub extern "C" fn evade_contact(scene: &mhgu_sdk::combat::collision::attack::AttackScene<'_>) {
    let actor = scene.owner();
    if unsafe { ((actor + 11072) as *const f32).read() } <= 0. {
        return;
    }
    LOCAL.with(|g| {
        if g.actor != actor {
            return;
        }
        let (group, slot) = unsafe { mhgu_sdk::weapon::style::action::current(actor) };
        // mhfdat +2240, weapon 11, row flag +14 bit 0 (81ED083E).
        let buff = matches!(
            mhgu_sdk::weapon::style::action::custom_id(group, slot),
            Some(6 | 7 | 77 | 80 | 84 | 85 | 100..=111 | 136 | 149..=152)
        );
        scene.visit_body_hits(|serial, power| {
            if power == 0 || g.evaded.contains(&Some(serial)) {
                return;
            }
            g.evaded[g.next_evade] = Some(serial);
            g.next_evade = (g.next_evade + 1) % g.evaded.len();
            g.build(u32::from(power) * 15 / 2, true);
            if buff {
                g.evade_bonus = 2. * f32::from(param(1446));
            }
        });
    });
}
pub fn sample() -> mhgu_sdk::weapon::style::remote::PositionSample {
    LOCAL.with(|g| mhgu_sdk::weapon::style::remote::PositionSample {
        action: g.tier() as u8,
        weapon: g.form | u8::from(g.evade_bonus > 0.),
    })
}
pub fn has_ex() -> bool {
    LOCAL.with(|g| g.ex != 0)
}
pub fn ready() -> bool {
    LOCAL.with(|g| g.ex >= UNIT)
}
pub fn spend(amount: u16) {
    LOCAL.with(|g| {
        if g.resonance <= 0. {
            g.ex = g.ex.saturating_sub(amount)
        }
    });
}
pub fn resonate(parts: u8) {
    let ticks = param(1546 + 2 * usize::from((parts - 1).min(2)));
    LOCAL.with(|g| {
        if g.resonance <= 0. {
            g.resonance_peak = 0.;
        }
        g.resonance = (g.resonance + 2. * f32::from(ticks)).min(2. * f32::from(u16::MAX));
        g.resonance_peak = g.resonance_peak.max(g.resonance);
        g.combo = CAP;
        g.ex = CAP;
        g.decay = 2. * f32::from(param(1514));
        g.decay_max = g.decay;
    });
}
pub fn take_hit() -> bool {
    LOCAL.with(|g| core::mem::take(&mut g.landed_hit))
}
pub extern "C" fn impact(actor: u32, hit: &PartContact) {
    if hit.owned || hit.local && crate::dragon::detonator(hit.tag) {
        crate::dragon::contact(actor, hit);
    }
    if !hit.local || crate::dragon::detonator(hit.tag) {
        return;
    }
    LOCAL.with(|g| {
        if g.actor != actor {
            return;
        }
        // 81DE1636 records the issuing move. A surviving hit from the
        // previous move must not bounce a kick that has just started.
        let (group, slot) = unsafe { mhgu_sdk::weapon::style::action::current(actor) };
        let action = mhgu_sdk::weapon::style::action::custom_id(group, slot);
        if matches!(
            (action, hit.tag as u8),
            (Some(52), 61)
                | (Some(53), 62 | 63)
                | (Some(54), 64 | 65)
                | (Some(56), 68)
                | (Some(149..=152), 115 | 116)
        ) {
            g.landed_hit |= crate::dragon::can_rebound(hit.monster.kind);
        }
        // FZ 816B2C26 normalizes the struck part against the monster's impact
        // hitzones. GU keeps its active rows in eight native slots (BAB60).
        let selected = u32::from(hit.zones[usize::from(hit.zone)][1]);
        let (sum, count) = hit
            .zones
            .iter()
            .map(|z| u32::from(z[1]))
            .filter(|&z| z != 0)
            .fold((0, 0), |(sum, count), z| (sum + z, count + 1));
        if sum == 0 || selected == 0 {
            return;
        }
        let relative = selected * count * 100 / sum;
        let base = (relative * 2).div_ceil(5);
        let gain = if g.form == 0 {
            base * u32::from(param(1540)) / 1000
        } else {
            base
        };
        g.build(gain, false);
    });
}

// 81ED4194 uses 28-pixel EX cells and 24-pixel combo and resonance cells.
// The static frame is split across two cells in the 32-pixel-high GU atlas.
fn artwork(g: &Gauges) -> [MeterSprite; METER_SPRITES] {
    let sprite = |frame, x: f32, y: f32| MeterSprite {
        atlas: Some(&ART),
        frame,
        centered: false,
        offset: [114. + x * (2. / 3.), 2. + y * (2. / 3.)],
        scale: [1.; 2],
    };
    let mut sprites = [MeterSprite::default(); METER_SPRITES];
    let timer = (16. * g.decay / g.decay_max.max(1.)).clamp(0., 16.) as u16;
    sprites[0] = sprite(timer + if g.form == 2 { 17 } else { 0 }, 0., 0.);
    sprites[1] = sprite(34, 144., 0.);
    let resonance = (f32::from(CAP) * g.resonance / g.resonance_peak.max(1.)) as u16;
    for (slot, value, stride, full, partial, x, y) in [
        (2, g.combo, 24, 34, 39, 112., 33.),
        (4, g.ex, 28, 63, 68, 116., 5.),
        (6, resonance, 24, 96, 101, 110., 32.),
    ] {
        let cells = value / UNIT;
        if cells > 0 {
            sprites[slot] = sprite(full + cells, x, y);
        }
        let width = (value % UNIT) * stride / UNIT;
        if width > 0 {
            sprites[slot + 1] = sprite(partial + width, x + f32::from(cells * stride), y);
        }
    }
    sprites
}

pub extern "C" fn meter(_: u32) -> Meter {
    LOCAL.with(|g| Meter {
        charge: g.ex,
        units_per_segment: UNIT,
        segments: SEGMENTS as u8,
        signal: Signal::None,
        tracks: [
            MeterTrack {
                percent: (u32::from(g.combo) * 100 / u32::from(CAP)) as u8,
                color: 0xffeeb84d,
            },
            MeterTrack {
                percent: (g.resonance / g.resonance_peak.max(1.) * 100.).clamp(0., 100.) as u8,
                color: if g.resonance > 0. { 0xff35dacc } else { 0 },
            },
        ],
        overlay: Default::default(),
        panel: Default::default(),
        sprites: artwork(g),
    })
}
