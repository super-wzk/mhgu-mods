/* Compile the legacy controller and its ABI in the same translation unit. */
#include "stage-m1/runtime_bridge.c"
#include "stage-m1/native_shell.h"
#include "stage-m3a/body_adapter.h"
#include "stage-m3a/body_resource.h"

static GuM1Runtime runtime;
unsigned char *shen_module_runtime = (unsigned char *)&runtime;
unsigned shen_module_token, shen_module_ready;
volatile unsigned shen_test_red_legs;
u32 shen_game_base;
#define main_base shen_game_base
volatile unsigned shen_test_start_area, shen_test_initial_hp;
static void *quest_actor;
static u32 update_serial;
/* The FU controller consumes a whole logic + root pair, including discrete
 * yaw, foot contacts and missiles. One pair costs two GU 60 Hz units.
 * Keep the first pose immediate, then wait until the next interval starts.
 * A long update keeps its debt: the native 71DBC wrapper can consume only
 * one pending sample per pass. Never run two actions against one motion. */
#define SHEN_GU_UNITS_PER_STEP 2.0f
static float shen_scene_credit;
static u32 spawn_set_id, spawn_revision, spawn_bound;
static void (*original_motion)(void *);

#define RVA_COMMON_LARGE_VT 0x1734d44u
#define RVA_COMMON_DTOR_0   0x0c9d98u
#define RVA_COMMON_DTOR_1   0x0c9e80u
#define RVA_COMMON_SLOT125  0x06d6f4u
#define RVA_COMMON_SLOT132  0x06bf28u
#define RVA_COMMON_SLOT253  0x07ff90u
#define RVA_COMMON_SLOT264  0x0ac6c4u
#define RVA_UENEMY_END_ACT  0x075224u

extern int shen_shot_emit(u32 actor, u32 kind, u32 sequence, u32 pitch, u32 yaw);
extern void shen_shot_retire(u32 owner);
extern void shen_shot_update(u32 owner, u32 update, u32 view);
extern void shen_intro_reset_scene(void);
extern void shen_combat_visual_apply(void *);

static int emit_event(void *user, void *actor, const struct Event *event) {
    (void)user;
    return shen_shot_emit((u32)actor, event->kind, event->variant, event->angle90, event->yaw_offset);
}

void shen_sdk_init(u32 base) {
    main_base = base;
    RuntimeConfig config = {RUNTIME_ABI, base, emit_event, 0,
                            DEBUG_FIXED_FU_INCREMENT, 2.0f, 2};
    shen_module_ready = shen_m1_runtime_init(&runtime, &config);
}

void shen_sdk_original_motion(void *actor) {
    original_motion(actor);
}

/* Private CommonLarge vtable slot 253 (0x7FF90 = uEnemy::isDead): ONLY return 1
 * when called from 0x82538 (LR == 0x82554) so autonomous thinking skips EMC
 * without installing a global 0x82538 hook. All other ~30 callers of isDead()
 * (attacks 0x7E104, damage 0x97EA4, visibility 0xAF21C, etc.) run real 0x7FF90. */
static int shen_cl_think_253(void *actor) {
    u32 caller = (u32)__builtin_return_address(0);
    if (caller == main_base + 0x82554u &&
        quest_actor == actor && shen_sdk_identity(actor)) {
        if (!shen_m1_runtime_quest_end(&runtime, actor) &&
            (death_owned(&runtime, actor) || rt_owned(&runtime, actor, 1)))
            return 1;
    }
    return ((int (*)(void *))(main_base + RVA_COMMON_SLOT253))(actor);
}

/* Private CommonLarge vtable slot 125 (0x6D6F4): runs at exact 0xA5CB4 timing
 * inside 0xA59FC -> 0xA5C40, before 0x71DBC root-motion and 0xAE228 bones.
 * Zero Daimyo (0xDC3900) calls or host fallbacks. */
