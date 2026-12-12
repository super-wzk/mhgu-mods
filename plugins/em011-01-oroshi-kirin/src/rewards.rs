use mhgu_sdk::monster::{MonsterKind,rewards::{self,Entry,Group}};
static R4_0:&[Entry]=&[Entry{chance:100,count:1,item:6051}];
fn rank4()->i32{unsafe{rewards::register(MonsterKind(0x10b),4,&[Group{condition:20,count:1,entries:R4_0.as_ptr()}])}}
pub fn register()->i32{rank4()}
