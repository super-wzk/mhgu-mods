//! Scoped game-thread context for inspecting and driving a live GU monster actor.

use super::{ActionId, MonsterKind, TransitionMode, policy::RuleEvalState};
use crate::{
    combat::collision::hurt::MonsterSpawn,
    memory::{Field, Object, entry, singleton},
};

const POSITION: Field<[f32; 3]> = Field::at(64);
const AREA: Field<u8> = Field::at(4180);
const ACTOR_FLAGS: Field<u32> = Field::at(4200);
const TARGET_DISTANCE: Field<f32> = Field::at(5132);
const STATUS_PTR: Field<u32> = Field::at(5160);
const EMC_TABLE: Field<u8> = Field::at(29436);
const EMC_STATE: Field<u8> = Field::at(29437);
const ACTION_GROUP: Field<u8> = Field::at(29664);
const ACTION_SLOT: Field<u8> = Field::at(29665);
const PREV_GROUP: Field<u8> = Field::at(29666);
const PREV_SLOT: Field<u8> = Field::at(29667);
const OWNED: Field<u8> = Field::at(29728);
const MONSTER_ID: Field<u16> = Field::at(46576);
const SUB_KIND: Field<u8> = Field::at(46580);

const STATUS_POS_X: Field<f32> = Field::at(64);
const STATUS_POS_Y: Field<f32> = Field::at(68);
const STATUS_POS_Z: Field<f32> = Field::at(72);
const STATUS_YAW_U16: Field<u32> = Field::at(84);
const SET_ID: Field<u16> = Field::at(438);
const MOVE_MODE: Field<u8> = Field::at(442);
const TARGET0_X: Field<f32> = Field::at(464);
const TARGET0_Y: Field<f32> = Field::at(468);
const TARGET0_Z: Field<f32> = Field::at(472);
const TARGET_KIND: Field<u8> = Field::at(560);
const TARGET_SLOTS_BASE: usize = 564;
const HEALTH: Field<i32> = Field::at(880);
const MAX_HEALTH: Field<i32> = Field::at(884);
const ENRAGED_STATE: Field<u8> = Field::at(1285);
const FATIGUED_STATE: Field<u8> = Field::at(1304);
const GROUND_Y: Field<f32> = Field::at(1460);
const STATUS_FLAGS: Field<u32> = Field::at(2392);
const REVISION: Field<u8> = Field::at(23744);
const QUEST_MAP: Field<u8> = Field::at(23734);
const FEROCIOUS_STATE: Field<u8> = Field::at(24051);

/// Borrowed handle to a live `uEnemy` actor valid only for the current game-thread callback.
pub struct MonsterContext<'a> {
    actor: Object<'a>,
    status: Object<'a>,
}

impl<'a> MonsterContext<'a> {
    /// Wrap a raw GU `uEnemy` pointer on the game thread.
    ///
    /// # Safety
    /// `actor` must point to a live `uEnemy` with a valid status record for the callback duration.
    #[doc(hidden)]
    pub unsafe fn from_raw(actor: u32) -> Option<Self> {
        let actor = unsafe { Object::at(actor) }?;
        let status_addr = actor.get(STATUS_PTR);
        let status = unsafe { Object::at(status_addr) }?;
        Some(Self { actor, status })
    }

    pub fn actor_address(&self) -> u32 {
        self.actor.addr()
    }

    pub fn kind(&self) -> MonsterKind {
        MonsterKind(self.actor.get(MONSTER_ID))
    }

