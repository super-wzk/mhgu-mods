use mhgu_sdk::monster::{
    MonsterKind,
    rewards::{self, Entry, Error, Group},
};

const HEAD_BREAK: [Entry; 6] = [
    Entry { chance: 70, count: 1, item: 6103 },
    Entry { chance: 9, count: 1, item: 6103 },
    Entry { chance: 8, count: 2, item: 443 },
    Entry { chance: 4, count: 1, item: 6105 },
    Entry { chance: 5, count: 1, item: 444 },
    Entry { chance: 4, count: 1, item: 6105 },
];

const WING_BREAK: [Entry; 3] = [
    Entry { chance: 60, count: 1, item: 6102 },
    Entry { chance: 30, count: 1, item: 6104 },
    Entry { chance: 10, count: 2, item: 6104 },
];

const GROUPS: [Group<'static>; 2] = [
    Group::new(rewards::CONDITION_PART_BREAK_1, &HEAD_BREAK),
    Group::new(rewards::CONDITION_PART_BREAK_2, &WING_BREAK),
];

pub fn register() -> Result<(), Error> {
    rewards::register(MonsterKind(0x218), 4, &GROUPS)
}
