//! Faithful MHF-Z `em157` (Egyurasu / `em241_00`) controller.
//!
//! Strictly follows MHF-Z `CEnemy157` (`0x8108B0BE..0x8108C82C`):
//! - Never appears on GU Target Camera or Alert HUD (`actor + 46583 = 1`).
//! - Never snaps to GU ground terrain (`actor + 30280 = 1`, `status + 2328 = 1`).
//! - Hidden standby follows the parent in the active area.
//!   ready bit = 1 in `coop`.
//! - `3:1..3:8`: synchronized to `em154` master pose via `sub_8108B41E`, driven by `em157`'s
//!   authored formation tracks (translation lifted to the actor in formation.bin).
//! - `3:5` -> `3:8` (`clip 53 -> 62 -> 63`): exact MHF-Z Grab-and-Drop chain:
//!   `clip 53` from `EMD[131+slot]` anchor -> if `frame >= 320` and hunter within 800 -> `clip 62`
//!   -> at `frame 2..28` within 500 -> zero-damage `168` (`2:BD`) carry -> `clip 63` straight out
//!   past Cloud Viewing Fortress North rim!

use alloc::collections::BTreeMap;
use mhgu_sdk::{
    combat::collision::scene_frames,
    geometry::{Angle, Bearing, world_offset},
    hunter::Hunter,
    monster::{
        ActionId, MonsterDefinition, MonsterEntity,
        behavior::BehaviorHooks,
        context::MonsterContext,
        species::{SpeciesDefinition, SpeciesIcon, SpeciesName},
    },
    particle::Anchor,
    sound::Bank,
    sync::Shared,
};

use crate::{
    coop::{self, EgyCmd},
    data,
    em241_port,
    frontier_reaction,
    native,
    stage439,
};

const DRAW_GROUPS: u16 = 4;

static SPECIES_157: SpeciesDefinition = SpeciesDefinition {
    alerts_hunters: Some(false),
    on_create: Some(created),
    ..SpeciesDefinition::custom(
        em241_port::SPECIES,
        em241_port::RESOURCES,
        SpeciesName::Localized([
            Some(c"エギュラス"),
            Some(c"Egyurasu"),
            None,
            None,
            None,
            None,
            None,
            Some(c"衛蛇龍"),
            Some(c"卫蛇龙"),
        ]),
        SpeciesIcon::Texture {
            code: 10157,
            path: c"GUI\\frontier\\species\\em240_00",
        },
    )
};

static HOOKS_157: BehaviorHooks = BehaviorHooks {
    on_spawn: Some(spawned),
    on_action_tick: Some(tick),
    ..BehaviorHooks::EMPTY
};

pub static DEFINITION_157: MonsterDefinition = MonsterDefinition {
    entities: &[MonsterEntity {
        hooks: Some(&HOOKS_157),
        on_hunter_hit: Some(frontier_reaction::on_hunter_hit),
        ..MonsterEntity::new(&SPECIES_157)
    }],
    on_destroy: Some(destroyed),
};

static BASE_157: Bank = Bank::new(em241_port::SOUND_BASE);

#[derive(Clone, Copy, PartialEq, Eq)]
enum Mode {
    /// Hidden standby. Only an actual tick publishes readiness.
    Idle,
    /// `3:1` / `3:2` / `3:3` / `3:6` / `3:7`: master-anchored formation flight (`sub_8108B41E`).
    SyncFollow { clip:u16 },
    /// `3:4` (`sub_8108B75C`): opening intro (`clip 49..52`), anchored at `pt[0]`.
    SyncOnce { clip: u16 },
    /// `3:5` (`sub_8108B850`): Grab-and-Drop swoop (`clip 53` -> `62` -> `63` or `53@320`).
    GrabApproach,
    GrabLunge,
    GrabMissReturn,
    /// `3:8` (`sub_8108BBEA`): Grab carry fly-out (`clip 63`).
    GrabCarryOut,
}

struct EgyInstance {
    actor: u32,
    slot: usize,
    mode: Mode,
    clip: u16,
    packed: u16,
    previous: f32,
    visible: Option<bool>,
    burst_mask: u8,
    anchor: ([f32;3],u16),
    flight_samples: u16,
}

