//! GU shell contacts owned by registered content. Flight and effects remain in the plugin.
use alloc::{boxed::Box, vec::Vec};
use core::{mem::transmute, sync::atomic::{AtomicBool, Ordering}};
use mhgu_sdk::{monster::{context::MonsterContext, projectile::*}, sync::Shared};

#[repr(C, align(16))]
struct Storage {
    shell: [u8; 0x15d0],
    row: [u8; 56],
}
struct Slot {
    storage: Box<Storage>,
    owner: u32,
    id: u32,
    generation: u32,
    hts: u32,
    group: u32,
    manager: u32,
    reaction: u8,
    submitted: bool,
    result: Option<u8>,
}
impl Slot {
    fn shell(&self) -> u32 { self.storage.shell.as_ptr() as u32 }
    fn attack(&self) -> u32 { self.shell() + 0x13a8 }
}
static PROVIDERS: Shared<Vec<Provider>> = Shared::new(Vec::new());
static SLOTS: Shared<Vec<Slot>> = Shared::new(Vec::new());
static SCANNING: AtomicBool = AtomicBool::new(false);
static INSTALLED: AtomicBool = AtomicBool::new(false);

fn base() -> u32 { forge::mem::text_addr() }
unsafe fn read<T: Copy>(addr: u32) -> T { unsafe { (addr as *const T).read_unaligned() } }
unsafe fn write<T>(addr: u32, value: T) { unsafe { (addr as *mut T).write_unaligned(value) } }
unsafe fn manager() -> u32 { unsafe { read(base() + 0x1857830) } }
unsafe fn linked(manager: u32, attack: u32) -> bool {
    let mut node: u32 = unsafe { read(manager + 0x2020) };
    while node != 0 {
        if node == attack { return true; }
        node = unsafe { read(node + 0x2c) };
    }
    false
}
unsafe fn disable(slot: &mut Slot) {
    unsafe { write(slot.attack() + 5, 0u8) };
    slot.submitted = false;
}
unsafe fn retire(slot: &mut Slot, manager: u32) -> bool {
    unsafe { disable(slot) };
    if manager == 0 || slot.manager != manager || unsafe { linked(manager, slot.attack()) } {
        return false;
    }
    let destroy: unsafe extern "C" fn(u32) = unsafe { transmute((base() + 0x43b488) as usize) };
    unsafe { destroy(slot.shell()) };
    true
}
unsafe fn create(owner: u32, manager: u32, q: &Sweep) -> Slot {
    let storage = Box::new(Storage { shell: [0; 0x15d0], row: q.row });
    let slot = Slot { storage, owner, id: q.id, generation: q.generation,
        hts: q.hts, group: q.group, manager, reaction: q.monster_reaction as u8,
        submitted: false, result: None };
    let construct: unsafe extern "C" fn(u32) -> u32 = unsafe { transmute((base() + 0x43b3f8) as usize) };
    let init: unsafe extern "C" fn(u32,u32,u32,u32,u32,u32,u32,u32) =
        unsafe { transmute((base() + 0x168e98) as usize) };
    unsafe {
        construct(slot.shell());
        init(slot.attack(), 2, slot.shell(), slot.storage.row.as_ptr() as u32,
            q.hts, q.group, q.targets, 2);
        write(slot.attack() + 0x6e, 1u8);
        write(slot.attack() + 0x70, owner);
        write(slot.attack() + 5, 0u8);
    }
    slot
}
unsafe fn valid(q: &Sweep) -> bool {
    if q.id == 0 || q.generation == 0 || q.area > 13 || q.hts == 0
        || q.monster_reaction > 255 || q.delay > 0. || q.duration <= 0.
        || !q.delay.is_finite() || !q.duration.is_finite()
        || !q.scale.is_finite() || q.scale <= 0.
        || !q.previous.iter().chain(&q.current).all(|v| v.is_finite())
        || q.power > 32767 || q.amount > 32767 { return false; }
    // GU's swept anchor is a shell-history shape. Other HTS types use world::WorldAttack.
    let table: u32 = unsafe { read(q.hts + 0x68) };
    let header: u32 = unsafe { read(q.hts + 0x64) };
    if header == 0 { return false; }
    let num: u32 = unsafe { read(header + 8) };
    if table == 0 || q.group >= num { return false; }
    let group: u32 = unsafe { read(table + q.group * 4) };
    if group == 0 || unsafe { read::<u32>(group + 4) } != 1 { return false; }
    let entries: u32 = unsafe { read(group + 8) };
    entries != 0 && {
        let shape: u32 = unsafe { read(entries) };
        shape != 0 && unsafe { read::<u16>(shape) } == 1001
    }
}
unsafe extern "C" fn submit(owner: u32, raw: *const Sweep, count: usize) -> bool {
    if !SCANNING.load(Ordering::Acquire) || count > 64 || raw.is_null() { return false; }
    let Some(ctx) = (unsafe { MonsterContext::from_raw(owner) }) else { return false; };
    if !PROVIDERS.with(|p| p.iter().any(|p| p.species == ctx.kind())) { return false; }
    let batch = unsafe { core::slice::from_raw_parts(raw, count) };
    let manager = unsafe { manager() };
    if manager == 0 || batch.iter().enumerate().any(|(i,q)| {
        !unsafe { valid(q) } || batch[..i].iter().any(|p| p.id == q.id)
    }) { return false; }
    let used: u32 = unsafe { read(manager + 0x2830) };
    if used > 64 || count > (64 - used) as usize { return false; }
    SLOTS.with(|slots| unsafe {
        // Rebuild only contacts owned by this provider. The native list has already reset.
        if slots.iter().any(|s| s.owner == owner && (s.manager != manager || linked(manager,s.attack()))) {
            return false;
        }
        let mut i = 0;
        while i < slots.len() {
            if slots[i].owner == owner && !batch.iter().any(|q| {
                let s = &slots[i];
                s.id == q.id && s.generation == q.generation && s.hts == q.hts && s.group == q.group
            }) {
                if !retire(&mut slots[i], manager) { return false; }
                slots.swap_remove(i);
            } else { i += 1; }
        }
        let prepare: unsafe extern "C" fn(u32) -> u32 = transmute((base() + 0x1696fc) as usize);
        let enqueue: unsafe extern "C" fn(u32) = transmute((base() + 0x1696e4) as usize);
        for q in batch {
            let idx = slots.iter().position(|s|s.owner == owner && s.id == q.id && s.generation == q.generation);
            let index = idx.unwrap_or_else(|| { slots.push(create(owner,manager,q)); slots.len()-1 });
            let s = &mut slots[index];
            s.reaction = q.monster_reaction as u8;
            s.result = None;
            let a = s.attack();
            write(s.shell()+0x40,q.current);
            write(s.shell()+0x1000,q.previous);
            write(s.shell()+0x1054,q.area as u8);
            write(a+7,q.area as u8);
            write(a+0x14,q.scale);
            write(a+0x38,q.power);
            write(a+0x50,q.amount);
            write(a+0x48,q.flags);
            write(a+0x5c,q.delay);
            write(a+0x60,q.duration);
            write(a+6,255u8);
            write(a+5,1u8);
            let old: u32 = read(manager+0x2830);
            if prepare(a) != 1 || read::<u32>(manager+0x2830) != old+1 {
                for s in slots.iter_mut().filter(|s|s.owner == owner) { disable(s); }
                return false;
            }
            enqueue(a);
            s.submitted = true;
        }
        true
    })
}
extern "C" fn result(owner: u32,id: u32,generation: u32) -> i32 {
    SLOTS.with(|s| s.iter().find(|s|s.owner==owner && s.id==id && s.generation==generation)
        .and_then(|s|s.result).map_or(-1,i32::from))
}
extern "C" fn release(owner: u32) -> bool {
    SLOTS.with(|slots| unsafe {
        let mgr = manager();
        let mut i=0;
        while i<slots.len() {
            if slots[i].owner==owner && retire(&mut slots[i],mgr) { slots.swap_remove(i); }
            else { i+=1; }
        }
        !slots.iter().any(|s|s.owner==owner)
    })
}
pub fn before_scan(manager: u32) {
    if PROVIDERS.with(|p|p.is_empty()) { return; }
    SCANNING.store(true,Ordering::Release);
    let count = PROVIDERS.with(|p| p.len());
    for index in 0..count {
        let provider = PROVIDERS.with(|p| p[index]);
        (provider.before)(manager);
    }
    SCANNING.store(false,Ordering::Release);
}
pub fn after_scan(manager: u32) {
    if PROVIDERS.with(|p|p.is_empty()) { return; }
    SLOTS.with(|slots| for s in slots.iter_mut().filter(|s|s.submitted && s.manager==manager) {
        s.result=Some(unsafe { read(s.attack()+6) });
        unsafe { disable(s) };
    });
    let count = PROVIDERS.with(|p| p.len());
    for index in 0..count {
        let provider = PROVIDERS.with(|p| p[index]);
        (provider.after)(manager);
    }
}

