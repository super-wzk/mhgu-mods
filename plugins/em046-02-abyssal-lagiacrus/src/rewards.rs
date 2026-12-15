//! Conditions and odds from the 002 BUI rows for \`abyssal_lagiacrus.bin\`.
use mhgu_sdk::monster::rewards::{self, Entry, Group};

const fn item(chance: u8, count: u8, item: u16) -> Entry {
    Entry { chance, count, item }
}

static HEAD: [Entry; 3] = [item(62, 1, 6028), item(35, 1, 6025), item(3, 1, 6029)];
static CHEST: [Entry; 2] = [item(72, 1, 887), item(28, 1, 6025)];
static BACK: [Entry; 3] = [item(27, 1, 6025), item(55, 1, 6026), item(18, 2, 6026)];
static CLAWS: [Entry; 2] = [item(75, 1, 6027), item(25, 1, 6025)];

static GROUPS: [Group<'static>; 4] = [
    Group::new(20, &HEAD), Group::new(30, &CHEST), Group::new(40, &BACK), Group::new(50, &CLAWS),
];

pub fn register() -> bool {
    rewards::register(super::ABYSSAL, 4, &GROUPS).is_ok()
}
