//! Monster-owned HDE contacts with an independent lifetime and world or animated HTS shapes.
use super::context::MonsterContext;
use crate::{
    combat::collision::{ContactPool, hurt::MonsterSpawn},
    memory::{Field, Object, entry, singleton},
    service,
    sync::Shared,
};
use alloc::vec::Vec;

const NAME: &core::ffi::CStr = c"mhgu::MonsterWorldAttack";
const MAGIC: u32 = u32::from_le_bytes(*b"MWA1");
#[repr(C)]
pub struct WorldAttack {
    pub row: u16,
    pub yaw: u16,
    pub position: [f32; 3],
    pub scale: f32,
    pub delay: f32,
    pub elapsed: f32,
    pub damage_flags: u32,
}
#[repr(C)]
struct Service {
    create: unsafe extern "C" fn(u32, &WorldAttack) -> u32,
    cancel: unsafe extern "C" fn(u32, u32),
    keep: unsafe extern "C" fn(u32, u32, &[f32; 3]),
}

// Separate service so older consumers/providers retain their MWA1 ABI.
const ATTACHED_NAME: &core::ffi::CStr = c"mhgu::MonsterAttachedAttack";
const ATTACHED_MAGIC: u32 = u32::from_le_bytes(*b"MAA1");
#[repr(transparent)]
struct AttachedService(unsafe extern "C" fn(u32, u16, f32) -> bool);

// Separate creation entry keeps the original world-contact ABI intact.
const PITCHED_NAME: &core::ffi::CStr = c"mhgu::MonsterPitchedWorldAttack";
const PITCHED_MAGIC: u32 = u32::from_le_bytes(*b"MPW1");
#[repr(transparent)]
struct PitchedService(unsafe extern "C" fn(u32, &WorldAttack, u16) -> u32);

impl MonsterContext<'_> {
    /// Spawn an owner-authoritative HDE attack at a fixed world coordinate.
    pub fn world_attack_at(
        &mut self,
        row: u16,
        position: [f32; 3],
        scale: f32,
        delay: f32,
        elapsed: f32,
    ) -> bool {
        self.spawn_world_attack(&WorldAttack {
            row,
            yaw: 0,
            position,
            scale,
            delay,
            elapsed,
            damage_flags: 0,
        })
        .is_some()
    }
    /// The native contact keeps the pose at spawn while GU clocks its HDE window.
    pub fn spawn_world_attack(&mut self, attack: &WorldAttack) -> Option<u32> {
        self.spawn_world_attack_with_pitch(attack, 0)
    }
    /// Rotate directional HTS endpoints about local X before applying the
    /// attack yaw. The initial pose remains fixed throughout the HDE window.
    pub fn spawn_world_attack_with_pitch(
        &mut self,
        attack: &WorldAttack,
        pitch: u16,
    ) -> Option<u32> {
        if !self.locally_owned()
            || !attack.position.iter().all(|v| v.is_finite())
            || !attack.scale.is_finite()
            || attack.scale <= 0.
            || !attack.delay.is_finite()
            || attack.delay < 0.
            || !attack.elapsed.is_finite()
            || attack.elapsed < 0.
        {
            return None;
        }
        let id = if pitch == 0 {
            let s = unsafe { service::find_on_game_thread::<Service>(NAME, MAGIC) }?;
            unsafe { (s.create)(self.actor_address(), attack) }
        } else {
            let s = unsafe {
                service::find_on_game_thread::<PitchedService>(PITCHED_NAME, PITCHED_MAGIC)
            }?;
            unsafe { (s.0)(self.actor_address(), attack, pitch) }
        };
        (id != 0).then_some(id)
    }
    /// Spawn one independent native HDE contact. GU expands the owner's current
    /// animated HTS group each pass and advances its window on the scene clock.
    pub fn spawn_attached_attack(&mut self, row: u16, elapsed: f32) -> bool {
        if !self.locally_owned() || !elapsed.is_finite() || elapsed < 0. {
            return false;
        }
        unsafe { service::find_on_game_thread::<AttachedService>(ATTACHED_NAME, ATTACHED_MAGIC) }
            .is_some_and(|s| unsafe { (s.0)(self.actor_address(), row, elapsed) })
    }
    /// Move a retained contact and renew its lifetime without changing its hit serial or delay.
    pub fn sustain_world_attack(&self, id: u32, position: [f32; 3]) {
        if position.iter().all(|v| v.is_finite())
            && let Some(s) = unsafe { service::find_on_game_thread::<Service>(NAME, MAGIC) }
        {
            unsafe { (s.keep)(self.actor_address(), id, &position) }
        }
    }
    pub fn cancel_world_attack(&mut self, id: u32) {
        if let Some(s) = unsafe { service::find_on_game_thread::<Service>(NAME, MAGIC) } {
            unsafe { (s.cancel)(self.actor_address(), id) }
        }
    }
    /// Point all default hitzones at their corresponding alternate DTT rows or restore defaults.
    pub fn select_alternate_zones(&mut self, count: u8, alternate: bool) {
        let actor = self.actor_address();
        if unsafe { (actor.wrapping_add(30188) as *const u32).read() } == 0 {
            return;
        }
        unsafe {
            let reset: unsafe extern "C" fn(u32) = core::mem::transmute(entry(0xbabf4));
            let select: unsafe extern "C" fn(u32, u32, u32) = core::mem::transmute(entry(0xbabb8));
            reset(actor);
            if alternate {
                for i in 0..u32::from(count.min(8)) {
                    select(actor, i, i);
                }
            }
        }
    }
}

