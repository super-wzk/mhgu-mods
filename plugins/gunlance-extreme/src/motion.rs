use crate::native;
use mhfz_sdk::motion::{MotionBanks, sprint_sheathe};
use mhgu_sdk::weapon::style::{
    PASS, action, hunter,
    input::{Pad, PadButton, attack_chord_held, attack_chord_with_shoulder},
    movement,
};

const PRIVATE: u32 = 0x1_0000;
// FZ common action 202, weapon row in 825901F4.
const SPRINT_SHEATHE: u16 = 1032;
pub(super) static SHEATHE_MOTIONS: mhgu_sdk::weapon::style::remote::Sheathe =
    mhfz_sdk::motion::sheathe_motions(&[crate::program::SPRINT], SPRINT_SHEATHE);

static BANKS: MotionBanks = MotionBanks::new([
    c"player\\mot\\frontier_gl\\0",
    c"player\\mot\\frontier_gl\\2",
    c"player\\mot\\frontier_gl\\4",
]);

const GROUND: &[(u32, u16)] = &[(5001, 1001), (5002, 1002), (5003, 1003), (5004, 1004)];
const THRUST_GUARD_POSE: u16 = 1006;

pub unsafe extern "C" fn preload(_actor: u32) {
    unsafe {
        BANKS.preload_for_hunt(1405);
        crate::ballistics::preload();
        crate::sound::preload();
        crate::fx::preload();
    }
}

pub unsafe extern "C" fn encode(actor: u32, request: u32) -> u32 {
    let clip = if (PRIVATE..PRIVATE * 2).contains(&request) {
        request as u16
    } else if unsafe { sprint_sheathe(actor, request, &SHEATHE_MOTIONS) } {
        SPRINT_SHEATHE
    } else if let Some(&(_, clip)) = GROUND.iter().find(|&&(key, _)| key == request) {
        clip
    } else {
        return PASS;
    };
    unsafe { BANKS.encode(actor, clip) }.map_or(PASS, u32::from)
}

pub unsafe fn source(actor: u32, packed: u16) -> Option<u16> {
    unsafe { BANKS.decode(actor, packed) }
}

pub unsafe extern "C" fn decode(actor: u32, packed: u32) -> u32 {
    let Some(clip) = u16::try_from(packed)
        .ok()
        .and_then(|v| unsafe { source(actor, v) })
    else {
        return PASS;
    };
    if clip == SPRINT_SHEATHE {
        return 5003;
    }
    if clip == THRUST_GUARD_POSE {
        return 5006;
    }
    GROUND
        .iter()
        .find(|&&(_, value)| value == clip)
        .map_or(u32::from(clip) + 36000, |&(key, _)| key)
}

pub extern "C" fn finish_ground(slot: u16, phase: u8, motion: u32) -> bool {
    matches!((slot, phase, motion), (1, 1, 5002) | (2, 1, 5003))
}

pub unsafe fn play(actor: u32, clip: u16, start: u16, blend: u16) -> Option<u16> {
    unsafe { mhfz_sdk::motion::play_step(actor, PRIVATE | u32::from(clip), start, blend) }
}

pub(super) unsafe fn ground_draw(actor: u32) -> u8 {
    let running_chord = unsafe { movement::sheathed_movement(action::current(actor)) } && {
        let pad = unsafe { Pad::sample(actor) };
        pad.held(PadButton::X) && pad.held(PadButton::A)
    };
    if (running_chord || unsafe { attack_chord_held(actor) })
        && !unsafe { attack_chord_with_shoulder(actor) }
    {
        crate::program::DRAW_SWEEP
    } else {
        crate::program::DRAW
    }
}

