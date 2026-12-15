//! Keep the SDK's species-specific EMC dispatcher at CommonLarge slot 133.
use mhgu_sdk::monster::{MonsterKind, behavior, context::MonsterContext};

unsafe extern "C" {
    fn ab_emc_query(actor: u32, selector: u32) -> i32;
    fn ce_emc_query(actor: u32, selector: u32) -> i32;
    fn dire_emc_query(actor: u32, selector: u32) -> i32;
}

extern "C" fn abyssal(ctx: &MonsterContext<'_>, selector: u8) -> i32 {
    unsafe { ab_emc_query(ctx.actor_address(), selector.into()) }
}

extern "C" fn ceadeus(ctx: &MonsterContext<'_>, selector: u8) -> i32 {
    unsafe { ce_emc_query(ctx.actor_address(), selector.into()) }
}

extern "C" fn dire(ctx: &MonsterContext<'_>, selector: u8) -> i32 {
    unsafe { dire_emc_query(ctx.actor_address(), selector.into()) }
}

// SpeciesManager already registered these actors. Bind only the query service.
#[allow(deprecated)]
pub(super) fn bind(kind: MonsterKind) -> bool {
    let handler: behavior::EmcQueryFn = match kind.0 {
        0x022e => abyssal,
        0x043a | 0x053a => ceadeus,
        0x050d => dire,
        _ => return false,
    };
    if !behavior::register_emc_query(kind, handler) {
        forge::log::prelude::error!("water-content: EMC query registration failed {:#06x}", kind.0);
        return false;
    }
    true
}
