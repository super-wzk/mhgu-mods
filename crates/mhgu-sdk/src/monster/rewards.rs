//! Opt-in GU capture and part-break reward rows, indexed by packed species and rank.
use super::MonsterKind;
#[repr(C)]
#[derive(Clone, Copy)]
pub struct Entry { pub chance: u8, pub count: u8, pub item: u16 }
#[repr(C)]
pub struct Group { pub condition: u8, pub count: u8, pub entries: *const Entry }
unsafe impl Sync for Group {}
#[repr(C)]
pub struct Registration { pub species: MonsterKind, pub rank: u8, pub count: u8, pub groups: *const Group }
#[repr(C)]
pub struct Service { pub register: unsafe extern "C" fn(*const Registration) -> i32 }
const SERVICE: crate::service::Endpoint<Service> =
    crate::service::Endpoint::new(c"mhgu::MonsterRewards", *b"MRW1");
/// Registration copies all groups. GU's own reward consumer selects entries.
/// # Safety
/// Every group's pointer must refer to `count` readable entries for this call.
pub unsafe fn register(species: MonsterKind, rank: u8, groups: &[Group]) -> i32 {
    if groups.len() > 18 { return 2; }
    let reg = Registration { species, rank, count: groups.len() as u8, groups: groups.as_ptr() };
    unsafe { SERVICE.find_on_game_thread().map_or(2, |s| (s.register)(&reg)) }
}
#[doc(hidden)]
pub unsafe fn publish(api: &'static Service) -> bool { unsafe { SERVICE.publish(api) } }
