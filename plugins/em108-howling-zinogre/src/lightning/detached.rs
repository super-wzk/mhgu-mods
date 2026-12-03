//! Independently positioned SDT contacts in the remaining b-PAC clip callbacks.
use crate::port;
use mhgu_sdk::monster::{context::MonsterContext, world::WorldAttack};

// 81B4166E initializes em146 variant 11 to charge level 3. Both the GU
// profile and the Vita action tracer use this same initialization.
const CHARGE: u8 = {
    let mut i = 0;
    loop {
        assert!(i < port::INITIAL_ACTOR_BYTES.len());
        let (offset, byte) = port::INITIAL_ACTOR_BYTES[i];
        if offset == 3268 {
            break byte;
        }
        i += 1;
    }
};
// Family 146, normal quest (811505E2 == 0): 816B2CCC accepts variants
// 16, 11 and 10. The shipped profile selects 11.
const SPECIAL_VARIANT: bool = matches!(port::SOURCE_VARIANT, 16 | 11 | 10);

pub(crate) const fn marked(frame: u32) -> bool {
    if matches!(frame, 22 | 84 | 92 | 110 | 278) {
        return true;
    }
    let mut i = 0;
    while i < port::PARAM_RADIAL_COLUMNS.len() {
        if port::PARAM_RADIAL_COLUMNS[i][0] == frame as f32 {
            return true;
        }
        i += 1;
    }
    false
}

pub(super) fn marker(ctx: &mut MonsterContext<'_>, clip: u16, frame: u32, elapsed: f32) {
    let root = || ctx.simulation_position();
    let joint = |bone: i16| {
        let mut p = ctx.joint_position(bone as u16)?;
        // Each callback reads actor+1800; it does not raycast at the joint.
        p[1] = ctx.ground_height();
        Some(p)
    };
    let yaw = ctx.yaw();
    let (row, position, scale) = match (clip, frame) {
        (19, _) => {
            let origin = root();
            let facing = f32::from(yaw) * core::f32::consts::TAU / 65536.;
            for (i, &[stamp, distance, angle]) in port::PARAM_RADIAL_COLUMNS.iter().enumerate() {
                // 81B43338 iterates EMD rows 6..=24; ordinary variants skip the odd rows.
                if stamp != frame as f32 || !SPECIAL_VARIANT && i % 2 != 0 {
                    continue;
                }
                let (sin, cos) = libm::sincosf(facing + angle.to_radians());
                ctx.spawn_world_attack(&WorldAttack {
                    row: port::ATTACK_RADIAL_COLUMN.0,
                    position: [
                        origin[0] + distance * sin,
                        origin[1],
                        origin[2] + distance * cos,
                    ],
                    yaw,
                    scale: port::SCALE_RADIAL_COLUMN,
                    delay: 0.,
                    elapsed,
                    damage_flags: 0,
                });
            }
            return;
        }
        (22, 22) => (port::ATTACK_ROOT_DISCHARGE, Some(root()), 10.),
        (155, 84) if CHARGE == 3 && SPECIAL_VARIANT => (
            port::ATTACK_TAIL_FAN,
            joint(port::JOINT_31),
            port::SCALE_TAIL_FAN,
        ),
        (172 | 181, 110) => (port::ATTACK_GROUNDED_DISCHARGE, joint(port::JOINT_32), 5.),
        (175, 92) => {
            let row = if CHARGE == 3 {
                port::ATTACK_GROUNDED_DISCHARGE
            } else {
                port::ATTACK_AFTERSHOCK
            };
            (row, joint(port::JOINT_26), 12.)
        }
        (178, 278) => (port::ATTACK_AFTERSHOCK, joint(port::JOINT_21), 5.),
        _ => return,
    };
    if let Some(position) = position {
        // Row 24 already carries SDT thunder. 81E18EE0 adds thunder to
        // row 13 when the owner's charge is 3. All four multipliers above
        // replace shell+236 directly in 81E186F4.
        let attack = WorldAttack {
            row: row.0,
            position,
            yaw,
            scale,
            delay: 0.,
            elapsed,
            damage_flags: if clip != 155 && CHARGE == 3 { 0x40 } else { 0 },
        };
        let pitch = if clip == 155 { ctx.pitch() } else { 0 };
        ctx.spawn_world_attack_with_pitch(&attack, pitch);
    }
}