static void shen_cl_action_125(void *actor) {
    if (quest_actor != actor || !shen_sdk_identity(actor))
        return;
    if (shen_m1_runtime_quest_end(&runtime, actor)) {
        shen_shot_retire((u32)actor);
        return;
    }
    u8 cat = FIELD(u8, actor, 0x73e0);
    if (cat == 13u) {
        /* CommonLarge spawn state: exit via universal endAction (0x75224 -> 0:0). */
        ((void (*)(void *))(main_base + RVA_UENEMY_END_ACT))(actor);
        return;
    }
    if ((runtime.life == RT_EMPTY || runtime.life == RT_RESERVED || runtime.life == RT_WAITING) &&
        FIELD(u16, actor, 0x73e0) != 0u && cat != 11u && cat != 12u) {
        u32 rec = FIELD(u32, actor, 0x1428);
        if (rec && FIELD(int, rec, 0x370) > 0) {
            ((void (*)(void *))(main_base + RVA_UENEMY_END_ACT))(actor);
            return;
        }
    }
    unsigned player_area = ((unsigned (*)(void))(main_base + 0x4971c))();
    unsigned scene = FIELD(unsigned, main_base + 0x188ca48, 0);
    unsigned mode = scene ? FIELD(unsigned, scene, 28) : 0;
    unsigned area_offset = mode == 5 || mode == 6 || mode == 8 ? 73 : 77;
    unsigned ready = scene && FIELD(u8, scene, area_offset) == 1 && player_area == 1 && shen_intro_scene_ready();
    if (runtime.owner == (u32)actor && runtime.life != RT_RELEASED &&
        FIELD(float, actor, 0x1c) > 0) {
        u32 rec = FIELD(u32, actor, 0x1428);
        if (rec && FIELD(int, rec, 0x370) > 0)
            shen_body_resource_apply(main_base, actor);
    }
    float dt = FIELD(float, actor, 0x1c);
    if (__builtin_isfinite(dt) && dt > 0.f) {
        /* Waiting/claim and the initial death handoff must run immediately.
         * No elapsed time from loading or an earlier phase is replayed. */
        int dying = death_owned(&runtime, actor);
        int running = runtime.life == RT_RUNNING && runtime.owner == (u32)actor && cat == 0;
        if (!running && !dying)
            shen_scene_credit = 0.f;
        shen_scene_credit += dt;
        if (shen_scene_credit <= 0.f) {
            if (running && rt_owned(&runtime, actor, 0))
                stop_host(&runtime.driver.control.gu, actor);
            return;
        }
        shen_scene_credit -= SHEN_GU_UNITS_PER_STEP;
    }
    shen_module_token = ++update_serial;
    if (runtime.life == RT_RUNNING && runtime.owner == (u32)actor &&
        FIELD(float, actor, 0x1c) > 0)
        shen_shot_update((u32)actor, update_serial, player_area);
    RuntimeInput input = {update_serial, 0, 0, ready};
    shen_m1_runtime_action(&runtime, actor, &input, 0);
    if (shen_body_resource.owner == (u32)actor && runtime.life != RT_RELEASED &&
        FIELD(float, actor, 0x1c) > 0)
        shen_body_update_mask(&shen_body_binding, (u32)actor, shen_m2_body_part2_count((u32)actor));
}

/* Private CommonLarge vtable slot 132 (0x6BF28): called at 0xAE858 & 0xAF2C4. */
static void shen_cl_visual_132(void *actor) {
    if (quest_actor == actor && shen_sdk_identity(actor))
        shen_combat_visual_apply(actor);
}

/* Private CommonLarge vtable slot 264 (0xAC6C4): called at 0xA19F8 & 0x9EFD0. */
static unsigned shen_cl_corpse_264(void *actor) {
    return shen_gu_death_corpse(actor, (unsigned (*)(void *))(main_base + RVA_COMMON_SLOT264));
}