    /// Runtime MT Framework class name from `vtable[5]` (`getDTI()->mName`), e.g. `"uEm001_00"`.
    pub fn class_name(&self) -> Option<&'static str> {
        let vtable = unsafe { *(self.actor.addr() as *const *const u32) };
        if vtable.is_null() {
            return None;
        }
        let fn_addr = unsafe { *vtable.add(5) };
        if fn_addr == 0 {
            return None;
        }
        let get_dti: unsafe extern "C" fn(u32) -> *const *const core::ffi::c_char =
            unsafe { core::mem::transmute(fn_addr) };
        let dti = unsafe { get_dti(self.actor.addr()) };
        if dti.is_null() {
            return None;
        }
        let name_ptr = unsafe { *dti.add(1) };
        if name_ptr.is_null() {
            return None;
        }
        unsafe { core::ffi::CStr::from_ptr(name_ptr) }.to_str().ok()
    }

    pub fn is_small(&self) -> bool {
        self.class_name().is_some_and(|n| n.starts_with("uEms"))
    }

    pub fn sub_kind(&self) -> u8 {
        self.actor.get(SUB_KIND)
    }

    pub fn spawn(&self) -> MonsterSpawn {
        MonsterSpawn {
            kind: self.actor.get(MONSTER_ID),
            set_id: self.status.get(SET_ID),
            revision: self.status.get(REVISION),
        }
    }

    pub fn area(&self) -> u8 {
        self.actor.get(AREA)
    }

    /// Whether this console owns the monster's AI simulation (`[actor + 29728] != 0`).
    pub fn locally_owned(&self) -> bool {
        self.actor.get(OWNED) != 0
    }

    pub fn position(&self) -> [f32; 3] {
        self.actor.get(POSITION)
    }

    pub fn current_action(&self) -> ActionId {
        ActionId::new(self.actor.get(ACTION_GROUP), self.actor.get(ACTION_SLOT))
    }

    pub fn previous_action(&self) -> ActionId {
        ActionId::new(self.actor.get(PREV_GROUP), self.actor.get(PREV_SLOT))
    }

    pub fn health(&self) -> (u32, u32) {
        let current = self.status.get(HEALTH).max(0) as u32;
        let max = self.status.get(MAX_HEALTH).max(0) as u32;
        (current, max)
    }

    pub fn health_ratio(&self) -> f32 {
        let (current, max) = self.health();
        if max == 0 {
            0.0
        } else {
            current as f32 / max as f32
        }
    }

    pub fn target_distance(&self) -> Option<f32> {
        let dist = self.actor.get(TARGET_DISTANCE);
        (dist.is_finite() && dist >= 0.0).then_some(dist)
    }

    /// Whether the monster is currently enraged (`sub_816F0` for EMC 0x24).
    pub fn is_enraged(&self) -> bool {
        self.status.get(FATIGUED_STATE) != 1 && matches!(self.status.get(ENRAGED_STATE), 1..=3)
    }

    /// Whether the monster is currently fatigued (`sub_81744` for EMC 0x1C).
    pub fn is_fatigued(&self) -> bool {
        self.actor.get::<u8>(Field::at(5129)) & 0x40 == 0 && self.status.get(FATIGUED_STATE) == 1
    }

    /// Whether the monster is in ferocious/hyper state (`0x81790`: `[status + 24051] != 0`).
    pub fn is_ferocious(&self) -> bool {
        self.status.get(FEROCIOUS_STATE) != 0
    }

    /// Part-break state for `part` (`0x9d428`: `[status + 956 + 12 * part]`).
    pub fn part_break_state(&self, part: u8) -> u8 {
        if part >= 8 {
            return 0;
        }
        self.status.get(Field::at(956 + 12 * usize::from(part)))
    }

    /// Quest difficulty with zero-based rank values.
    pub fn quest_rank_raw(&self) -> u8 {
        let Some(quest) = (unsafe { singleton(0x188ad90) }) else {
            return 0;
        };
        let rank: unsafe extern "C" fn(u32) -> u8 =
            unsafe { core::mem::transmute(entry(0x3a8bdc)) };
        unsafe { rank(quest.addr()) }.saturating_sub(1)
    }

    /// Active `EMC` table index (`actor+29436`).
    pub fn emc_table(&self) -> u8 {
        self.actor.get(EMC_TABLE)
    }

    /// Active `EMC` script index within the current table (`actor+29437`).
    pub fn emc_state(&self) -> u8 {
        self.actor.get(EMC_STATE)
    }

    /// Query `vtable[133]` (`0x214`, `sub_81FF8` / EMC `0x6f`).
    pub fn emc_mode(&self) -> u8 {
        let vtable = unsafe { *(self.actor.addr() as *const *const u32) };
        if vtable.is_null() {
            return 0;
        }
        let fn_addr = unsafe { *vtable.add(133) };
        if fn_addr == 0 {
            return 0;
        }
        let query: unsafe extern "C" fn(u32, u32) -> i32 = unsafe { core::mem::transmute(fn_addr) };
        let val = unsafe { query(self.actor.addr(), 0) };
        val.clamp(0, 255) as u8
    }

    /// Shortest horizontal angle (0..=180 deg) from monster facing to target slot 0.
    pub fn target_angle_deg(&self) -> f32 {
        let dx = self.status.get(TARGET0_X) - self.status.get(STATUS_POS_X);
        let dz = self.status.get(TARGET0_Z) - self.status.get(STATUS_POS_Z);
        let target_deg = atan2_deg_approx(dx, dz);
        let yaw_deg = ((self.status.get(STATUS_YAW_U16) & 0xFFFF) as f32) * (360.0 / 65536.0);
        let mut diff = target_deg - yaw_deg;
        while diff > 180.0 {
            diff -= 360.0;
        }
        while diff < -180.0 {
            diff += 360.0;
        }
        if diff < 0.0 { -diff } else { diff }
    }

    pub fn rule_state(&self) -> RuleEvalState {
        let mut part_broken_mask = 0u8;
        let mut target_valid_mask = 0u8;
        for idx in 0..8u8 {
            if self.part_break_state(idx) != 0 {
                part_broken_mask |= 1 << idx;
            }
            if self.status.get::<u8>(Field::at(TARGET_SLOTS_BASE + usize::from(idx))) != 0xFF {
                target_valid_mask |= 1 << idx;
            }
        }
        let dy = self.status.get(TARGET0_Y) - self.status.get(STATUS_POS_Y);
        let gh = self.status.get(STATUS_POS_Y) - self.status.get(GROUND_Y);
        RuleEvalState {
            area: self.area(),
            sub_kind: self.sub_kind(),
            quest_rank: self.quest_rank_raw(),
            part_broken_mask,
            target_valid_mask,
            target_kind: self.status.get(TARGET_KIND),
            move_mode: self.status.get(MOVE_MODE),
            emc_mode: self.emc_mode(),
            emc_table: self.emc_table(),
            emc_state: self.emc_state(),
            quest_map: self.status.get(QUEST_MAP),
            previous_action: self.previous_action(),
            health_ratio: self.health_ratio(),
            target_distance: self.target_distance(),
            target_angle: self.target_angle_deg(),
            target_dy: if dy < 0.0 { -dy } else { dy },
            self_ground_h: if gh < 0.0 { -gh } else { gh },
            actor_flags: self.actor.get(ACTOR_FLAGS),
            status_flags: self.status.get(STATUS_FLAGS),
            enraged: self.is_enraged(),
            fatigued: self.is_fatigued(),
            ferocious: self.is_ferocious(),
        }
    }

    /// Request GU's monster action dispatcher (`sub_76154`) to enter `action`.
    ///
    /// Returns `false` if this console does not own the monster's simulation.
    pub fn request_action(&mut self, action: ActionId, mode: TransitionMode) -> bool {
        if !self.locally_owned() {
            return false;
        }
        let dispatch: unsafe extern "C" fn(u32, u32, i32, i32, i32) -> i32 =
            unsafe { core::mem::transmute(entry(0x76154)) };
        unsafe {
            dispatch(
                self.actor.addr(),
                u32::from(action.group),
                i32::from(action.slot),
                mode as i32,
                0,
            );
        }
        true
    }
}

fn atan2_deg_approx(y: f32, x: f32) -> f32 {
    if x == 0.0 && y == 0.0 {
        return 0.0;
    }
    let ax = if x < 0.0 { -x } else { x };
    let ay = if y < 0.0 { -y } else { y };
    let (num, den) = if ax > ay { (ay, ax) } else { (ax, ay) };
    let r = num / den;
    let r2 = r * r;
    // Fast minimax atan(r) in radians on [0, 1], max error < 0.005 rad (< 0.3 deg)
    let mut ang = (0.97239411 - 0.19194795 * r2) * r;
    if ay > ax {
        ang = core::f32::consts::FRAC_PI_2 - ang;
    }
    if x < 0.0 {
        ang = core::f32::consts::PI - ang;
    }
    if y < 0.0 {
        ang = -ang;
    }
    ang * (180.0 / core::f32::consts::PI)
}
