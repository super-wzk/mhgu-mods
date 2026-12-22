//! Private Test-005 observer. SDK contact, then local hunter snapshot.
//! No settle/recoil detour. A snapshot is not the native function result.
use alloc::vec::Vec;
use mhgu_sdk::{combat::collision::hurt::MonsterSpawn, hunter::Hunter,
    monster::{context::MonsterContext,hit::HunterHit},sync::Shared};
#[derive(Clone,Copy)]
struct Source { handle:u32,serial:u16,row:u16,world:bool }
#[derive(Clone,Copy)]
struct Sample {hp:i16,act:(u16,u16),motion:u16,frame:i32}
fn sample(h:Hunter<'_>)->Sample {
    Sample {hp:unsafe{*((h.actor_address()+5078) as *const i16)},act:h.current_action(),
        motion:h.character().packed_motion(),frame:h.character().motion_frame().frame as i32}
}
struct Pending { actor:u32, source:Source, cursor:u8, old:Sample, age:f32, queued:u8, clip:u16 }
struct Watch {
    owner:Option<(u32,MonsterSpawn)>, live:Vec<Source>, pending:Option<Pending>, counts:[u8;6],
}
static WATCH:Shared<Watch>=Shared::new(Watch{owner:None,live:Vec::new(),pending:None,counts:[0;6]});
pub fn reset(){
    WATCH.with(|s|{s.owner=None;s.live.clear();s.pending=None;s.counts=[0;6];});
}
// 168BE8 -> 16B920 stores and returns the same u16. Only sample immediately
// after a successful SDK allocation, never infer a pointer from an SDK handle.
pub fn serial()->Option<u16>{
    let pool=unsafe{*((forge::mem::text_addr()+0x1857830) as *const u32)};
    (pool!=0).then(||unsafe{core::ptr::read_volatile((pool+8236) as *const u16)})
}
pub fn remember(ctx:&MonsterContext<'_>,handle:u32,row:u16,world:bool,serial:u16) {
    let id=(ctx.actor_address(),ctx.spawn());
    WATCH.with(|s|{
        if s.owner!=Some(id) {s.live.clear();s.pending=None;s.owner=Some(id);}
        s.live.push(Source{handle,row,world,serial});
    });
}
pub fn attached(ctx:&mut MonsterContext<'_>,row:u16,elapsed:f32)->Option<u32>{
    let handle=ctx.spawn_attached_attack_with_handle(row,elapsed)?;
    if let Some(n)=serial(){remember(ctx,handle,row,false,n);}
    Some(handle)
}
pub fn cancel(ctx:&MonsterContext<'_>,handle:u32){
    WATCH.with(|s|s.live.retain(|v|v.handle!=handle));
    ctx.cancel_world_attack(handle);
}
fn ledger(h:u32)->(u8,Option<u16>,bool){
    unsafe {
        let c=*((h+12776) as *const u8);
        let n=(c<20).then(||*((h+12778+2*((u32::from(c)+19)%20)) as *const u16));
        (c,n,*((h+12768) as *const u8)!=0)
    }
}
pub fn contact(ctx:&MonsterContext<'_>,hit:&HunterHit<'_>){
    let actor=hit.hunter().actor_address();
    if !unsafe{Hunter::local()}.is_some_and(|h|h.actor_address()==actor && h.area()==1){return;}
    let id=(ctx.actor_address(),ctx.spawn());
    let serial=hit.hit_serial();
    let (cursor,n,pending)=ledger(actor);
    WATCH.with(|s|{
        s.pending=None;
        if !pending || n!=Some(serial) || s.owner!=Some(id){return;}
        let mut it=s.live.iter().filter(|v|v.serial==serial);
        let Some(&source)=it.next() else{return;};
        if it.next().is_some(){return;}
        let k=if source.world && source.row==crate::port::ATTACK_SDT_15.0 {3}
            else if source.world && source.row==crate::port::ATTACK_SDT_13.0 {4}
            else if !source.world && source.row==crate::port::ATTACK_SDT_39.0 {5}
            else if source.world {2} else if source.row==crate::port::ATTACK_SDT_90.0 {0}else{1};
        if s.counts[k]>=4{return;}
        s.counts[k]+=1;
        if k==5 {forge::log::prelude::info!("em240 return sdt=39 serial={} mot={} key={} actor={:?} hunter={:?}",
            serial,ctx.character().packed_motion(),ctx.character().motion_frame().frame as i32,
            ctx.simulation_position().map(|v|v as i32),hit.hunter_position().map(|v|v as i32));}
        s.pending=Some(Pending{actor,source,cursor,old:sample(hit.hunter()),age:0.,
            queued:hit.reaction(),clip:ctx.character().packed_motion()});
    });
}
pub fn update(ctx:&MonsterContext<'_>){
    let Some(mut p)=WATCH.with(|s|s.pending.take()) else{return;};
    let Some(h)=(unsafe{Hunter::local()}) else{return;};
    if !ctx.in_active_area() || !h.is_quest() || h.area()!=1 || h.actor_address()!=p.actor
        || !WATCH.with(|s|s.owner==Some((ctx.actor_address(),ctx.spawn()))) {return;}
    let (c,n,waiting)=ledger(p.actor);
    if c!=p.cursor || n!=Some(p.source.serial){return;}
    let dt=h.character().scene_frames();
    if !dt.is_finite() || dt<0. {return;}
    p.age+=dt;
    // FHT source interval is two GU frames. Never advance any gameplay clock here.
    if p.age<2. || (waiting && p.age<12.) {WATCH.with(|s|s.pending=Some(p));return;}
    let a=p.old;let b=sample(h);
    forge::log::prelude::info!("em240 readback world={} hde={} serial={} mot={} queued={} pending={} dt={} hp={}->{} action={:?}->{:?} layer={}:{}->{}:{}",
        p.source.world,p.source.row,p.source.serial,p.clip,p.queued,waiting,p.age as u32,
        a.hp,b.hp,a.act,b.act,a.motion,a.frame,b.motion,b.frame);
}
