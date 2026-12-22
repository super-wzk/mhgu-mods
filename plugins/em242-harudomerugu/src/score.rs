//! 818F91F6 -> 82596244 (em140, 640). The SDK owns selection and fades.
use super::{MonsterContext,port};
use mhgu_sdk::sound::bgm;
use core::sync::atomic::{AtomicU32,Ordering};
static OWNER:AtomicU32=AtomicU32::new(0);

extern "C" fn select(_:u16)->u32 {
    if OWNER.load(Ordering::Relaxed)==0 {bgm::NO_OVERRIDE}else{640}
}
pub fn register(){
    if !bgm::register(port::SPECIES,c"sound\\bgm\\em\\bgm_em242_00",select){
        forge::log::prelude::error!("em242 BBG1 registration failed");
    }
}
pub fn clear(actor:u32){
    let _=OWNER.compare_exchange(actor,0,Ordering::Relaxed,Ordering::Relaxed);
}
pub fn update(ctx:&MonsterContext<'_>,slain:bool){
    // GU supplies the active combat candidate. Do not claim another zone,
    // quest-clear, or an unregistered species' bank.
    if !slain && ctx.health().0>0 && ctx.in_active_area() && matches!(ctx.character().area(),2|3){
        OWNER.store(ctx.actor_address(),Ordering::Relaxed);
    } else {clear(ctx.actor_address());}
}
