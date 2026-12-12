use mhgu_sdk::monster::{MonsterKind,rewards::{self,Entry,Group}};
static R4_0:&[Entry]=&[Entry{chance:72,count:1,item:6046},Entry{chance:20,count:1,item:6046},Entry{chance:5,count:1,item:6048},Entry{chance:3,count:1,item:6048}];
static R4_1:&[Entry]=&[Entry{chance:57,count:1,item:6047},Entry{chance:18,count:2,item:6047},Entry{chance:10,count:2,item:6047},Entry{chance:15,count:2,item:6043}];
static R4_2:&[Entry]=&[Entry{chance:78,count:1,item:6045},Entry{chance:8,count:2,item:6045},Entry{chance:10,count:1,item:6044},Entry{chance:4,count:2,item:6044}];
fn rank4()->i32{unsafe{rewards::register(MonsterKind(0x248),4,&[Group{condition:20,count:4,entries:R4_0.as_ptr()},Group{condition:30,count:4,entries:R4_1.as_ptr()},Group{condition:40,count:4,entries:R4_2.as_ptr()}])}}
pub fn register()->i32{rank4()}
