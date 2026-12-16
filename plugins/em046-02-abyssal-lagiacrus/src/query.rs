//! Keep the SDK's species-specific EMC dispatcher at CommonLarge slot 133.
use mhgu_sdk::monster::context::MonsterContext;

unsafe extern "C" {
    fn ab_emc_query(actor: u32, selector: u32) -> i32;
    fn ce_emc_query(actor: u32, selector: u32) -> i32;
    fn dire_emc_query(actor: u32, selector: u32) -> i32;
}

pub(super) extern "C" fn abyssal(ctx: &MonsterContext<'_>, selector: u8) -> i32 {
    unsafe { ab_emc_query(ctx.actor_address(), selector.into()) }
}

pub(super) extern "C" fn ceadeus(ctx: &MonsterContext<'_>, selector: u8) -> i32 {
    unsafe { ce_emc_query(ctx.actor_address(), selector.into()) }
}

pub(super) extern "C" fn dire(ctx: &MonsterContext<'_>, selector: u8) -> i32 {
    unsafe { dire_emc_query(ctx.actor_address(), selector.into()) }
}
