use mhgu_sdk::monster::{MonsterKind,rewards::{self,Entry,Group}};
static R4_0:&[Entry]=&[Entry{chance:72,count:1,item:6046},Entry{chance:20,count:1,item:6046},Entry{chance:5,count:1,item:6048},Entry{chance:3,count:1,item:6048}];
static R4_1:&[Entry]=&[Entry{chance:57,count:1,item:6047},Entry{chance:18,count:2,item:6047},Entry{chance:10,count:2,item:6047},Entry{chance:15,count:2,item:6043}];
static R4_2:&[Entry]=&[Entry{chance:78,count:1,item:6045},Entry{chance:8,count:2,item:6045},Entry{chance:10,count:1,item:6044},Entry{chance:4,count:2,item:6044}];
pub fn register() -> Result<(), rewards::Error> {
    rewards::register(MonsterKind(0x248), 4, &[
        Group::new(20, R4_0), Group::new(30, R4_1), Group::new(40, R4_2),
    ])
}