static INSTANCES: Shared<BTreeMap<u32, EgyInstance>> = Shared::new(BTreeMap::new());

fn set_visible(ctx:&mut MonsterContext<'_>,inst:&mut EgyInstance,vis:bool) {
    // The model may have been rebound since created()/the last animation.
    // GU 890770 reads the actual per-actor mask updated by 8907C0.
    for group in 0..DRAW_GROUPS {
        if ctx.character().draw_group_visible(group)!=vis {
            ctx.set_draw_group_visible(group,vis);
        }
    }
    if vis {
        native::update_egyurasu_display(ctx.actor_address());
    }
    inst.visible=Some(vis);
}

fn force_world_pose(ctx: &mut MonsterContext<'_>, pos: [f32; 3], yaw: u16) {
    ctx.set_simulation_position(pos);
    ctx.set_yaw(Angle::from_units(yaw));
    unsafe {
        let actor = ctx.actor_address();
        // GU Character::model_yaw. Dynamic em241 slots can keep the idle
        // heading even as the controller moves them along the rotated path.
        *((actor+4076) as *mut u16)=yaw;
        *((actor + 64) as *mut [f32; 3]) = pos;
        *((actor + 4976) as *mut [f32; 3]) = pos;
        let st = *((actor + 5160) as *const u32);
        if st != 0 {
            *(st as *mut [f32; 3]) = pos;
            *((st+64) as *mut [f32;3])=pos;
            *((st+84) as *mut u32)=u32::from(yaw);
        }
    }
}

fn flight_alpha(ctx:&MonsterContext<'_>, alpha:f32) {
    unsafe {
        let actor=ctx.actor_address();
        let st=*((actor+5160) as *const u32);
        if st!=0 { *((st+24060) as *mut f32)=alpha; }
        *((actor+344) as *mut f32)=alpha;
    }
}

fn play_157(
    ctx: &mut MonsterContext<'_>,
    inst: &mut EgyInstance,
    clip: u16,
    start: u32,
    cut: bool,
) {
    let blend = if cut {
        0
    } else {
        data::MOT_157
            .get(clip as usize)
            .map_or(0, |&(_, b, _, _)| b)
    };
    if matches!(clip,53|62|63) {ctx.set_motion_speed(if clip==63 {1.} else {crate::port::EMD[130].floats[1]});}
    ctx.play_clip_blended(clip, start, f32::from(blend));
    // 0xA5F7C copies status alpha (+24060) into the live character (+344).
    // Clear only our previous fade, including a cut from 53 into 62.
    if matches!(inst.clip,41..=67) && inst.clip!=clip {
        flight_alpha(ctx,1.);
    }
    inst.clip = clip;
    // em241 has exactly one LMT (bank 0). Never accept a stale idle
    // sample while the new 41..67 request is being bound.
    inst.packed = clip;
    inst.previous = start as f32;
}

fn enter_idle(ctx: &mut MonsterContext<'_>, inst: &mut EgyInstance, master_pos: [f32; 3], master_yaw: u16) {
    if inst.mode==Mode::GrabCarryOut { frontier_reaction::release_grabber(ctx.actor_address()); }
    inst.mode = Mode::Idle;
    inst.burst_mask = 0;
    set_visible(ctx, inst, false);
    native::set_airborne_terrain_skip(ctx.actor_address(), true);
    force_world_pose(ctx,master_pos,master_yaw);
    if inst.clip!=1 || ctx.character().packed_motion()!=1 {
        play_157(ctx,inst,1,0,true);
    }
    let live=ctx.character().has_model() && ctx.in_active_area()
        && ctx.character().packed_motion()==1 && ctx.character().motion_frame().end>0.0;
    coop::set_slot_ready(ctx.actor_address(),live);
}

// Same source sample as Layer 0. J2 and root translations were removed from
// the formation LMT so that GU culls the actor at its real flight position.
fn offset_sample(clip:u16,frame:f32)->[f32;3] {
    const DATA:&[u8]=include_bytes!("formation.bin");
    let read=|p:usize| u32::from_le_bytes([DATA[p],DATA[p+1],DATA[p+2],DATA[p+3]]);
    let base=read(clip as usize*8) as usize;
    let last=read(clip as usize*8+4) as usize-1;
    let i=(frame as usize).min(last);
    let j=(i+1).min(last);
    core::array::from_fn(|k|{
        let at=|index|f32::from_bits(read(base+12usize*index+k*4));
        let a=at(i);
        a+(at(j)-a)*(frame-i as f32)
    })
}