enum Geometry {
    Attached(usize),
    World {
        position: [f32; 3],
        shapes: Vec<(u32, [f32; 3], [f32; 3], f32)>,
    },
}
impl Geometry {
    fn len(&self) -> usize {
        match self {
            Self::Attached(count) => *count,
            Self::World { shapes, .. } => shapes.len(),
        }
    }
}
struct Slot {
    id: u32,
    storage: ContactPool,
    spawn: MonsterSpawn,
    area: u8,
    geometry: Geometry,
}
static SLOTS: Shared<Vec<Slot>> = Shared::new(Vec::new());
static SERVICE: Service = Service {
    create,
    cancel,
    keep,
};
#[doc(hidden)]
pub unsafe fn publish() {
    static ATTACHED: AttachedService = AttachedService(create_attached);
    static PITCHED: PitchedService = PitchedService(create_pitched);
    unsafe {
        service::publish(PITCHED_NAME, PITCHED_MAGIC, &PITCHED);
        service::publish(NAME, MAGIC, &SERVICE);
        service::publish(ATTACHED_NAME, ATTACHED_MAGIC, &ATTACHED);
    }
}

unsafe extern "C" fn keep(actor: u32, id: u32, pos: &[f32; 3]) {
    SLOTS.with(|slots| {
        for s in slots {
            let hit = s.storage.iter().next().unwrap();
            if s.id == id
                && hit.enabled()
                && hit.owner_address() == actor
                && let Geometry::World { position, shapes } = &mut s.geometry
            {
                for (_, start, end, _) in shapes {
                    for k in 0..3 {
                        let delta = pos[k] - position[k];
                        start[k] += delta;
                        end[k] += delta;
                    }
                }
                *position = *pos;
                hit.set_window(hit.delay(), hit.duration().max(10.));
                break;
            }
        }
    });
}
unsafe extern "C" fn cancel(actor: u32, id: u32) {
    SLOTS.with(|slots| {
        for s in slots {
            let hit = s.storage.iter().next().unwrap();
            if s.id == id && hit.owner_address() == actor {
                hit.disable();
                break;
            }
        }
    });
}
/// Retire independent contacts before GU destroys their owner.
/// # Safety
/// Must run on the game thread while the owner address is still valid.
#[doc(hidden)]
pub unsafe fn retire(actor: u32) {
    SLOTS.with(|slots| {
        for slot in slots {
            let hit = slot.storage.iter().next().unwrap();
            if hit.owner_address() == actor {
                hit.disable();
            }
        }
    });
    super::direction::retire(actor);
}
unsafe extern "C" fn create(actor: u32, attack: &WorldAttack) -> u32 {
    spawn_contact(actor, attack.row, attack.elapsed, Some((attack, 0)))
}
unsafe extern "C" fn create_pitched(actor: u32, attack: &WorldAttack, pitch: u16) -> u32 {
    spawn_contact(actor, attack.row, attack.elapsed, Some((attack, pitch)))
}