void shen_sdk_release_actor(void *actor);

static int shen_cl_dtor_0(void *actor) {
    shen_sdk_release_actor(actor);
    return ((int (*)(void *))(main_base + RVA_COMMON_DTOR_0))(actor);
}

static void shen_cl_dtor_1(void *actor) {
    shen_sdk_release_actor(actor);
    ((void (*)(void *))(main_base + RVA_COMMON_DTOR_1))(actor);
}

static int shen_bind_common_large_vtable(u32 actor) {
    if (!actor || !main_base) return 0;
    u32 *parent = (u32 *)(main_base + RVA_COMMON_LARGE_VT);
    u32 *table = *(u32 **)actor;
    if (!table || table == parent || table[5] == parent[5]) return 0;
    const struct { u32 slot; u32 fn; } slots[6] = {
        {   0u, (u32)shen_cl_dtor_0 },
        {   1u, (u32)shen_cl_dtor_1 },
        { 125u, (u32)shen_cl_action_125 },
        { 132u, (u32)shen_cl_visual_132 },
        { 253u, (u32)shen_cl_think_253 },
        { 264u, (u32)shen_cl_corpse_264 },
    };
    for (unsigned i = 0; i < 6u; i++) {
        u32 cur = table[slots[i].slot];
        if (cur != parent[slots[i].slot] && cur != slots[i].fn)
            return 0;
    }
    for (unsigned i = 0; i < 6u; i++) {
        if (table[slots[i].slot] != slots[i].fn)
            __atomic_store_n(table + slots[i].slot, slots[i].fn, __ATOMIC_RELEASE);
    }
    return 1;
}

int shen_sdk_motion_return(u32 caller) {
    return caller == main_base + 0x71dc0u;
}

void shen_sdk_motion(void *actor) {
    if (runtime.owner == (u32)actor && quest_actor == actor) {
        /* 71D9C clears root-disable on every GU pass. Retain the owned pose
         * on intervening passes without replaying the last root or end pulse.
         * The bridge still validates lifetime and handles native handback. */
        int held = (runtime.life == RT_RUNNING && !runtime.driver.pending) ||
                   (death_owned(&runtime, actor) && !shen_death_runtime.driver.pending);
        int result = shen_m1_runtime_motion(&runtime, actor);
        if (held && result != DRIVER_NO_WORK && FIELD(float, actor, 0x1c) > 0.f) {
            FIELD(u32, actor, 0x4bc) |= 1u;
            FIELD(u32, actor, 0x4a8) |= 1u;
            FIELD(float, actor, 0x4c8) = 0.f;
            FIELD(u16, actor, 0x4b6) &= ~4u;
        }
    } else
        original_motion(actor);
}

int shen_sdk_created(u32 actor) {
    if (runtime.owner) {
        shen_shot_retire(runtime.owner);
        shen_m1_runtime_destroy(&runtime, (void *)runtime.owner);
    }
    shen_intro_reset_scene();
    extern void shen_m2_parts_reset(void);
    shen_m2_parts_reset();
    shen_m2_reaction_reset();
    extern void shen_m2_hunters_reset(void);
    shen_m2_hunters_reset();
    shen_ai_reset(actor);
    shen_scene_credit = 0.f;
    quest_actor = (void *)actor;
    spawn_set_id = 0;
    spawn_revision = 0;
    spawn_bound = 0;
    return shen_bind_common_large_vtable(actor);
}

void shen_sdk_on_spawn(u32 actor, u32 set_id, u32 revision) {
    if (!actor || !shen_sdk_identity((void *)actor)) return;
    if (quest_actor != (void *)actor ||
        (spawn_bound && (spawn_set_id != set_id || spawn_revision != revision))) {
        shen_sdk_created(actor);
    }
    spawn_set_id = set_id;
    spawn_revision = revision;
    spawn_bound = 1;
}

