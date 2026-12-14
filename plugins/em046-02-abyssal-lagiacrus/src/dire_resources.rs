use mhgu_sdk::monster::{rewards::{Entry,Group},species::{Resource,ResourceSlot}};
pub(super) const FILES: &[Resource] = &[
    Resource { slot: ResourceSlot::Model, path: c"enemy\\em013\\em013_05\\mod\\em013_05" },
    Resource { slot: ResourceSlot::ModelProperties, path: c"enemy\\em013\\em013_05\\mod\\em013_05" },
    Resource { slot: ResourceSlot::Motion0, path: c"enemy\\em013\\em013_05\\mot\\em013_05_0" },
    Resource { slot: ResourceSlot::Motion1, path: c"enemy\\em013\\em013_05\\mot\\em013_05_1" },
    Resource { slot: ResourceSlot::Motion2, path: c"enemy\\em013\\em013_05\\mot\\em013_05_2" },
    Resource { slot: ResourceSlot::Motion3, path: c"enemy\\em013\\em013_05\\mot\\em013_05_3" },
    Resource { slot: ResourceSlot::CameraMotion, path: c"enemy\\em013\\em013_05\\mot\\em013_05_cam" },
    Resource { slot: ResourceSlot::SoundCall, path: c"sound\\call\\em\\dm013" },
    Resource { slot: ResourceSlot::SoundBank, path: c"sound\\se\\em\\em013_05\\snd_em013_05" },
    Resource { slot: ResourceSlot::SoundPointsCommon, path: c"sound\\pts\\em\\em013_05c" },
    Resource { slot: ResourceSlot::SoundPointsUnique, path: c"sound\\pts\\em\\em013_05u" },
    Resource { slot: ResourceSlot::EffectCommon, path: c"effect\\pel\\em\\em013_05c" },
    Resource { slot: ResourceSlot::EffectUnique, path: c"effect\\pel\\em\\em013_05u" },
    Resource { slot: ResourceSlot::EffectMotion0, path: c"effect\\psl\\enemy\\em013\\em013_05\\mot\\em013_05_0" },
    Resource { slot: ResourceSlot::EffectMotion1, path: c"effect\\psl\\enemy\\em013\\em013_05\\mot\\em013_05_1" },
    Resource { slot: ResourceSlot::EffectMotion2, path: c"effect\\psl\\enemy\\em013\\em013_05\\mot\\em013_05_2" },
    Resource { slot: ResourceSlot::EffectMotion3, path: c"effect\\psl\\enemy\\em013\\em013_05\\mot\\em013_05_3" },
    Resource { slot: ResourceSlot::Shell, path: c"arc\\shell\\em\\em013_05_shell" },
    Resource { slot: ResourceSlot::Attack, path: c"enemy\\hit_data\\em013_05_attackdata" },
    Resource { slot: ResourceSlot::HitSize, path: c"enemy\\hit_data\\em013_05_hitsize" },
    Resource { slot: ResourceSlot::Body, path: c"enemy\\body_data\\em013_05_bodydata" },
    Resource { slot: ResourceSlot::CameraBody, path: c"enemy\\cam_body_data\\em013_05_cambodydata" },
    Resource { slot: ResourceSlot::BaseParameters, path: c"enemy\\dt_base\\em013_05_dtbase" },
    Resource { slot: ResourceSlot::Tuning, path: c"enemy\\dt_tune\\em013_05_dttune" },
    Resource { slot: ResourceSlot::Parts, path: c"enemy\\dt_base\\em013_05_dtbparts" },
    Resource { slot: ResourceSlot::Commands, path: c"enemy\\cmd_tbl\\em013_05_cmdtbl" },
    Resource { slot: ResourceSlot::AreaLink, path: c"enemy\\area_link\\em013_05" },
    Resource { slot: ResourceSlot::AreaEat, path: c"enemy\\area_eat\\em013_05" },
    Resource { slot: ResourceSlot::MapInfo, path: c"enemy\\map_info\\em013_05" },
    Resource { slot: ResourceSlot::AreaSelect, path: c"enemy\\area_select\\em013_05" },
    Resource { slot: ResourceSlot::AreaPatrol, path: c"enemy\\area_patrol\\em013_05" },
    Resource { slot: ResourceSlot::Carve0, path: c"enemy\\hagi\\hagi_s0_em013_05" },
    Resource { slot: ResourceSlot::Carve1, path: c"enemy\\hagi\\hagi_s1_em013_05" },
    Resource { slot: ResourceSlot::Carve2, path: c"enemy\\hagi\\hagi_s2_em013_05" },
    Resource { slot: ResourceSlot::Carve3, path: c"enemy\\hagi\\hagi_s3_em013_05" },
    Resource { slot: ResourceSlot::Carve4, path: c"enemy\\hagi\\hagi_s4_em013_05" },
];
static PART0: [Entry;3]=[Entry {chance:80,count:1,item:6056},Entry {chance:4,count:1,item:6060},Entry {chance:16,count:2,item:6052}];
static PART1: [Entry;3]=[Entry {chance:70,count:1,item:6059},Entry {chance:25,count:1,item:6058},Entry {chance:5,count:1,item:6060}];
static PART2: [Entry;2]=[Entry {chance:70,count:1,item:6055},Entry {chance:30,count:1,item:6054}];
static PART3: [Entry;3]=[Entry {chance:70,count:1,item:6057},Entry {chance:5,count:3,item:442},Entry {chance:25,count:1,item:6058}];
pub(super) static BREAKS: [Group;4]=[Group {condition:20,count:3,entries:PART0.as_ptr()},Group {condition:30,count:3,entries:PART1.as_ptr()},Group {condition:40,count:2,entries:PART2.as_ptr()},Group {condition:50,count:3,entries:PART3.as_ptr()}];