unsafe extern "C" fn create_attached(actor: u32, row: u16, elapsed: f32) -> bool {
    spawn_contact(actor, row, elapsed, None) != 0
}

fn spawn_contact(actor: u32, row: u16, elapsed: f32, world: Option<(&WorldAttack, u16)>) -> u32 {
    let Some(ctx) = (unsafe { MonsterContext::from_raw(actor) }) else {
        return 0;
    };
    let data: unsafe extern "C" fn(u32, u32) -> u32 =
        unsafe { core::mem::transmute(entry(0x70ffc)) };
    let Some(hde) = (unsafe { Object::at(data(actor, u32::from(row))) }) else {
        return 0;
    };
    let hts: unsafe extern "C" fn(u32, u32) -> u32 =
        unsafe { core::mem::transmute(entry(0x7105c)) };
    let Some(res) = (unsafe { Object::at(hts(actor, u32::from(row))) }) else {
        return 0;
    };
    let idx = hde.get::<u8>(Field::at(25));
    let group: unsafe extern "C" fn(u32, u32) -> u32 =
        unsafe { core::mem::transmute(entry(0x16a4e4)) };
    let Some(group) = (unsafe { Object::at(group(res.addr(), u32::from(idx))) }) else {
        return 0;
    };
    let count = group.get::<u32>(Field::at(4)) as usize;
    if !(1..=64).contains(&count) {
        return 0;
    }
    let geometry = if let Some((attack, pitch)) = world {
        let Some(shapes) = world_geometry(attack, group, count, pitch) else {
            return 0;
        };
        shapes
    } else {
        Geometry::Attached(count)
    };
    SLOTS.with(|slots| {
        let i = slots
            .iter()
            .position(|s| !s.storage.iter().next().unwrap().enabled())
            .unwrap_or(slots.len());
        if i == slots.len() {
            slots.push(Slot {
                id: 0,
                storage: unsafe { ContactPool::new(1) },
                spawn: ctx.spawn(),
                area: ctx.area(),
                geometry,
            });
        } else {
            slots[i].geometry = geometry;
            slots[i].spawn = ctx.spawn();
            slots[i].area = ctx.area();
        }
        let s = &mut slots[i];
        static NEXT: core::sync::atomic::AtomicU32 = core::sync::atomic::AtomicU32::new(1);
        s.id = NEXT.fetch_add(1, core::sync::atomic::Ordering::Relaxed);
        let hit = s.storage.iter().next().unwrap();
        let init: unsafe extern "C" fn(u32, u32, u32, u32, u32, u32, u32, u32) =
            unsafe { core::mem::transmute(entry(0x168be8)) };
        // Target categories selected by 7DC2C for an ordinary monster HDE.
        let mut targets = 23;
        if world.is_none() {
            let flags = hde.get::<u32>(Field::at(12));
            targets |= (flags >> 16) & 8 | (flags >> 15) & 0x20;
        }
        unsafe {
            init(
                hit.as_raw(),
                1,
                actor,
                hde.addr(),
                res.addr(),
                u32::from(idx),
                targets,
                2,
            )
        };
        // 7DC2C gives an ordinary body strike bit 4. Leave its owner-motion
        // clock bit clear so 16919C advances this independent HDE on scene time.
        if world.is_none() {
            hit.0
                .set(Field::at(48), hit.0.get::<u32>(Field::at(48)) | 0x10);
        }
        let damage_flags = world.map_or(0, |(a, _)| a.damage_flags);
        if damage_flags != 0 {
            unsafe {
                let flags = (hit.as_raw() + 64) as *mut u32;
                flags.write(flags.read() | damage_flags);
            }
        }
        let remaining = world.map_or(0., |(a, _)| a.delay) + hit.delay() - elapsed;
        let duration = hit.duration() + remaining.min(0.);
        if duration <= 0. {
            hit.disable();
            return 0;
        }
        hit.set_window(remaining.max(0.), duration);
        if !hit.enabled() {
            return 0;
        }
        super::direction::record(&ctx, row, hit);
        s.id
    })
}