fn place(ctx:&mut MonsterContext<'_>, anchor:([f32;3],u16),clip:u16,frame:f32) {
    let v=offset_sample(clip,frame);
    let mut pos=world_offset(anchor.0,Angle::from_units(anchor.1),v);
    if matches!(clip,54..=57|64..=67) {
        // Only fit the two fire formations. Source root boxes over keys
        // 186..320, all four slots. Preserve crossfire axes and relative spacing.
        // WALL_LIMIT gives 2320 clearance at pt[4]. Reserve the 500-unit
        // J2 -> J19 reach. One fixed transform for the entire flight, not a
        // per-frame projection onto the nearest wall.
        let (z0,extent)=if clip>=64 {(5625.,4135.)} else {(1183.,3147.)};
        let home=stage439::WAYPOINTS[4];
        let center=world_offset(anchor.0,Angle::from_units(anchor.1),[0.,0.,z0]);
        let scale=(2320.-500.)/extent;
        for k in [0,2] {pos[k]=home[k]+(pos[k]-center[k])*scale;}
    }
    if matches!(clip,49..=52) {
        // GU throne occlusion. One uniform projection about evcam0026/70 key 260.
        // Largest common factor keeping all 944 path samples inside r=3320.
        let eye=[-202.,169.,579.];
        pos=core::array::from_fn(|k|eye[k]+(pos[k]-eye[k])*0.2740044);
    }
    force_world_pose(ctx,pos,anchor.1);
    // GU C1628 resolves the same uModel matrices used by J19, J25 and
    // J29. Root transport occurs after evaluation. Move the evaluated pose
    // by the render-root delta once (29C368), keeping all animated offsets.
    unsafe {frontier_reaction::align_render_root(ctx.actor_address(),pos);}
}

fn start_formation(ctx:&mut MonsterContext<'_>,inst:&mut EgyInstance,clip:u16,mut pos:[f32;3],yaw:u16){
    if matches!(clip,54..=57|64..=67) {
        pos[1]+=crate::port::EMD[156].floats[2]; // 8108BB22 / 8108BBB2
    }
    if matches!(clip,49..=52|54..=57|64..=67) {
        ctx.set_motion_speed(1.0); // 8108B792, 8108BB02, 8108BB92
    }
    inst.anchor=(pos,yaw);
    place(ctx,inst.anchor,clip,0.);
    play_157(ctx,inst,clip,0,true);
}

