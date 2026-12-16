use mhgu_sdk::{
    combat::collision::HitShape,
    monster::{context::MonsterContext,world::{WorldCapsuleSweep,WorldShellAttack}},
    particle::{self,Anchor,Bank}
};
use core::sync::atomic::{AtomicBool,Ordering};
static HDS:&[u8;392]=include_bytes!("pillars.hds");
const fn routes()->[u8;24]{
    let ids=[3203u16,3204,3208,3209,3223,3230];
    let mut data=[0u8;24];let mut i=0;
    while i<6{data[4*i]=ids[i] as u8;data[4*i+1]=(ids[i]>>8) as u8;data[4*i+2]=1;i+=1;}
    data
}
static BANK:Bank=Bank::new(c"effect\\pel\\oroshi\\ice",&routes());
static BOUND:AtomicBool=AtomicBool::new(false);
static ERROR:AtomicBool=AtomicBool::new(false);
static PREVIEW_ACCEPTED:AtomicBool=AtomicBool::new(false);
static MAIN_ACCEPTED:AtomicBool=AtomicBool::new(false);
unsafe extern "C"{fn oroshi_released(unit:u32);}
extern "C" fn release(unit:u32){unsafe{oroshi_released(unit)}}
pub fn prepare(){
    if !BOUND.load(Ordering::Relaxed){
        BOUND.store(particle::observe_release(release),Ordering::Relaxed);
    }
    unsafe{BANK.preload()}
}
fn report(message:&str){
    if !ERROR.swap(true,Ordering::Relaxed){forge::log::prelude::error!("Oroshi: {message}");}
}
#[unsafe(no_mangle)]
unsafe extern "C" fn ice_floor(actor:u32,point:&mut [f32;3])->u32{
    let Some(ctx)=(unsafe{MonsterContext::from_raw(actor)}) else{return 0};
    let [x,y,z]=*point;
    // The SDK passes identical current and previous positions to 18192C.
    // GU 181D94 adds 100 to its floor selection ceiling. The old Kirin
    // query used a 150-unit allowance with no previous position.
    let Some(floor)=ctx.character().floor_at([x,y+50.,z]) else{return 0};
    // Shell01 sh000..004 all have a 2500-unit lower search limit.
    if floor < y-2500. {return 0}
    point[1]=floor;
    1
}
#[unsafe(no_mangle)]
unsafe extern "C" fn ice_effect(actor:u32,id:u32,pos:&[f32;3],yaw:u32)->u32{
    if !BOUND.load(Ordering::Relaxed){report("release observer unavailable");return 0}
    let route=match id{3203=>0,3204=>1,3208=>2,3209=>3,3223=>4,3230=>5,_=>return 0};
    let anchor=if id==3223{
        let Some(parent)=(unsafe{mhgu_sdk::character::Character::from_raw(actor)}).and_then(mhgu_sdk::character::Character::particle_parent) else{return 0};
        Anchor::Joint{parent,joint:2,offset:None}
    }else{
        // 4U 7EE074 and C84E30 supply the shell rotation as well as position.
        Anchor::World(*pos,yaw as u16)
    };
    let mut result=0;
    unsafe{BANK.emit_tracked(route,anchor,|u|result=u)}
    if result==0{report("PEL selector unavailable")}
    else {
        // Only the first accepted preview and main per process, on the game thread.
        let first=match id {
            3204|3230=>!PREVIEW_ACCEPTED.swap(true,Ordering::Relaxed),
            3203=>!MAIN_ACCEPTED.swap(true,Ordering::Relaxed),
            _=>false,
        };
        if first {
            let [x,y,z]=pos.map(|value|value as i32);
            let owner_y=unsafe{MonsterContext::from_raw(actor)}.map(|c|c.simulation_position()[1] as i32);
            forge::log::prelude::info!("Oroshi: PEL {id} unit={result:#x} world=({x},{y},{z}) owner_y={owner_y:?}");
        }
    }
    result
}
#[unsafe(no_mangle)]
unsafe extern "C" fn ice_stop(unit:u32){if unit!=0{unsafe{particle::stop_unit(unit)}}}
#[unsafe(no_mangle)]
unsafe extern "C" fn ice_cancel(actor:u32,id:u32){
    if id!=0 && let Some(ctx)=unsafe{MonsterContext::from_raw(actor)}{ctx.cancel_world_attack(id);}
}
#[unsafe(no_mangle)]
unsafe extern "C" fn ice_contact(actor:u32,id:u32)->i32{
    unsafe{MonsterContext::from_raw(actor)}.and_then(|ctx|ctx.world_attack_contact(id)).map_or(-1,i32::from)
}
#[unsafe(no_mangle)]
unsafe extern "C" fn ice_submit(actor:u32,existing:u32,index:u32,point:&[f32;3],end:&[f32;3])->u32{
    let Some(ctx)=(unsafe{MonsterContext::from_raw(actor)}) else{return 0};
    if !ctx.locally_owned()||ctx.health().0==0{return 0}
    let n=index as usize*56;
    let row:[u8;56]=HDS[n..n+56].try_into().unwrap();
    let group=match index{3=>0,5=>1,_=>row[25]};
    let count=if group==0{2}else{1};
    let id=if existing!=0{existing}else{
        let Some(shape)=(unsafe{HitShape::load(c"shell\\em\\em011_01_shell01\\em011_01_01_hitsize")})else{
            report("Shell01 HTS unavailable");return 0
        };
        let attack=WorldShellAttack{row,hts:shape.as_raw(),group,targets:31,monster_reaction:255};
        let Some(id)=(unsafe{ctx.spawn_world_shell_group(&attack,count,u16::MAX)})else{
            report("MWS1 group creation rejected");return 0
        };
        id
    };
    let power=u16::from_le_bytes([row[4],row[5]]);
    let radius=match group {0=>260.,1=>540.,2=>160.,3=>200.,4=>280.,_=>return 0};
    let sphere=WorldCapsuleSweep{previous:*end,current:*point,radius,
        duration:1.,power,amount:u16::from(row[24]),status_flags:u32::from_le_bytes(row[16..20].try_into().unwrap())};
    let mut shapes=[sphere;2];
    if group==0{shapes[0].radius=180.;shapes[0].previous[1]+=450.;}
    if group==2{shapes[0].previous[1]+=200.;}
    if ctx.sweep_world_group(id,&shapes[..count as usize]){id}
    else{ctx.cancel_world_attack(id);report("MWS1 submission rejected");0}
}
