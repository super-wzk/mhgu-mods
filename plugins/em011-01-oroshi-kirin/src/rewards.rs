use mhgu_sdk::monster::{MonsterKind,rewards::{self,Entry,Group}};
static R4_0:&[Entry]=&[Entry{chance:100,count:1,item:6051}];
pub fn register() -> i32 {
    rewards::register(MonsterKind(0x10b), 4, &[Group::new(20, R4_0)]).map_or(-1, |_| 0)
}