fn dispatch_cmd(
    ctx: &mut MonsterContext<'_>,
    inst: &mut EgyInstance,
    cmd: EgyCmd,
    master_pos: [f32; 3],
    master_yaw: u16,
) -> bool {
    let anchor_pos=master_pos;
    match cmd {
        EgyCmd::Idle => {
            enter_idle(ctx, inst, master_pos, master_yaw);
            false
        }
        EgyCmd::Awaken { order } => {
            let clip = 58 + u16::from(order % 4);
            inst.mode = Mode::SyncFollow { clip };
            inst.burst_mask = 0;
            set_visible(ctx, inst, false);
            start_formation(ctx,inst,clip,anchor_pos,master_yaw);
            true
        }
        EgyCmd::Barrage { order } => {
            let clip = 41 + u16::from(order % 4);
            inst.mode = Mode::SyncFollow { clip };
            inst.burst_mask = 0;
            set_visible(ctx, inst, false);
            start_formation(ctx,inst,clip,anchor_pos,master_yaw);
            true
        }
        EgyCmd::GustAssist { order } => {
            let clip = 45 + u16::from(order % 4);
            inst.mode = Mode::SyncFollow { clip };
            inst.burst_mask = 0;
            set_visible(ctx, inst, false);
            start_formation(ctx,inst,clip,anchor_pos,master_yaw);
            true
        }
        EgyCmd::Intro { order } => {
            // `sub_8108B75C` (`3:4`): `order == 0 -> clip 52`, `1 -> 49`, `2 -> 50`, `3 -> 51`;
            // anchored at `pt[0] = (14.0, 0.0, 42.0)` with `yaw = master_yaw + 0x8000` (`0x0000`)!
            let clip = match order % 4 {
                0 => 52,
                1 => 49,
                2 => 50,
                _ => 51,
            };
            inst.mode = Mode::SyncOnce { clip };
            inst.burst_mask = 0;
            set_visible(ctx, inst, false);
            start_formation(ctx,inst,clip,[14.,0.,42.],master_yaw.wrapping_add(0x8000));
            true
        }
        EgyCmd::GrabSwoop { route } => {
            // `sub_8108B850` (`3:5`): teleport directly to `EMD[131 + slot]` (`Y = 0.0` arena plane,
            // never snapping down into outer abyss geometry!), play `clip 53`.
            let (start, yaw) = stage439::swoop_start(usize::from(route));
            inst.mode=Mode::GrabApproach;
            inst.burst_mask = 0;
            set_visible(ctx, inst, false);
            inst.anchor=(start,yaw);
            force_world_pose(ctx, start, yaw);
            play_157(ctx, inst, 53, 0, true);
            true
        }
        EgyCmd::Fireball { order } => {
            let clip = 54 + u16::from(order % 4);
            inst.mode = Mode::SyncFollow { clip };
            inst.burst_mask = 0;
            set_visible(ctx, inst, false);
            start_formation(ctx,inst,clip,anchor_pos,master_yaw);
            true
        }
        EgyCmd::Barrage2 { order } => {
            let clip = 64 + u16::from(order % 4);
            inst.mode = Mode::SyncFollow { clip };
            inst.burst_mask = 0;
            set_visible(ctx, inst, false);
            start_formation(ctx,inst,clip,anchor_pos,master_yaw);
            true
        }
    }
}

fn find_nearest_hunter(pos: [f32; 3], max_dist: f32) -> Option<u32> {
    let h = unsafe { Hunter::local() }?;
    if !h.is_quest() || !unsafe { h.is_alive() } || h.area() != 1 {
        return None;
    }
    let h_actor = h.actor_address();
    if frontier_reaction::is_hunter_grabbed(h_actor) {
        return None;
    }
    let hp = unsafe { *((h_actor + 64) as *const [f32; 3]) };
    let d = Bearing::between_xz((pos[0], pos[2]), (hp[0], hp[2])).distance;
    (d <= max_dist).then_some(h_actor)
}

extern "C" fn created(ctx: &mut MonsterContext<'_>) {
    let actor = ctx.actor_address();
    frontier_reaction::release_grabber(actor);
    coop::unregister_egyurasu(actor);
    // MUST exclude from GU Target Camera & Alert immediately on creation!
    native::set_non_target_boss(actor);
    native::set_airborne_terrain_skip(actor, true);
    for g in 0..DRAW_GROUPS {
        ctx.set_draw_group_visible(g, false);
    }
    // sub_5D628 has not inserted the created actor in the roster yet.
    unsafe {
        BASE_157.preload();
    }
}

unsafe extern "C" fn spawned(ctx: &mut MonsterContext<'_>) {
    let actor = ctx.actor_address();
    native::set_non_target_boss(actor);
    native::detach_boss_target_slot(actor);
    native::set_airborne_terrain_skip(actor, true);
    let slot = coop::register_egyurasu(actor).unwrap_or(0);
    INSTANCES.with(|map| {
        map.insert(
            actor,
            EgyInstance {
                actor,
                slot,
                mode: Mode::Idle,
                clip: 0,
                packed: u16::MAX,
                previous: 0.0,
                visible: None,
                burst_mask: 0,
                anchor:([0.;3],0), flight_samples: 0,
            },
        );
    });
}

extern "C" fn destroyed(actor: u32) {
    coop::unregister_egyurasu(actor);
    frontier_reaction::release_grabber(actor);
    let last = INSTANCES.with(|map| {
        map.remove(&actor);
        map.is_empty()
    });
    if last {
        unsafe { BASE_157.release_cached() };
    }

}

