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
static void (*original_action)(void *);
static void (*original_motion)(void *);
static int (*original_think)(void *, unsigned);

extern int shen_shot_emit(u32 actor, u32 kind, u32 sequence, u32 pitch, u32 yaw);
extern void shen_shot_retire(u32 owner);
extern void shen_shot_update(u32 owner, u32 update, u32 view);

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

int shen_sdk_think(void *actor, unsigned request) {
    if (quest_actor != actor || !shen_sdk_identity(actor))
        return original_think(actor, request);
    if (shen_m1_runtime_quest_end(&runtime, actor))
        return original_think(actor, request);
    if (death_owned(&runtime, actor) || rt_owned(&runtime, actor, 1))
        return 0;
    return original_think(actor, request);
}

void shen_sdk_action(void *actor) {
    if (quest_actor != actor || !shen_sdk_identity(actor)) {
        original_action(actor);
        return;
    }
    if (shen_m1_runtime_quest_end(&runtime, actor)) {
        shen_shot_retire((u32)actor);
        original_action(actor);
        return;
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
    shen_module_token = ++update_serial;
    if (runtime.life == RT_RUNNING && runtime.owner == (u32)actor &&
        FIELD(float, actor, 0x1c) > 0)
        shen_shot_update((u32)actor, update_serial, player_area);
    RuntimeInput input = {update_serial, 0, 0, ready};
    shen_m1_runtime_action(&runtime, actor, &input, original_action);
    if (shen_body_resource.owner == (u32)actor && runtime.life != RT_RELEASED &&
        FIELD(float, actor, 0x1c) > 0)
        shen_body_update_mask(&shen_body_binding, (u32)actor, shen_m2_body_part2_count((u32)actor));
}

int shen_sdk_motion_return(u32 caller) {
    return caller == main_base + 0x71dc0u;
}

void shen_sdk_motion(void *actor) {
    if (runtime.owner == (u32)actor && quest_actor == actor)
        shen_m1_runtime_motion(&runtime, actor);
    else
        original_motion(actor);
}

void shen_sdk_created(u32 actor) {
    if (runtime.owner) {
        shen_shot_retire(runtime.owner);
        shen_m1_runtime_destroy(&runtime, (void *)runtime.owner);
    }
    extern void shen_m2_parts_reset(void);
    shen_m2_parts_reset();
    shen_m2_reaction_reset();
    extern void shen_m2_hunters_reset(void);
    shen_m2_hunters_reset();
    shen_ai_reset(actor);
    quest_actor = (void *)actor;
}

void shen_sdk_set_hooks(void *think, void *action, void *motion) {
    original_think = think;
    original_action = action;
    original_motion = motion;
}

void shen_module_death_retire(void *actor) {
    shen_shot_retire((u32)actor);
}

typedef int (*PartDamage)(u32, u32, u32, u32);
static void (*original_visual)(void *);
static void (*original_destroy)(void *);
extern unsigned shen_m2_part_begin_hook(void *, ShenNativeHookFrame *);
extern void shen_sdk_part_end(u32, u32, int);
extern void shen_combat_visual_apply(void *);

int shen_sdk_part_damage(ShenNativeHookFrame *frame, u32 return_offset) {
    frame->r[14] = main_base + return_offset;
    shen_m2_part_begin_hook(0, frame);
    PartDamage queue_damage = (PartDamage)(main_base + 0x9d6f8);
    int effective = queue_damage(frame->r[0], frame->r[1], frame->r[2], frame->r[3]);
    shen_sdk_part_end(frame->r[0], frame->r[14], effective);
    return effective;
}

void shen_sdk_visual(void *actor) {
    if (quest_actor == actor && shen_sdk_identity(actor))
        shen_combat_visual_apply(actor);
    else
        original_visual(actor);
}

void shen_sdk_release_actor(void *actor) {
    if (quest_actor == actor) {
        shen_body_resource_release(actor);
        shen_foot_release(actor, 66);
        shen_shot_retire((u32)actor);
        shen_m1_runtime_destroy(&runtime, actor);
        quest_actor = 0;
    }
}

void shen_sdk_destroy(void *actor) {
    shen_sdk_release_actor(actor);
    original_destroy(actor);
}

int shen_sdk_destroy_tail(void *actor) {
    shen_sdk_release_actor(actor);
    return ((int (*)(void *))(main_base + 0xc9d98u))(actor);
}

void shen_sdk_set_combat_hooks(void *visual, void *destroy) {
    original_visual = visual;
    original_destroy = destroy;
}

unsigned shen_sdk_reaction(void *actor, unsigned kind) {
    return shen_m2_reaction_dispatch(actor, kind)
        ? main_base + 0x9a9c0u : main_base + 0x9a84cu;
}

unsigned shen_sdk_timeout(void *quest) {
    return shen_m1_runtime_timeout(&runtime, quest)
        ? main_base + 0x3a0668u : main_base + 0x3a0830u;
}

unsigned shen_sdk_corpse(void *actor, unsigned (*original)(void *)) {
    return shen_gu_death_corpse(actor, original);
}

static void (*original_camera_update)(void *);
static void (*original_camera_reset)(void *);

void shen_sdk_set_camera_hooks(void *update, void *reset) {
    original_camera_update = update;
    original_camera_reset = reset;
}

void shen_sdk_camera_update(void *camera) {
    unsigned caller = (unsigned)__builtin_return_address(0);
    original_camera_update(camera);
    if (caller == main_base + 0x21b00u)
        shen_intro_camera_sampled(camera);
}

void shen_sdk_camera_reset(void *camera) {
    shen_intro_camera_reset(camera, (unsigned)__builtin_return_address(0));
    original_camera_reset(camera);
}

unsigned shen_sdk_corpse_continue(void) {
    return main_base + 0xa1a28u;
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
    return quest && FIELD(u32, quest, 0xe0) == SHEN_QUEST_ID && desc &&
        FIELD(u8, desc, 16) == 61u && scene && FIELD(u8, scene, 0x48) == 2u;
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

static unsigned (*original_reward)(unsigned, unsigned, const unsigned char *, unsigned);

void shen_sdk_set_reward_hook(void *reward) {
    original_reward = reward;
}

unsigned shen_sdk_reward(unsigned output, unsigned slot, const unsigned char *pool, unsigned count) {
    u32 quest = FIELD(u32, main_base, 0x188ad90);
    if (quest && FIELD(u32, quest, 0xe0) == SHEN_QUEST_ID && output && pool &&
        slot == 0 && count >= 5 && count <= 8) {
        unsigned first = FIELD(u16, pool, 2);
        if ((first == 6006 || first == 6011) && pool[20] == 255) {
            unsigned i = 0;
            while (i < 5 && pool[4*i] == 20 && pool[4*i+1] == 1 &&
                   FIELD(u16, pool, 4*i+2) == first+i) ++i;
            u16 *items = FIELD(u16 *, output, 0);
            if (i == 5 && items) {
                for (i = 0; i < 5; ++i) {
                    items[2*i] = first+i;
                    items[2*i+1] = 1;
                }
                return 5;
            }
        }
    }
    return original_reward(output, slot, pool, count);
}