/* 0 = Native, 1 = Block, 2 = Replace with (0, 0) */
u32 shen_sdk_action_request(u32 actor, u8 group, u8 slot) {
    if (quest_actor != (void *)actor || !shen_sdk_identity((void *)actor))
        return 0u;
    if (group == 0u && slot == 0u) return 0u;
    if (group == 0u && slot == 1u) return 2u;
    if (group == 11u && slot <= 1u) return 0u;
    if (group == 12u && slot == 255u) return 0u;
    if (group == 13u) return 0u;
    return 1u;
}

void shen_sdk_retire_if_absent(u32 active_actor) {
    if (quest_actor && (u32)quest_actor != active_actor) {
        shen_sdk_release_actor(quest_actor);
    }
    if (!active_actor) {
        shen_intro_reset_scene();
    }
}

void shen_sdk_set_motion_hook(void *motion) {
    original_motion = motion;
}

void shen_module_death_retire(void *actor) {
    shen_shot_retire((u32)actor);
}

typedef int (*PartDamage)(u32, u32, u32, u32);
typedef void (*PartDamageObserver)(const u32 *hit, int effective);
static PartDamageObserver part_damage_observer;
extern unsigned shen_m2_part_begin_hook(void *, ShenNativeHookFrame *);
extern void shen_sdk_part_end(u32, u32, int);

unsigned shen_attach_part_damage(PartDamageObserver callback) {
    if (!callback || (part_damage_observer && part_damage_observer != callback))
        return 0;
    part_damage_observer = callback;
    return 1;
}

int shen_sdk_part_damage(ShenNativeHookFrame *frame, u32 return_offset) {
    u32 site = return_offset - 4u;
    u32 hit[6] = {
        frame->r[0], frame->r[1], frame->r[2],
        frame->r[3], frame->r[6], site
    };
    frame->r[14] = main_base + return_offset;
    shen_m2_part_begin_hook(0, frame);
    PartDamage queue_damage = (PartDamage)(main_base + 0x9d6f8);
    int effective = queue_damage(frame->r[0], frame->r[1], frame->r[2], frame->r[3]);
    shen_sdk_part_end(frame->r[0], frame->r[14], effective);
    if (part_damage_observer &&
        (site == 0x171b70u || site == 0x174208u || site == 0x17777cu)) {
        part_damage_observer(hit, effective);
    }
    return effective;
}

void shen_sdk_release_actor(void *actor) {
    if (quest_actor == actor) {
        shen_body_resource_release(actor);
        shen_foot_release(actor, 66);
        shen_shot_retire((u32)actor);
        shen_m1_runtime_destroy(&runtime, actor);
        shen_intro_reset_scene();
        shen_scene_credit = 0.f;
        quest_actor = 0;
        spawn_bound = 0;
    }
}

unsigned shen_sdk_reaction(void *actor, unsigned kind) {
    return shen_m2_reaction_dispatch(actor, kind)
        ? main_base + 0x9a9c0u : main_base + 0x9a84cu;
}

#include "ashen_route.c"
unsigned shen_sdk_timeout(void *quest) {
    if(quest && FIELD(unsigned,quest,0xe0)==ASH_QUEST_ID)
        return main_base+(ash_repel(quest)?0x3a0668u:0x3a0830u);
    return shen_m1_runtime_timeout(&runtime, quest)
        ? main_base + 0x3a0668u : main_base + 0x3a0830u;
}

static void (*original_camera_update)(void *);
static void (*original_camera_reset)(void *);

void shen_sdk_set_camera_hooks(void *update, void *reset) {
    original_camera_update = update;
    original_camera_reset = reset;
}

/* Same decay, distance and sign as Yama 74. Apply only on the scene camera
 * after 1DE34 and before 1C4AC. Presentation never advances the FU clock. */