unsafe extern "C" fn tick(ctx: &mut MonsterContext<'_>, _action: ActionId) {
    let actor = ctx.actor_address();
    // Helpers share an anchor on purpose. Don't let the large-monster
    // push pass move idle/formation actors away from that authored anchor.
    ctx.suppress_monster_push();
    let active=ctx.character().has_model() && ctx.in_active_area() && ctx.health().0>0;
    if !active {
        coop::set_slot_ready(actor,false);
        frontier_reaction::release_grabber(actor);
        return;
    }
    let Some(slot)=coop::register_egyurasu(actor) else {return;};
    // Keep non-boss/non-lock-on and airborne terrain skip enforced every tick.
    native::set_non_target_boss(actor);
    native::set_airborne_terrain_skip(actor, true);

    // Keep Egyurasu unkillable (MHF-Z `v58 = 30000` invincible helper).
    let (hp, max_hp) = ctx.health();
    if max_hp > 0 && hp < max_hp {
        ctx.set_health(max_hp);
    }

    let (_, master_pos, master_yaw, master_phase, master_rate, master_alive, _target_pos) =
        coop::master_snapshot();

    let mut inst = INSTANCES.with(|map| {
        map.remove(&actor).unwrap_or_else(|| EgyInstance {
            actor,
            slot: coop::register_egyurasu(actor).unwrap_or(0),
            mode: Mode::Idle,
            clip: 0,
            packed: u16::MAX,
            previous: 0.0,
            visible: None,
            burst_mask: 0,
            anchor:([0.;3],0), flight_samples: 0,
        })
    });

    inst.slot=slot;
    ctx.set_motion_speed(match inst.clip {
        49..=52|54..=57|63..=67=>1.,
        53|62=>crate::port::EMD[130].floats[1],
        _=>master_rate.max(1.0),
    });
    if !master_alive {
        enter_idle(ctx, &mut inst, master_pos, master_yaw);
        INSTANCES.with(|map| {
            map.insert(actor, inst);
        });
        return;
    }

    // Consume any new command dispatched by Guanzorumu.
    // MUST return immediately when starting an active command so the previous idle clip's
    // stale `layer.ended` flag never cancels the newly queued clip on frame 0!
    if let Some(cmd) = coop::take_command(actor) {
        if dispatch_cmd(ctx, &mut inst, cmd, master_pos, master_yaw) {
            coop::set_slot_ready(actor, false);
            INSTANCES.with(|map| {
                map.insert(actor, inst);
            });
            return;
        }
    }

    if inst.mode!=Mode::Idle {
        // A native idle/reset can replace an in-flight helper's Layer 0.
        // Resume the requested motion at its own last sample.
        if ctx.character().packed_motion()!=inst.packed {
            let clip=inst.clip;
            let frame=inst.previous as u32;
            play_157(ctx,&mut inst,clip,frame,true);
        }
    }
    // Advance sound and attack cues only after the requested motion binds.
    let layer = ctx.character().motion_frame();
    let clip = inst.clip;
    let end = data::MOT_157
        .get(clip as usize)
        .map_or(layer.end as u16, |&(e, _, _, _)| e);
    let bound = ctx.character().packed_motion() == inst.packed && inst.packed != u16::MAX;
    let playing = bound && layer.blend <= 0.0;
    let from = inst.previous;
    let now = if playing { layer.frame } else { from };
    let done = playing && (layer.ended || (end > 0 && now >= end as f32 - 1.0));

    if playing && matches!(clip,53|62|63) {
        // 8108B41E mode 2: the actor carries the root track, while J2
        // retains its local height. Do this before both the 800 and 40 tests.
        place(ctx,inst.anchor,clip,now);
    }
    if playing && matches!(inst.mode,Mode::SyncFollow{..}|Mode::SyncOnce{..}) {
        // 8108B55E / B608 / B6B2 overwrite the parent transform each tick.
        // These tracks contain J2 only. Entrance and fireballs keep their launch frame.
        let anchor = if matches!(clip, 41..=48 | 58..=61) {
            (master_pos, master_yaw)
        } else {
            inst.anchor
        };
        place(ctx, anchor, clip, now);
    }
    // A freshly dispatched actor still has the idle skeleton. Bind, sample
    // and place it first, including when GU had to rebind a formation.
    if inst.mode!=Mode::Idle {
        let show=bound && layer.end>0. && (inst.visible==Some(true) || (playing && now>0. && !done));
        set_visible(ctx,&mut inst,show);
    }
    if playing && inst.visible==Some(true) && matches!(clip,41..=61|64..=67) && end>0 {
        // CEnemy157::8108B266. Original non-looping flight fades over the
        // last 50 motion keys. The common J2 trail is separate from SDT 32.
        let alpha=((f32::from(end)-now)/50.).clamp(0.,1.);
        flight_alpha(ctx,alpha);
        if alpha>0.5 && !(clip==58 && now>=346.) && now>from {
            let (a,b)=coop::source_span();
            for n in a as u32..b as u32 {
                if (n&0xffff)%12==0 && let Some(parent)=ctx.character().particle_parent() {
                    unsafe {em241_port::EFFECTS.emit(em241_port::FX_1287_7,Anchor::Joint{
                        parent,joint:em241_port::JOINT_2,offset:Some([0.,-50.,0.])});}
                }
            }
        }
    }
    if playing && inst.visible == Some(true) && now > from && ctx.in_active_area() {
        for &cue in em241_port::motion_sounds(clip) {
            let t = f32::from(cue.0);
            if from <= t && t < now {
                mhfz_sdk::sound::play_monster_event(ctx, cue, &BASE_157, &BASE_157);
            }
        }
        // em157 vtable 82B0A45C..468. Only 41..44 get the J17/J21 cues.
        if matches!(clip,41..=44) {
            let (l,r,l2,r2)=[(244.,316.,320.,356.),(242.,320.,330.,360.),
                (242.,322.,330.,380.),(242.,320.,330.,360.)][usize::from(clip-41)];
            let (a,b)=coop::source_span();
            if let Some(parent)=ctx.character().particle_parent() {
                for n in a as u32..b as u32 {
                    let key=from+(now-from)*(((n+1) as f32-a)/(b-a));
                    let tick=n&0xffff;
                    if (l..r).contains(&key) && tick%3==0 {
                        let fx=if master_phase==0 {em241_port::FX_1287_1} else {em241_port::FX_1287_4};
                        unsafe{em241_port::EFFECTS.emit(fx,Anchor::Joint{parent,joint:em241_port::JOINT_17,offset:Some([0.,50.,80.])});}
                    }
                    if (l2..r2).contains(&key) && tick%5==0 {
                        let fx=if master_phase==0 {em241_port::FX_1287_2} else {em241_port::FX_1287_5};
                        unsafe{em241_port::EFFECTS.emit(fx,Anchor::Joint{parent,joint:em241_port::JOINT_21,offset:None});}
                    }
                }
            }
        }
    }
    // One late entrance and one mid-flight sample per family and actor.
    let (bit, key) = match clip {
        49..=52 => (1, [189.,197.,211.,222.][usize::from(clip - 49)]),
        41..=44 => (2, 285.),
        45..=48 => (4, 145.),
        54..=57 => (8, 240.),
        64..=67 => (16, 240.),
        53 => (32, 320.),
        62 => (128, 2.),
        63 => (256, 20.),
        58..=61 => (64, 158.),
        _ => (0, 0.),
    };
    if playing && bit != 0 && inst.flight_samples & bit == 0 && from < key && now >= key {
        inst.flight_samples |= bit;
        let xyz = |p: [f32;3]| p.map(|v| v as i32);
        forge::log::prelude::info!(
            "em241 flight slot={} clip={} key={} master={:?}/{} actor={:?} J2={:?} J19={:?}",
            inst.slot, clip, now as i32, xyz(master_pos), master_yaw, xyz(ctx.simulation_position()),
            ctx.character().joint_position(2).map(xyz), ctx.character().joint_position(19).map(xyz));
    }
    inst.previous = now;

    match inst.mode {
        Mode::Idle => {
            enter_idle(ctx, &mut inst, master_pos, master_yaw);
        }
        Mode::SyncFollow {clip:c} => {
            // `sub_8108C594` (`6:2` Awakening `clip 58..61`): `FX_1287_8` burst on `JOINT_2` at frame 158!
            if matches!(c, 58..=61) && playing && inst.burst_mask & 8 == 0 && now >= 158.0 {
                inst.burst_mask |= 8;
                let p2 = ctx
                    .character()
                    .joint_position(em241_port::JOINT_2 as u16)
                    .unwrap_or_else(|| ctx.simulation_position());
                unsafe {
                    em241_port::EFFECTS
                        .emit(em241_port::FX_1287_8, Anchor::World(p2, ctx.yaw()));
                }
            }
            // 8108C458: 30 Hz modulo 3 inside 186..320. Each helper
            // fires from J19 along J2's world yaw, not the master's yaw.
            if matches!(c,54..=57|64..=67) && playing && inst.visible==Some(true) && now>from && now>=186. && from<360. {
                let (a,b)=coop::source_span();
                for n in a as u32..b as u32 {
                    let key=from+(now-from)*(((n+1) as f32-a)/(b-a));
                    let tick=n&0xffff;
                    if (186.0..320.0).contains(&key) && tick%3==0
                        && let (Some(pos),Some(m))=(ctx.character().joint_position(19),ctx.character().joint_transform(2)) {
                        let o=mhgu_sdk::particle::transform_offset(&m,[0.;3]);
                        let d=mhgu_sdk::particle::transform_offset(&m,[0.,0.,80.]);
                        let yaw=Bearing::between_xz((o[0],o[2]),(d[0],d[2])).yaw.units();
                        coop::spit(coop::Spit{pos,yaw,clip:c,phase:master_phase,slot:inst.slot});
                    }
                    if (330.0..360.0).contains(&key) && tick%5==0
                        && let Some(parent)=ctx.character().particle_parent() {
                        let fx=if master_phase==0 {em241_port::FX_1287_2} else {em241_port::FX_1287_5};
                        unsafe{em241_port::EFFECTS.emit(fx,Anchor::Joint{parent,joint:em241_port::JOINT_19,offset:None});}
                    }
                }
            }
            if done {
                enter_idle(ctx, &mut inst, master_pos, master_yaw);
            }
        }
        Mode::SyncOnce { clip: _ } => {
            if done {
                enter_idle(ctx, &mut inst, master_pos, master_yaw);
            }
        }
        Mode::GrabApproach => {
            // 8108BA0C / 8173331C: >=320 until end. 8171B126 measures XZ only.
            if playing && now>=320.
                && find_nearest_hunter(ctx.simulation_position(),crate::port::EMD[130].floats[0]).is_some() {
                inst.mode=Mode::GrabLunge;
                inst.anchor.0=ctx.simulation_position();
                play_157(ctx,&mut inst,62,0,true);
            } else if done { enter_idle(ctx,&mut inst,master_pos,master_yaw); }
        }
        Mode::GrabLunge => {
            let mut got_prey = frontier_reaction::grabber_has_prey(actor);
            // 8108C5FA: row 40 opens at key 2. Include a frame crossing both endpoints.
            if playing && !got_prey && now>=2. && from<2.+crate::grab40::LIFE
                && let Some(h) = unsafe {Hunter::local()}
                && frontier_reaction::grab_contact(ctx, h.actor_address())
                && frontier_reaction::start_grab_carry(ctx, h.actor_address()) {
                got_prey=true;
            }
            if got_prey {
                // `sub_8108BBEA` (`3:8`): switch to `clip 63` (native LMT `dz=+13267` straight out!).
                inst.mode = Mode::GrabCarryOut;
                inst.anchor.0=ctx.simulation_position();
                play_157(ctx, &mut inst, 63, 0, true);
            } else if done {
                // Grab missed: exact MHF-Z `sub_8108B41E(53, 2, 0, 320)` resume fly-out!
                inst.mode = Mode::GrabMissReturn;
                // Rebase at the current location, do not apply keys 0..320 twice.
                let delta=offset_sample(53,320.).map(|v|-v);
                inst.anchor.0=world_offset(ctx.simulation_position(),Angle::from_units(inst.anchor.1),delta);
                play_157(ctx, &mut inst, 53, 320, true);
            }
        }
        Mode::GrabMissReturn => {
            if done {enter_idle(ctx, &mut inst, master_pos, master_yaw);}
        }
        Mode::GrabCarryOut => {
            let _ = scene_frames();
            if done {
                enter_idle(ctx, &mut inst, master_pos, master_yaw);
            }
        }
    }

    INSTANCES.with(|map| {
        map.insert(actor, inst);
    });
}
