use glam::{EulerRot, Mat4, Quat, Vec3};
use mhfz_sdk::motion::{DrawnRoll, MotionBanks, sprint_sheathe};
use mhgu_sdk::hunter::Hunter;
use mhgu_sdk::weapon::style::{
    PASS,
    part_motion::{self, Motions, Pose, Socket},
    remote::Sheathe,
};

// FZ common action 202, weapon row in 825901F4.
const SPRINT_SHEATHE: u16 = 1412;
pub(super) static SHEATHE_MOTIONS: Sheathe =
    mhfz_sdk::motion::sheathe_motions(&[crate::program::SPRINT], SPRINT_SHEATHE);

static BANKS: MotionBanks = MotionBanks::new([
    c"player\\mot\\frontier_ls\\0",
    c"player\\mot\\frontier_ls\\2",
    c"player\\mot\\frontier_ls\\4",
]);

pub(super) unsafe extern "C" fn required(
    resources: &mut mhgu_sdk::weapon::style::preload::Resources,
) {
    BANKS.require(resources, [1002, 1211, 1415]);
    crate::collision::require_shapes(resources);
}

pub(super) unsafe extern "C" fn preload(_actor: u32) {
    unsafe {
        crate::sound::preload();
        crate::fx::preload();
        crate::hud::preload();
    }
}

pub(super) unsafe fn source_clip(actor: u32, packed: u16) -> Option<u16> {
    unsafe { BANKS.decode(actor, packed) }
}

const PRIVATE: u32 = 0x1_0000;

// FZ 817E386C selects w07's lateral clips for common actions 50 and 49.
pub(super) static ROLL: DrawnRoll = DrawnRoll::new(1006, 1007);

const LOCOMOTION: &[(u32, u16)] = &[
    (5001, 1001),
    (5002, 1002),
    (5003, 1003),
    (5004, 1004),
    (5012, 1006),
    (5013, 1007),
];

pub unsafe extern "C" fn encode(actor: u32, request: u32) -> u32 {
    let source = if (PRIVATE..PRIVATE * 2).contains(&request) {
        request as u16
    } else if unsafe { sprint_sheathe(actor, request, &SHEATHE_MOTIONS) } {
        SPRINT_SHEATHE
    } else if request == 28 {
        let Some(clip) = (unsafe { ROLL.clip(actor, || None) }) else {
            return PASS;
        };
        clip
    } else {
        let Some(&(_, source)) = LOCOMOTION.iter().find(|&&(id, _)| id == request) else {
            return PASS;
        };
        source
    };
    unsafe { BANKS.encode(actor, source) }.map_or(PASS, u32::from)
}

pub unsafe extern "C" fn decode(actor: u32, packed: u32) -> u32 {
    let Some(source) = u16::try_from(packed)
        .ok()
        .and_then(|packed| unsafe { BANKS.decode(actor, packed) })
    else {
        return PASS;
    };
    if source == SPRINT_SHEATHE {
        return 5003;
    }
    LOCOMOTION
        .iter()
        .find(|&&(_, clip)| clip == source)
        .map_or(32000 + u32::from(source - 1000), |&(id, _)| id)
}

pub(super) extern "C" fn finish_sheathe(slot: u16, phase: u8, motion: u32) -> bool {
    matches!((slot, phase, motion), (2, 1, 5003))
}

pub(super) static BLADE: Motions = Motions::native_socket(blade_socket);

extern "C" fn blade_socket(pose: Pose, frame: f32, _: f32) -> Socket {
    // GU 310E4C stows w07 at 49. FZ samples poses 48 and 50 before
    // 819070E2 sees clocks 50 and 52. Never follow the free wrist past 49.
    const START: f32 = 41.;
    const STOW: f32 = 49.;
    if pose.motion != Sheathe::MOTION || !(START < frame && frame < STOW) {
        return Socket::NATIVE;
    }
    let Some(hunter) = (unsafe { Hunter::from_raw(pose.actor) }) else {
        return Socket::NATIVE;
    };
    // The sprint clip also decodes to 5003, including on remote hunters.
    if hunter.current_action() != Sheathe::ACTION
        || unsafe { source_clip(pose.actor, hunter.character().packed_motion()) } != Some(1003)
    {
        return Socket::NATIVE;
    }
    let t = (frame - START) / (STOW - START);
    sheathe_socket(hunter, t * t).unwrap_or(Socket::NATIVE)
}

fn sheathe_socket(hunter: Hunter<'_>, weight: f32) -> Option<Socket> {
    let joint = |id| {
        Some(Mat4::from_cols_array(
            &hunter.character().direct_joint_transform(id)?,
        ))
    };
    let mount = |grip| {
        // GU 311588 chooses the actual equipped model's carry row.
        let row = unsafe { part_motion::primary_mount(hunter, grip) }?;
        let [x, y, z] = row.angles_degrees.map(f32::to_radians);
        Some((
            Vec3::from_array(row.offset),
            Quat::from_euler(EulerRot::ZYX, z, y, x),
        ))
    };
    let (held, grip) = mount(0)?;
    let (stowed, back) = mount(2)?;
    // Express the scabbard in the live wrist's space. The hunter keeps its
    // original MOT, and GU takes over at the equipment event without a snap.
    let relative = joint(12)?.try_inverse()? * joint(2)?;
    if !relative.is_finite() || relative.determinant() <= 0. {
        return None;
    }
    let (_, rotation, _) = relative.to_scale_rotation_translation();
    Some(Socket {
        joint: 12,
        offset: held
            .lerp(relative.transform_point3(stowed), weight)
            .to_array(),
        rotation: grip.lerp(rotation * back, weight).to_array(),
        scale: 1. - 0.2 * weight,
        blend_motion: false,
    })
}

pub unsafe fn play(actor: u32, clip: u16, start: u16, blend: u16) -> Option<u16> {
    unsafe { mhfz_sdk::motion::play_step(actor, PRIVATE | u32::from(clip), start, blend) }
}