static void shen_apply_step(void *camera) {
    static const float wave[30]={0.00000000f,0.62803147f,-1.25434156f,-1.87721358f,2.49494029f,3.10582854f,-3.70820393f,-4.30041539f,4.88083972f,5.44788600f,-6.00000000f,-6.53566842f,7.05342303f,7.55184469f,-8.02956728f,-8.48528137f,8.91773791f,9.32575154f,-9.70820393f,-10.06404682f,10.39230485f,10.69207829f,-10.96254549f,-11.20296512f,11.41267820f,11.59110992f,-11.73777121f,-11.85226009f,11.93426274f,11.98355442f};
    unsigned tick=shen_feedback.remaining;
    if(!tick || !quest_actor || shen_feedback.owner!=(unsigned)quest_actor ||
       shen_intro_scene.camera!=(unsigned)camera || !shen_intro_scene.player ||
       shen_intro_scene.player_area!=shen_feedback.area ||
       shen_intro_scene.scene_area!=shen_feedback.area ||
       FIELD(unsigned,camera,0x85c)!=shen_intro_scene.player ||
       !intro_transition_finished())return;
    unsigned rec=FIELD(unsigned,quest_actor,0x1428);
    if(!rec || FIELD(int,rec,0x370)<=0)return;
    float d2=0;
    for(unsigned k=0;k<3;k++) {
        float dx=FIELD(float,camera,0x40+4*k)-shen_feedback.origin[k];
        d2+=dx*dx;
    }
    if(!(d2<4000000.f))return;
    float dist;
    __asm__("vsqrt.f32 %0,%1" : "=t"(dist) : "t"(d2));
    float height=wave[tick]*(1.f-dist/2000.f);
    FIELD(float,camera,0x44)+=height;
    FIELD(float,camera,0x64)+=height;
}
void shen_sdk_camera_update(void *camera) {
    unsigned caller = (unsigned)__builtin_return_address(0);
    original_camera_update(camera);
    if (caller == main_base + 0x21b00u) {
        shen_intro_camera_sampled(camera);
        shen_apply_step(camera);
    }
}

void shen_sdk_camera_reset(void *camera) {
    if(shen_intro_scene.camera==(unsigned)camera)shen_feedback.remaining=0;
    shen_intro_camera_reset(camera, (unsigned)__builtin_return_address(0));
    original_camera_reset(camera);
}

extern unsigned shen_m2_hp_hit_hook(void *, ShenNativeHookFrame *);
extern unsigned shen_m2_hp_poison_hook(void *, ShenNativeHookFrame *);

unsigned shen_sdk_hp_hit(void *unused, ShenNativeHookFrame *frame) {
    (void)unused;
    shen_m2_hp_hit_hook(0, frame);
    return (int)frame->r[1] > 0 ? main_base + 0x98cbcu : main_base + 0x98c3cu;
}

unsigned shen_sdk_hp_poison(void *unused, ShenNativeHookFrame *frame) {
    (void)unused;
    shen_m2_hp_poison_hook(0, frame);
    frame->cpsr = (frame->cpsr & ~((1u << 31) | (1u << 30))) | ((frame->r[0] & 1u) ? 0 : 1u << 30);
    return main_base + 0x98b64u;
}

extern unsigned shen_body_damage_hook(void *, ShenNativeHookFrame *);

unsigned shen_sdk_body_damage(void *unused, ShenNativeHookFrame *frame) {
    unsigned next = shen_body_damage_hook(unused, frame);
    if (next == main_base + 0x9813cu) {
        frame->r[0] = frame->r[9];
        return next + 4;
    }
    return next;
}

unsigned shen_sdk_foot_result(void *unused, ShenNativeHookFrame *frame) {
    (void)unused;
    shen_foot_result((void *)frame->r[8], frame->r[0], (void *)frame->r[9]);
    frame->r[1] = FIELD(u32, frame->r[13], 0x44);
    frame->r[0] &= 0x8000u;
    return main_base + 0x179740u;
}

