use mhgu_sdk::monster::species::{Resource, ResourceSlot};
pub const SPECIES: mhgu_sdk::monster::MonsterKind = mhgu_sdk::monster::MonsterKind::large(117, 0).unwrap();
pub const RESOURCES: &[Resource] = &[
    Resource { slot: ResourceSlot::Model, path: c"enemy\\em117\\em117_00\\mod\\em117_00" },
    Resource { slot: ResourceSlot::Parts, path: c"enemy\\dt_base\\em117_00_dtbparts" },
    Resource { slot: ResourceSlot::Carve0, path: c"enemy\\hagi\\hagi_s0_em117_00" },
    Resource { slot: ResourceSlot::Carve1, path: c"enemy\\hagi\\hagi_s1_em117_00" },
    Resource { slot: ResourceSlot::Carve2, path: c"enemy\\hagi\\hagi_s2_em117_00" },
    Resource { slot: ResourceSlot::Carve3, path: c"enemy\\hagi\\hagi_s3_em117_00" },
    Resource { slot: ResourceSlot::Carve4, path: c"enemy\\hagi\\hagi_s4_em117_00" },
    Resource { slot: ResourceSlot::TailModel, path: c"enemy\\em117\\em117_00\\mod\\em117_00_tail" },
    Resource { slot: ResourceSlot::Motion0, path: c"enemy\\em117\\em117_00\\mot\\fz_pose" },
    Resource { slot: ResourceSlot::OptionalMotion, path: c"enemy\\em_option\\mot\\em117_00_option" },
    Resource { slot: ResourceSlot::Body, path: c"enemy\\hit_data\\em117_00_bodydata" },
    Resource { slot: ResourceSlot::BaseParameters, path: c"enemy\\dt_base\\em117_00_dtbase" },
    Resource { slot: ResourceSlot::Tuning, path: c"enemy\\data\\em117_00_dttune" },
    Resource { slot: ResourceSlot::Attack, path: c"enemy\\hit_data\\em117_00_attackdata" },
    Resource { slot: ResourceSlot::HitSize, path: c"enemy\\hit_data\\em117_00_hitsize" },
    Resource { slot: ResourceSlot::EffectUnique, path: c"effect\\frontier_em117_00\\particles" },
    Resource { slot: ResourceSlot::Commands, path: c"enemy\\cmd_tbl\\em117_00_cmdtbl" },
];
pub const RAGE_THRESHOLD:u16=700;pub const RAGE_FRAMES:f32=4800.0;pub const RAGE_GAINS:[f32;11]=[2.0, 1.5, 2.0, 1.0, 2.0, 3.0, 2.0, 5.0, 10.0, 20.0, 30.0];pub const BASE_SPEED:f32=1.15;pub const RAGE_ATTACK:f32=1.22;pub const MOTION_BLEND:[(u8,u8);97]=[(0, 0), (6, 6), (0, 6), (0, 0), (2, 2), (2, 2), (2, 2), (2, 2), (2, 2), (2, 4), (2, 2), (0, 0), (4, 2), (0, 4), (2, 2), (2, 2), (0, 2), (2, 2), (4, 2), (2, 2), (2, 2), (2, 0), (0, 0), (0, 4), (2, 2), (2, 0), (0, 2), (0, 2), (12, 12), (12, 12), (0, 0), (0, 0), (2, 4), (0, 2), (2, 2), (2, 0), (0, 4), (4, 4), (2, 2), (2, 2), (2, 2), (2, 0), (2, 2), (2, 2), (2, 4), (2, 2), (2, 4), (0, 4), (4, 4), (2, 2), (2, 2), (2, 2), (2, 2), (2, 0), (2, 0), (2, 2), (2, 2), (2, 2), (2, 2), (2, 0), (0, 4), (2, 2), (6, 4), (0, 2), (2, 0), (0, 2), (2, 2), (2, 2), (2, 0), (2, 4), (2, 4), (0, 2), (8, 6), (2, 2), (0, 2), (2, 2), (2, 6), (0, 0), (0, 0), (6, 0), (0, 8), (0, 8), (6, 0), (0, 10), (6, 8), (8, 10), (8, 10), (10, 16), (8, 10), (8, 10), (4, 2), (0, 0), (4, 4), (4, 2), (0, 2), (0, 2), (0, 2)];pub const DRAW_GROUP_COUNT: u16 = 12;
pub const BODY_GROUPS: &[(u16,u8,u16,u16)] = &[
    (0, 1, 0, 0),
    (1, 1, 0, 0),
    (2, 1, 0, 0),
    (3, 1, 0, 0),
    (4, 1, 0, 0),
    (6, 0, 0, 0),
    (5, 1, 0, 1),
    (7, 1, 0, 2),
    (10, 1, 0, 4),
    (9, 1, 1, 0),
    (8, 1, 2, 0),
    (11, 1, 4, 0),
];
pub const TAIL_JOINT: u8 = 17;
pub const TAIL_CARVE_OFFSET: [i16; 3] = [0, 0, 0];
pub const TAIL_PART: u8 = 2;
pub const ATTACK_BODY_8: (u16, u32) = (0, 49); // source row 8
pub const ATTACK_BODY_11: (u16, u32) = (1, 12); // source row 11
pub const ATTACK_BODY_29: (u16, u32) = (2, 49); // source row 29
pub const ATTACK_BODY_30: (u16, u32) = (3, 10); // source row 30
pub const ATTACK_BODY_5: (u16, u32) = (4, 25); // source row 5
pub const ATTACK_BODY_17: (u16, u32) = (5, 9); // source row 17
pub const ATTACK_BODY_2: (u16, u32) = (6, 11); // source row 2
pub const ATTACK_BODY_3: (u16, u32) = (7, 7); // source row 3
pub const ATTACK_BODY_13: (u16, u32) = (8, 11); // source row 13
pub const ATTACK_BODY_4: (u16, u32) = (9, 7); // source row 4
pub const ATTACK_BODY_15: (u16, u32) = (10, 11); // source row 15
pub const ATTACK_BODY_56: (u16, u32) = (11, 25); // source row 56
pub const ATTACK_BODY_28: (u16, u32) = (12, 35); // source row 28
pub const ATTACK_LAND: (u16, u32) = (13, 10); // source row 53
pub const ATTACK_DUST: (u16, u32) = (14, 9); // source row 1
pub const ATTACK_BREATH: (u16, u32) = (15, 95); // source row 21
pub const BREATH_HDE:[u8;32]=[0, 0, 190, 0, 70, 0, 2, 0, 0, 0, 0, 30, 4, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 14, 0, 0, 0, 10, 0, 4];
pub const ATTACK_ARMOR: (u16, u32) = (16, 5); // source row 4
pub static ATTACK_DIRECTIONS: [mhgu_sdk::monster::direction::AttackDirection; 17] = [
    mhgu_sdk::monster::direction::AttackDirection::OwnerAtSpawn(0),
    mhgu_sdk::monster::direction::AttackDirection::OwnerAtSpawn(0),
    mhgu_sdk::monster::direction::AttackDirection::OwnerAtSpawn(0),
    mhgu_sdk::monster::direction::AttackDirection::Native,
    mhgu_sdk::monster::direction::AttackDirection::Native,
    mhgu_sdk::monster::direction::AttackDirection::OwnerAtSpawn(0),
    mhgu_sdk::monster::direction::AttackDirection::OwnerAtSpawn(0),
    mhgu_sdk::monster::direction::AttackDirection::Native,
    mhgu_sdk::monster::direction::AttackDirection::OwnerAtSpawn(0),
    mhgu_sdk::monster::direction::AttackDirection::Native,
    mhgu_sdk::monster::direction::AttackDirection::OwnerAtSpawn(0),
    mhgu_sdk::monster::direction::AttackDirection::Native,
    mhgu_sdk::monster::direction::AttackDirection::Native,
    mhgu_sdk::monster::direction::AttackDirection::Native,
    mhgu_sdk::monster::direction::AttackDirection::OwnerAtSpawn(0),
    mhgu_sdk::monster::direction::AttackDirection::OwnerAtSpawn(0),
    mhgu_sdk::monster::direction::AttackDirection::Native,
];
#[derive(Clone, Copy)] pub struct MotionEffect {pub frame:u16,pub joint:u16,pub offset:[f32;3],pub flags:u16,pub route:usize}
pub fn motion_effects(clip:u16)->&'static [MotionEffect]{match clip {
91 => &[
MotionEffect{frame:44,joint:36,offset:[0.0, 0.0, 0.0],flags:33,route:FX_310_1},
MotionEffect{frame:52,joint:36,offset:[0.0, 0.0, 0.0],flags:33,route:FX_310_1},
MotionEffect{frame:60,joint:36,offset:[0.0, 0.0, 0.0],flags:33,route:FX_310_1},
MotionEffect{frame:68,joint:36,offset:[0.0, 0.0, 0.0],flags:33,route:FX_310_1},
MotionEffect{frame:76,joint:36,offset:[0.0, 0.0, 0.0],flags:33,route:FX_310_1},
MotionEffect{frame:84,joint:36,offset:[0.0, 0.0, 0.0],flags:33,route:FX_310_1},
MotionEffect{frame:92,joint:36,offset:[0.0, 0.0, 0.0],flags:33,route:FX_310_1},
MotionEffect{frame:100,joint:36,offset:[0.0, 0.0, 0.0],flags:33,route:FX_310_0},
MotionEffect{frame:100,joint:36,offset:[0.0, 0.0, 0.0],flags:33,route:FX_310_1},
],
_ => &[],}}
#[allow(dead_code, reason = "each variant consumes part of the PAC catalogue")]
mod catalog {
pub const JOINT_0:i16=0;
pub const JOINT_1:i16=1;
pub const JOINT_2:i16=2;
pub const JOINT_3:i16=3;
pub const JOINT_4:i16=4;
pub const JOINT_5:i16=5;
pub const JOINT_6:i16=6;
pub const JOINT_7:i16=7;
pub const JOINT_8:i16=8;
pub const JOINT_9:i16=9;
pub const JOINT_10:i16=10;
pub const JOINT_11:i16=11;
pub const JOINT_12:i16=12;
pub const JOINT_13:i16=13;
pub const JOINT_14:i16=14;
pub const JOINT_15:i16=15;
pub const JOINT_16:i16=16;
pub const JOINT_17:i16=17;
pub const JOINT_18:i16=18;
pub const JOINT_19:i16=19;
pub const JOINT_20:i16=20;
pub const JOINT_21:i16=21;
pub const JOINT_22:i16=22;
pub const JOINT_23:i16=23;
pub const JOINT_24:i16=24;
pub const JOINT_25:i16=25;
pub const JOINT_26:i16=26;
pub const JOINT_27:i16=27;
pub const JOINT_28:i16=28;
pub const JOINT_29:i16=29;
pub const JOINT_30:i16=30;
pub const JOINT_31:i16=31;
pub const JOINT_32:i16=32;
pub const JOINT_33:i16=33;
pub const JOINT_34:i16=34;
pub const JOINT_35:i16=35;
pub const JOINT_36:i16=36;
pub const JOINT_37:i16=37;
pub const JOINT_38:i16=38;
pub const JOINT_39:i16=39;
pub const JOINT_40:i16=40;
pub const JOINT_41:i16=41;
pub const JOINT_42:i16=42;
pub const JOINT_43:i16=43;
pub const JOINT_44:i16=44;
pub const JOINT_45:i16=45;
pub const JOINT_46:i16=46;
pub const JOINT_47:i16=47;
pub const JOINT_48:i16=48;
pub const JOINT_49:i16=49;
pub const JOINT_50:i16=50;
pub const JOINT_51:i16=51;
pub const JOINT_52:i16=52;
pub const JOINT_53:i16=53;
pub const FX_100_0:usize=0;
pub const FX_100_1:usize=1;
pub const FX_100_2:usize=2;
pub const FX_100_3:usize=3;
pub const FX_100_4:usize=4;
pub const FX_310_0:usize=5;
pub const FX_310_1:usize=6;
pub const FX_310_2:usize=7;
pub const FX_310_3:usize=8;
pub const FX_310_4:usize=9;
pub const FX_310_5:usize=10;
pub const FX_310_6:usize=11;
pub const FX_310_7:usize=12;
pub const FX_310_8:usize=13;
pub const FX_310_9:usize=14;
pub const FX_310_10:usize=15;
pub const FX_3500_0:usize=16;
pub const FX_3500_1:usize=17;
pub const FX_3500_2:usize=18;
pub const FX_3500_3:usize=19;
pub const FX_3500_4:usize=20;
pub const FX_3500_5:usize=21;
pub const FX_3500_6:usize=22;
pub const FX_3500_7:usize=23;
pub const FX_3500_8:usize=24;
}
pub use self::catalog::*;
pub const IGNITION:[usize;15]=[38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51, 52];pub const DETONATE:[usize;4]=[53, 54, 55, 56];pub const GROUND:[[usize;5];3]=[[57, 58, 59, 60, 61], [62, 63, 64, 65, 66], [67, 68, 69, 70, 71]];pub const BREATH_JET:[[usize;8];2]=[[72, 73, 74, 75, 76, 77, 78, 79], [80, 81, 82, 83, 84, 85, 86, 87]];pub const BREATH_FADE:[usize;8]=[88, 89, 90, 91, 92, 93, 94, 95];pub const POWDER_BURST:[usize;3]=[34, 35, 36];pub const POWDER_MIST:[usize;3]=[25, 28, 31];pub const POWDER_SITE:[[usize;2];3]=[[26, 27], [29, 30], [32, 33]];pub const POWDER_SPARK:usize=37;pub static EFFECTS: mhgu_sdk::particle::Bank=mhgu_sdk::particle::Bank::new(c"effect\\frontier_em117_00\\particles",&[0, 0, 18, 0, 18, 0, 1, 0, 19, 0, 9, 0, 28, 0, 6, 0, 34, 0, 9, 0, 43, 0, 2, 0, 45, 0, 2, 0, 47, 0, 8, 0, 55, 0, 44, 0, 99, 0, 4, 0, 103, 0, 10, 0, 113, 0, 3, 0, 116, 0, 2, 0, 118, 0, 3, 0, 121, 0, 3, 0, 124, 0, 3, 0, 127, 0, 22, 0, 149, 0, 12, 0, 161, 0, 6, 0, 167, 0, 8, 0, 175, 0, 8, 0, 183, 0, 8, 0, 191, 0, 2, 0, 193, 0, 4, 0, 197, 0, 8, 0, 205, 0, 1, 0, 206, 0, 1, 0, 207, 0, 1, 0, 208, 0, 1, 0, 209, 0, 1, 0, 210, 0, 1, 0, 211, 0, 1, 0, 212, 0, 1, 0, 213, 0, 1, 0, 214, 0, 1, 0, 215, 0, 1, 0, 216, 0, 1, 0, 217, 0, 1, 0, 218, 0, 1, 0, 219, 0, 1, 0, 220, 0, 1, 0, 221, 0, 1, 0, 222, 0, 1, 0, 223, 0, 1, 0, 224, 0, 1, 0, 225, 0, 1, 0, 226, 0, 1, 0, 227, 0, 1, 0, 228, 0, 1, 0, 229, 0, 1, 0, 230, 0, 1, 0, 231, 0, 1, 0, 232, 0, 1, 0, 233, 0, 1, 0, 234, 0, 1, 0, 235, 0, 1, 0, 236, 0, 1, 0, 237, 0, 1, 0, 238, 0, 1, 0, 239, 0, 1, 0, 240, 0, 1, 0, 241, 0, 1, 0, 242, 0, 1, 0, 243, 0, 1, 0, 244, 0, 1, 0, 245, 0, 1, 0, 246, 0, 1, 0, 247, 0, 1, 0, 248, 0, 1, 0, 249, 0, 1, 0, 250, 0, 1, 0, 251, 0, 1, 0, 252, 0, 1, 0, 253, 0, 1, 0, 254, 0, 1, 0, 255, 0, 1, 0, 0, 1, 1, 0, 1, 1, 1, 0, 2, 1, 1, 0, 3, 1, 1, 0, 4, 1, 1, 0, 5, 1, 1, 0, 6, 1, 1, 0, 7, 1, 1, 0, 8, 1, 1, 0, 9, 1, 1, 0, 10, 1, 1, 0, 11, 1, 1, 0, 12, 1, 1, 0, 13, 1, 1, 0, 14, 1, 1, 0, 15, 1, 1, 0, 16, 1, 1, 0, 17, 1, 1, 0, 18, 1, 1, 0, 19, 1, 1, 0]);
pub const SOUND_BASE: &core::ffi::CStr = c"sound\\se\\em\\em117_00\\base";
pub fn motion_sounds(clip: u16) -> &'static [(u16, bool, u8, u16)] {
    match clip {
        90 => &[(4, false, 23, 0), (12, false, 11, 3), (62, false, 39, 37), (62, false, 51, 37), (64, false, 1, 25), (68, false, 2, 30), (106, false, 11, 0), (114, false, 5, 14), (118, false, 7, 0), (120, false, 23, 0), (200, false, 11, 3), (274, false, 11, 3), (276, false, 11, 3)],
        91 => &[(12, false, 23, 0), (22, false, 28, 3), (24, false, 39, 37), (24, false, 65, 37), (26, false, 11, 3), (32, false, 65, 37), (44, false, 65, 37), (108, false, 1, 25), (112, false, 3, 14), (114, false, 7, 0), (114, false, 11, 3), (122, false, 64, 0), (126, false, 64, 0), (176, false, 11, 3), (184, false, 41, 38), (240, false, 2, 30), (250, false, 62, 37), (256, false, 59, 37), (282, false, 62, 38)],
        92 => &[(6, false, 23, 0), (18, false, 11, 3), (44, false, 35, 38), (54, false, 4, 0), (58, false, 2, 25), (86, false, 2, 25), (128, false, 11, 3), (138, false, 1, 30), (138, false, 39, 38), (142, false, 7, 0), (144, false, 20, 0), (148, false, 46, 3), (256, false, 11, 3), (284, false, 51, 38), (306, false, 11, 3), (324, false, 63, 0), (402, false, 2, 25), (410, false, 7, 0), (426, false, 23, 0), (456, false, 11, 3), (470, false, 60, 38), (482, false, 1, 30), (488, false, 1, 30), (510, false, 49, 38), (520, false, 5, 0)],
        93 => &[(4, false, 23, 0), (24, false, 60, 38), (52, false, 2, 25), (100, false, 5, 13), (100, false, 20, 0), (106, false, 55, 3), (106, false, 56, 3), (110, false, 41, 38)],
        94 => &[(4, false, 2, 25), (4, false, 55, 3), (16, false, 5, 8), (22, false, 56, 3)],
        95 => &[(8, false, 1, 25), (12, false, 2, 30), (16, false, 3, 13), (18, false, 55, 3), (38, false, 2, 30), (42, false, 1, 25), (46, false, 3, 13), (50, false, 16, 0), (50, false, 56, 3), (90, false, 0, 30), (90, false, 20, 0), (94, false, 5, 8), (94, false, 55, 3)],
        96 => &[(10, false, 0, 8), (14, false, 1, 13), (14, false, 56, 3), (18, false, 15, 0), (26, false, 39, 38), (38, false, 2, 13), (42, false, 0, 8), (46, false, 8, 0), (46, false, 16, 3), (48, false, 55, 3), (118, false, 23, 0), (144, false, 19, 0), (144, false, 30, 0), (160, false, 60, 38), (172, false, 2, 8)],
        _ => &[],
    }
}