unsafe fn reload_open(actor: u32) -> bool {
    unsafe {
        let (group, slot) = action::current(actor);
        let clip = match action::custom_id(group, slot) {
            Some(5 | 27) => 1404,
            Some(67) => 1482,
            _ => return false,
        };
        if action::waiting_to_start(actor) || hunter::equipped_weapon(actor) != Some(crate::WEAPON)
            || source(actor, crate::read(actor, 1204)) != Some(clip)
        {
            return false;
        }
        let sample = action::MotionFrame::sample(actor);
        // 81908A32 and 81908F68 select mirrored hinge angles. Both are
        // zero during blend. The 1404 curve briefly settles at 92, then
        // rebounds at 94 before settling again at 96.
        sample.blend <= 0. && match clip {
            1404 => sample.frame > 24. && sample.frame < 96. && sample.frame != 92.,
            _ => sample.frame > 38. && sample.frame < 88.,
        }
    }
}

#[forge::hook(offset = 0x2c62b4)]
unsafe fn guard_entry(actor: u32, variant: u32) -> u32 {
    unsafe {
        let (group, slot) = action::previous(actor);
        if variant == 0
            && action::current(actor) == (32, 0)
            && matches!(action::custom_id(group, slot), Some(2 | 15 | 16 | 21 | 22))
            && crate::active(actor)
            // Vita 81206A08 returns to 2:12 even after R is released.
            // 81808C2A blends straight into the guard pose from 1416.
            && play(actor, THRUST_GUARD_POSE, 0, 2).is_some()
        {
            let vtable = crate::read(actor, 0);
            let set_guard: unsafe extern "C" fn(u32, u32) -> u32 = crate::read(vtable, 1592);
            return set_guard(actor, variant);
        }
    }
    original!(actor, variant)
}

#[forge::hook(offset = 0x312ab4)]
unsafe fn weapon_parts(
    model: u32, kind: u32, actor: u32, grip: *mut u8, resting: *mut u8,
    heated: *mut u8, normal: *mut u8, open: *mut u8, closed: *mut u8,
    heated_rest: *mut u8, heated_grip: *mut u8,
) -> u32 {
    let result = original!(model, kind, actor, grip, resting, heated, normal,
        open, closed, heated_rest, heated_grip);
    unsafe {
        if model == crate::read::<u32>(actor, 9120) && reload_open(actor) {
            open.write(1);
            closed.write(0);
        }
    }
    result
}

#[forge::hook(offset = 0x3082a8)]
unsafe fn clear_part_layer(model: u32, actor: u32, layer: u32) -> u32 {
    unsafe {
        if layer == 3 && actor != 0 && actor == crate::read::<u32>(model, 48)
            && model == crate::read::<u32>(actor, 9120)
            && crate::read::<u32>(model, 5104) != 11 && reload_open(actor)
        {
            // GU 312728 pairs the open mesh with weapon-layer clip 240.
            // It normally clears the layer when the hunter plays a private clip.
            return native!(0x308210, model, actor, layer, 1, 240, 0);
        }
    }
    original!(model, actor, layer)
}

#[forge::hook(offset = 0x11a9d08)]
unsafe fn draw_route(actor: u32, kind: u32) -> u32 {
    static DRAW: [u16; 3] = [action::GROUP, action::slot(crate::program::DRAW), 0];
    static SWEEP: [u16; 3] = [action::GROUP, action::slot(crate::program::DRAW_SWEEP), 0];
    // 81207C52 routes the ground draw chord to w09 state 29.
    if matches!(kind, 0 | 1 | 3) && unsafe { crate::active(actor) } {
        return if unsafe { ground_draw(actor) } == crate::program::DRAW_SWEEP {
            SWEEP.as_ptr() as u32
        } else {
            DRAW.as_ptr() as u32
        };
    }
    original!(actor, kind)
}

pub(super) fn install() {
    forge::install_hook!(forge::mem::text_addr(), draw_route);
    forge::install_hook!(forge::mem::text_addr(), guard_entry);
    forge::install_hook!(forge::mem::text_addr(), weapon_parts);
    forge::install_hook!(forge::mem::text_addr(), clear_part_layer);
}