// 172BF0 receives seven integer arguments. Only explicitly submitted shell contacts
// can select a different native monster-receiver reaction. GU hunter reactions stay intact.
#[forge::hook(offset = 0x172bf0)]
unsafe fn monster_receive(a0:u32,attack:u32,target:u32,a3:u32,a4:u32,a5:u32,a6:u32) -> u32 {
    let reaction = if target != 0 { SLOTS.with(|slots| slots.iter()
        .find(|s|s.submitted && s.attack()==attack && s.reaction!=255).map(|s|s.reaction)) } else { None };
    if let Some(reaction)=reaction {
        let old:u8=unsafe {read(attack+0x3a)};
        unsafe {write(attack+0x3a,reaction)};
        let ret=original!(a0,attack,target,a3,a4,a5,a6);
        unsafe {write(attack+0x3a,old)};
        ret
    } else { original!(a0,attack,target,a3,a4,a5,a6) }
}
unsafe extern "C" fn register(p:*const Provider) -> bool {
    if p.is_null() || !mhgu_sdk::service::on_game_thread() {return false;}
    let p=unsafe {*p};
    if !crate::species::registered(p.species) {return false;}
    if !PROVIDERS.with(|providers| {
        if providers.iter().any(|old|old.species==p.species) {return false;}
        providers.push(p);true
    }) {return false;}
    if !INSTALLED.swap(true,Ordering::AcqRel) { forge::install_hook!(base(),monster_receive); }
    true
}
static SERVICE: Service = Service {register,submit,result,release};
pub fn install() {unsafe {publish(&SERVICE);}}
