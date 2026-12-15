use mhgu_sdk::monster::{MonsterKind,rewards::{self,Entry,Group}};
static R2_0:&[Entry]=&[Entry{chance:39,count:1,item:6401},Entry{chance:28,count:1,item:6403},Entry{chance:20,count:1,item:6400},Entry{chance:10,count:1,item:6404},Entry{chance:3,count:1,item:6405}];
static R2_1:&[Entry]=&[Entry{chance:57,count:1,item:6403},Entry{chance:28,count:1,item:6401},Entry{chance:12,count:1,item:1390},Entry{chance:3,count:1,item:6405}];
static R2_2:&[Entry]=&[Entry{chance:100,count:1,item:6402}];
fn rank2()->i32{rewards::register(MonsterKind(0x220),2,&[Group::new(10, R2_0),Group::new(20, R2_1),Group::new(30, R2_2)]).map_or(-1, |_| 0)}
static R4_0:&[Entry]=&[Entry{chance:39,count:1,item:6407},Entry{chance:28,count:1,item:6408},Entry{chance:20,count:1,item:6406},Entry{chance:10,count:1,item:6410},Entry{chance:3,count:1,item:6411}];
static R4_1:&[Entry]=&[Entry{chance:60,count:1,item:6408},Entry{chance:33,count:1,item:6407},Entry{chance:4,count:1,item:1391},Entry{chance:3,count:1,item:6411}];
static R4_2:&[Entry]=&[Entry{chance:100,count:1,item:6409}];
fn rank4()->i32{rewards::register(MonsterKind(0x220),4,&[Group::new(10, R4_0),Group::new(20, R4_1),Group::new(30, R4_2)]).map_or(-1, |_| 0)}
pub fn register()->i32{rank2() | rank4()}
