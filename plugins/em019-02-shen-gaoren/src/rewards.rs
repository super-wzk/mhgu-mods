//! Reward groups from 002 BUI2/BUI4, with SDK item IDs.
use mhgu_sdk::monster::rewards::{self, Entry, Group};

static RANK_2_GROUP_20: [Entry; 3] = [
    Entry { chance: 35, count: 2, item: 418 },
    Entry { chance: 40, count: 1, item: 1649 },
    Entry { chance: 25, count: 1, item: 1650 },
];
static RANK_2_GROUP_30: [Entry; 3] = [
    Entry { chance: 7, count: 1, item: 6013 },
    Entry { chance: 53, count: 1, item: 6014 },
    Entry { chance: 40, count: 2, item: 6014 },
];
static RANK_2: [Group; 2] = [
    Group { condition: 20, count: 3, entries: RANK_2_GROUP_20.as_ptr() },
    Group { condition: 30, count: 3, entries: RANK_2_GROUP_30.as_ptr() },
];

static RANK_4_GROUP_20: [Entry; 4] = [
    Entry { chance: 45, count: 2, item: 419 },
    Entry { chance: 35, count: 1, item: 1649 },
    Entry { chance: 5, count: 1, item: 6009 },
    Entry { chance: 15, count: 1, item: 1648 },
];
static RANK_4_GROUP_30: [Entry; 3] = [
    Entry { chance: 7, count: 2, item: 6014 },
    Entry { chance: 83, count: 1, item: 6015 },
    Entry { chance: 10, count: 2, item: 6015 },
];
static RANK_4: [Group; 2] = [
    Group { condition: 20, count: 4, entries: RANK_4_GROUP_20.as_ptr() },
    Group { condition: 30, count: 3, entries: RANK_4_GROUP_30.as_ptr() },
];

pub fn register() -> bool {
    unsafe {
        rewards::register(super::SHEN, 2, &RANK_2) == 0
            && rewards::register(super::SHEN, 4, &RANK_4) == 0
    }
}