fn world_geometry(
    attack: &WorldAttack,
    group: Object<'_>,
    count: usize,
    pitch: u16,
) -> Option<Geometry> {
    let WorldAttack {
        position: center,
        scale,
        yaw,
        ..
    } = *attack;
    let list = unsafe { Object::at(group.get(Field::at(8))) }?;
    let (pitch_sin, pitch_cos) = crate::geometry::Angle::from_units(pitch).sin_cos();
    let (sin, cos) = crate::geometry::Angle::from_units(yaw).sin_cos();
    let mut shapes = Vec::with_capacity(count);
    for i in 0..count {
        let Some(shape) = (unsafe { Object::at(list.get(Field::at(4 * i))) }) else {
            return None;
        };
        let anchor = shape.get::<u16>(Field::at(0));
        let kind = shape.get::<u16>(Field::at(4));
        if anchor < 0xfffe || kind > 1 {
            return None;
        }
        let world = |[x, y, z]: [f32; 3]| {
            let (x, y, z) = if anchor == 0xfffe {
                let (y, z) = (y * pitch_cos - z * pitch_sin, z * pitch_cos + y * pitch_sin);
                (x * cos + z * sin, y, z * cos - x * sin)
            } else {
                (x, y, z)
            };
            [
                center[0] + scale * x,
                center[1] + scale * y,
                center[2] + scale * z,
            ]
        };
        let radius = scale * shape.get::<f32>(Field::at(12));
        let start = world(shape.get(Field::at(16)));
        let end = world(shape.get(Field::at(32)));
        if !radius.is_finite() || radius <= 0. || !start.iter().chain(&end).all(|v| v.is_finite()) {
            return None;
        }
        shapes.push((1 + u32::from(kind), start, end, radius));
    }
    Some(Geometry::World {
        position: center,
        shapes,
    })
}

/// # Safety
/// Invoke on the game thread before GU traverses its collision list.
#[doc(hidden)]
pub unsafe fn enqueue(manager: u32) {
    SLOTS.with(|slots| {
        if slots.is_empty() {
            return;
        }
        let head = (manager + 8224) as *mut u32;
        let original = unsafe { head.read() };
        for s in slots {
            let hit = s.storage.iter().next().unwrap();
            if !hit.enabled() {
                let resource = (hit.as_raw() + 132) as *mut u32;
                let old = unsafe { resource.replace(0) };
                if old != 0 {
                    let release: unsafe extern "C" fn(u32) =
                        unsafe { core::mem::transmute(entry(0x887660)) };
                    unsafe { release(old) }
                }
                continue;
            }
            let live =
                unsafe { singleton(0x1851fe0) }.is_some_and(|roster| {
                    (0..10).any(|i| roster.get::<u32>(Field::at(28 + 4 * i)) == hit.owner_address())
                }) && unsafe { MonsterContext::from_raw(hit.owner_address()) }.is_some_and(|c| {
                    c.spawn() == s.spawn
                        && c.area() == s.area
                        && c.locally_owned()
                        && c.health().0 > 0
                });
            if live {
                unsafe { hit.enqueue(manager) }
            } else {
                hit.disable()
            }
        }
        // Native contacts get their normal slots first. The deferred hunter
        // resolver can recover any world group beyond the scene limit.
        let first = unsafe { head.read() };
        if original != 0 && first != original {
            unsafe {
                let mut last = first;
                while ((last + 44) as *const u32).read() != original {
                    last = ((last + 44) as *const u32).read();
                }
                ((last + 44) as *mut u32).write(0);
                let mut tail = original;
                while ((tail + 44) as *const u32).read() != 0 {
                    tail = ((tail + 44) as *const u32).read();
                }
                ((tail + 44) as *mut u32).write(first);
                head.write(original);
            }
        }
    })
}

