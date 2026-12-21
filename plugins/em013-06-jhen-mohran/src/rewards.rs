#[path = "dahren_rewards.rs"]
mod dahren;
use mhgu_sdk::monster::{
    MonsterKind,
    rewards::{self, Entry, Group},
};

static R4_0: &[Entry] = &[
    Entry { chance: 10, count: 2, item: 6123 },
    Entry { chance: 70, count: 1, item: 6123 },
    Entry { chance: 10, count: 2, item: 6129 },
    Entry { chance: 6, count: 1, item: 6125 },
    Entry { chance: 4, count: 1, item: 6124 },
];
static R4_1: &[Entry] = &[
    Entry { chance: 43, count: 1, item: 6120 },
    Entry { chance: 8, count: 1, item: 6127 },
    Entry { chance: 20, count: 1, item: 6121 },
    Entry { chance: 15, count: 2, item: 442 },
    Entry { chance: 14, count: 1, item: 6130 },
];
static R4_2: &[Entry] = &[
    Entry { chance: 65, count: 1, item: 6122 },
    Entry { chance: 10, count: 2, item: 6128 },
    Entry { chance: 15, count: 1, item: 6121 },
    Entry { chance: 10, count: 2, item: 442 },
];
static H4_0: &[Entry] = &[
    Entry { chance: 10, count: 2, item: 6123 },
    Entry { chance: 70, count: 1, item: 6123 },
    Entry { chance: 10, count: 1, item: 6135 },
    Entry { chance: 6, count: 1, item: 6125 },
    Entry { chance: 4, count: 1, item: 6124 },
];
static H4_1: &[Entry] = &[
    Entry { chance: 43, count: 1, item: 6133 },
    Entry { chance: 15, count: 1, item: 6135 },
    Entry { chance: 20, count: 1, item: 6132 },
    Entry { chance: 12, count: 2, item: 442 },
    Entry { chance: 10, count: 1, item: 6130 },
];
static H4_2: &[Entry] = &[
    Entry { chance: 65, count: 1, item: 6134 },
    Entry { chance: 25, count: 1, item: 6132 },
    Entry { chance: 10, count: 2, item: 442 },
];

fn err_code(e: rewards::Error) -> i32 {
    match e {
        rewards::Error::ServiceUnavailable => -1,
        rewards::Error::Occupied => -2,
        rewards::Error::InvalidDefinition => -3,
    }
}

pub fn register() -> i32 {
    if let Err(e) = rewards::register(
        super::KIND,
        4,
        &[
            Group::new(20, R4_0),
            Group::new(30, R4_1),
            Group::new(40, R4_2),
        ],
    ) {
        return err_code(e);
    }
    0
}

pub fn register_hallowed() -> i32 {
    if let Err(e) = rewards::register(
        super::HALLOWED_KIND,
        4,
        &[
            Group::new(20, H4_0),
            Group::new(30, H4_1),
            Group::new(40, H4_2),
        ],
    ) {
        return err_code(e);
    }
    0
}

pub fn register_dahren() -> i32 {
    if let Err(e) = rewards::register(
        MonsterKind(0x080d),
        4,
        &[
            Group::new(20, dahren::G0),
            Group::new(30, dahren::G1),
            Group::new(40, dahren::G2),
            Group::new(50, dahren::G3),
        ],
    ) {
        return err_code(e);
    }
    0
}
