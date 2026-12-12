use mhgu_sdk::monster::{MonsterKind,rewards::{self,Entry,Group}};
static R2_0:&[Entry]=&[Entry{chance:39,count:1,item:6401},Entry{chance:28,count:1,item:6403},Entry{chance:20,count:1,item:6400},Entry{chance:10,count:1,item:6404},Entry{chance:3,count:1,item:6405}];
static R2_1:&[Entry]=&[Entry{chance:57,count:1,item:6403},Entry{chance:28,count:1,item:6401},Entry{chance:12,count:1,item:1390},Entry{chance:3,count:1,item:6405}];
static R2_2:&[Entry]=&[Entry{chance:100,count:1,item:6402}];
fn rank2()->i32{unsafe{rewards::register(MonsterKind(0x220),2,&[Group{condition:10,count:5,entries:R2_0.as_ptr()},Group{condition:20,count:4,entries:R2_1.as_ptr()},Group{condition:30,count:1,entries:R2_2.as_ptr()}])}}
static R4_0:&[Entry]=&[Entry{chance:39,count:1,item:6407},Entry{chance:28,count:1,item:6408},Entry{chance:20,count:1,item:6406},Entry{chance:10,count:1,item:6410},Entry{chance:3,count:1,item:6411}];
static R4_1:&[Entry]=&[Entry{chance:60,count:1,item:6408},Entry{chance:33,count:1,item:6407},Entry{chance:4,count:1,item:1391},Entry{chance:3,count:1,item:6411}];
static R4_2:&[Entry]=&[Entry{chance:100,count:1,item:6409}];
fn rank4()->i32{unsafe{rewards::register(MonsterKind(0x220),4,&[Group{condition:10,count:5,entries:R4_0.as_ptr()},Group{condition:20,count:4,entries:R4_1.as_ptr()},Group{condition:30,count:1,entries:R4_2.as_ptr()}])}}
pub fn register()->i32{rank2() | rank4()}