int shen_facility_scope(void) {
    u32 quest = FIELD(u32, main_base, 0x188ad90);
    u32 desc = quest ? FIELD(u32, quest, 164) : 0;
    u32 scene = FIELD(u32, main_base, 0x188ca48);
    return quest && old_fort_quest(FIELD(u32, quest, 0xe0)) && desc &&
        FIELD(u8, desc, 16) == 51u && scene && FIELD(u8, scene, 0x48) == 2u;
}

/* hud_gu.py authored the atlas at a 60000-unit span and the detail textures
 * with the day m01 DEC records. GU loads the same textures through carrier 2.
 * These two HUD virtuals write pixel offsets from the centre of the texture.
 * Keep GU's overview area lookup (including its r3 area argument). */
typedef void (*MapProject)(u32 hud, const float *world, float *pixel, u32 area);

void shen_map_overview(u32 hud, const float *world, float *pixel, u32 area) {
    ((MapProject)(main_base + 0x61bde8))(hud, world, pixel, area);
    if (FIELD(u32, hud, 0x94) != 2 || !shen_facility_scope()) return;
    u32 rec = FIELD(u32, hud, 0xe0);
    for (unsigned axis = 0; axis < 2; ++axis) {
        float scale = FIELD(float, hud, 0x70 + 4 * axis);
        if (scale > 0.f) {
            float bias = 2.f * FIELD(float, rec, 0x3c + 4 * axis);
            pixel[axis] = (pixel[axis] - bias) * ((256.f / 60000.f) / scale);
        }
    }
}

void shen_map_detail(u32 hud, const float *world, float *pixel, u32 arg) {
    u32 area = FIELD(u32, hud, 0x98);
    if (FIELD(u32, hud, 0x94) != 2 || area >= 7 || !shen_facility_scope()) {
        ((MapProject)(main_base + 0x61cacc))(hud, world, pixel, arg);
        return;
    }
    u32 rec = FIELD(u32, main_base, 0x1774dec + (14 + area) * 4);
    float scale = FIELD(float, rec, 0x2c) * (128.f / 10000.f);
    float z = world[2];
    pixel[0] = world[0] * scale + 2 * FIELD(short, rec, 0x30);
    pixel[1] = z * scale + 2 * FIELD(short, rec, 0x32);
}

extern unsigned shen_castle_rows_hook(void *, ShenNativeHookFrame *);
extern unsigned shen_castle_detail_hook(void *, ShenNativeHookFrame *);
extern unsigned shen_castle_items_hook(void *, ShenNativeHookFrame *);

unsigned shen_sdk_castle_rows(void *unused, ShenNativeHookFrame *frame) {
    unsigned next = shen_castle_rows_hook(unused, frame);
    if (next == main_base + 0x57ad94u) {
        frame->r[0] = FIELD(u32, main_base, 0x57af70);
        next += 4;
    }
    return next;
}

unsigned shen_sdk_castle_detail(void *unused, ShenNativeHookFrame *frame) {
    unsigned next = shen_castle_detail_hook(unused, frame);
    if (next == main_base + 0x615380u) {
        frame->r[1] = 1;
        next += 4;
    }
    return next;
}

unsigned shen_sdk_castle_items(void *unused, ShenNativeHookFrame *frame) {
    unsigned next = shen_castle_items_hook(unused, frame);
    if (next == main_base + 0x6242d8u) {
        frame->r[1] = 7;
        next += 4;
    }
    return next;
}

typedef void (*DamageEndObserver)(u32 actor);
static DamageEndObserver damage_end_observer;

unsigned shen_attach_damage_end(DamageEndObserver callback) {
    if (!callback || (damage_end_observer && damage_end_observer != callback))
        return 0;
    damage_end_observer = callback;
    return 1;
}

void shen_sdk_damage_end(u32 actor) {
    if (damage_end_observer)
        damage_end_observer(actor);
}