/// # Safety
/// Invoke only inside GU's contact expansion.
#[doc(hidden)]
pub unsafe fn expand(raw: u32) -> Option<u32> {
    SLOTS.with(|slots| {
        let slot = slots
            .iter()
            .find(|s| s.storage.iter().next().unwrap().as_raw() == raw)?;
        let hit = slot.storage.iter().next().unwrap();
        if !hit.enabled() {
            return Some(0);
        }
        let manager = unsafe { hit.begin_world_shapes() }?;
        if manager
            .get::<u32>(Field::at(10288))
            .saturating_add(slot.geometry.len() as u32)
            > 64
        {
            unsafe { ((raw + 28) as *mut u32).write(64) };
            return Some(0);
        }
        let Geometry::World { shapes, .. } = &slot.geometry else {
            // The hook's original 1696FC transforms the current owner bones
            // and applies the native broken-part gates.
            return None;
        };
        for &(kind, start, end, radius) in shapes {
            unsafe {
                crate::combat::collision::Contact::submit_world_shape(
                    manager, kind, start, end, radius,
                )
            }
        }
        Some(slot.geometry.len() as u32)
    })
}

/// Resolve a retained group that did not fit GU's 64 scene entries. Its
/// native hunter test sees the same shapes, serial and HDE as an ordinary hit.
/// # Safety
/// Call only inside the native hunter collision routine on the game thread.
#[doc(hidden)]
pub unsafe fn resolve_hunter(manager: u32, raw: u32, resolve: impl FnOnce() -> u32) -> u32 {
    if raw == 0 || unsafe { ((raw + 28) as *const u32).read() } != 64 {
        return resolve();
    }
    let Some(scene) = (unsafe { Object::at(manager) }) else {
        return resolve();
    };
    let count = scene.get::<u32>(Field::at(10288));
    let scratch = SLOTS.with(|slots| {
        let slot = slots
            .iter()
            .find(|s| s.storage.iter().next().unwrap().as_raw() == raw)?;
        let n = slot.geometry.len() * 32;
        let saved =
            unsafe { core::slice::from_raw_parts((manager + 8240) as *const u8, n) }.to_vec();
        scene.set(Field::at(10288), 0u32);
        unsafe { ((raw + 28) as *mut u32).write(0) };
        Some(saved)
    });
    let Some(saved) = scratch else {
        return resolve();
    };
    let expanded = unsafe { expand(raw) }.unwrap_or_else(|| {
        // No pool lock across native bone queries. With space available the
        // installed expansion hook passes this animated group through to GU.
        let native: unsafe extern "C" fn(u32) -> u32 =
            unsafe { core::mem::transmute(entry(0x1696fc)) };
        unsafe { native(raw) }
    });
    let result = if expanded == 0 { 0 } else { resolve() };
    unsafe {
        core::ptr::copy_nonoverlapping(saved.as_ptr(), (manager + 8240) as *mut u8, saved.len());
        ((raw + 28) as *mut u32).write(64);
    }
    scene.set(Field::at(10288), count);
    result
}
