// Generated from released BUI4, with only material IDs remapped.
use mhgu_sdk::monster::{MonsterKind,rewards::{self,Entry,Group}};
static ENTRIES_0: &[Entry]=&[Entry{chance:35,count:1,item:6001},Entry{chance:24,count:1,item:6000},Entry{chance:23,count:1,item:6003},Entry{chance:13,count:1,item:1124},Entry{chance:3,count:1,item:1135},Entry{chance:2,count:1,item:6005}];
static ENTRIES_1: &[Entry]=&[Entry{chance:64,count:2,item:6002},Entry{chance:24,count:1,item:6002},Entry{chance:12,count:1,item:6001}];
static ENTRIES_2: &[Entry]=&[Entry{chance:25,count:2,item:6000},Entry{chance:68,count:2,item:6003},Entry{chance:4,count:1,item:1135},Entry{chance:3,count:1,item:6005}];
static ENTRIES_3: &[Entry]=&[Entry{chance:65,count:2,item:6004},Entry{chance:17,count:1,item:6001},Entry{chance:8,count:2,item:1134},Entry{chance:10,count:1,item:1124}];
pub fn register()->i32 { unsafe { rewards::register(MonsterKind(0x225),4,&[
Group{condition:10,count:6,entries:ENTRIES_0.as_ptr()},
Group{condition:20,count:3,entries:ENTRIES_1.as_ptr()},
Group{condition:30,count:4,entries:ENTRIES_2.as_ptr()},
Group{condition:40,count:4,entries:ENTRIES_3.as_ptr()},
]) } }
