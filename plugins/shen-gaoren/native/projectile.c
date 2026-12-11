/* FU event motion and gate, with native swept contact submitted through MPJ1. */
#include "stage-m1/event3_runtime.h"
#include "behavior-core/gu_shen_attachment.c"
#include "stage-m4/projectile_ground.c"
#include "stage-m4/projectile_runtime.c"

extern void shen_fx_preload(void);

#define AT(type, addr, off) (*(type volatile *)((unsigned)(addr) + (off)))
#define MAX_SHOTS 16
extern unsigned shen_game_base;
extern int shen_sdk_floor(unsigned actor, const float *position, float *height);
extern int shen_sdk_projectile_submit(unsigned owner, const void *sweeps, unsigned count);
extern int shen_sdk_projectile_result(unsigned owner, unsigned id, unsigned generation);
extern int shen_sdk_projectile_release(unsigned owner);
typedef float (__attribute__((pcs("aapcs-vfp"))) *NativeTrig)(float);

typedef struct {
    unsigned id, generation, area, hts, group;
    unsigned char row[56];
    float previous[3], current[3], scale;
    unsigned short power, amount;
    unsigned flags;
    float delay, duration;
    unsigned targets, monster_reaction;
} Sweep;
_Static_assert(sizeof(Sweep) == 128, "MPJ1 sweep ABI");

typedef struct {
    ShenEvent3State flight;
    ShenProjectileVisual visual;
    unsigned generation, area, live, accepted, submitted;
} Shot;

typedef struct {
    Shot shots[MAX_SHOTS];
    unsigned owner, generation, hds, hts, retiring, update;
} ProjectileState;
static ProjectileState state;

static float sine(float rad) {
    return ((NativeTrig)(shen_game_base + 0x13efde8u))(rad);
}
static float cosine(float rad) {
    return ((NativeTrig)(shen_game_base + 0x13efdf4u))(rad);
}

static int ground(void *user, const float *position, float *height) {
    Shot *shot = user;
    if (shot->area == 5)
        return shen_projectile_stage12_ground(position, 1.f, height);
    return shen_sdk_floor(state.owner, position, height);
}

static unsigned load(unsigned dti, const char *name) {
    unsigned mgr = AT(unsigned, shen_game_base, 0x2126a64);
    if (!mgr) return 0;
    unsigned entry = AT(unsigned, AT(unsigned, mgr, 0), 0x30);
    return ((unsigned (*)(unsigned, unsigned, const char *, unsigned))entry)(
        mgr, shen_game_base + dti, name, 1);
}

static void release_resource(unsigned res) {
    if (res) ((void (*)(unsigned))(shen_game_base + 0x887660u))(res);
}

static void present(void *user, const ShenEvent3State *flight, unsigned phase, unsigned mode) {
    Shot *shot = user;
    unsigned view = ((unsigned (*)(void))(shen_game_base + 0x4971cu))();
    if (phase == E3_PRESENT_CHILDREN) {
        shen_projectile_visual_step(&shot->visual, flight->position, flight->subtype, shot->area == view);
        return;
    }
    if (shot->area != view) return;
    ShenSecondaryEvent event = {
        .owner = state.owner, .phase = phase, .subtype = flight->subtype,
        .event_area = shot->area, .view_area = view, .mode = mode,
        .pitch = shot->visual.pitch, .yaw = shot->visual.yaw,
        .counter = flight->counter, .unit = 1.f,
    };
    const float *position = phase == E3_PRESENT_CONTACT
        ? flight->contact_position : flight->position;
    for (unsigned i = 0; i < 3; ++i) event.position[i] = position[i];
    shen_secondary_event(&event);
}

static unsigned move(Shot *shot) {
    unsigned live = shen_event3_move_present(&shot->flight, 1.f, ground, shot, present, shot) != 0;
    if (!live) shen_projectile_visual_stop(&shot->visual);
    return live;
}

static int get_row(Sweep *sweep) {
    if (!state.hds)
        state.hds = load(0x1892448u, "shell\\fu_fortress\\shen\\event3_hitdata");
    if (!state.hts)
        state.hts = load(0x1857810u, "shell\\fu_fortress\\shen\\event3_hitsize");
    if (!state.hds || !state.hts ||
        (AT(unsigned, state.hds, 0x50) & 0x51u) != 1 ||
        (AT(unsigned, state.hts, 0x50) & 0x51u) != 1)
        return 0;
    unsigned entry = AT(unsigned, AT(unsigned, state.hds, 0), 0x44);
    const unsigned char *row = ((const unsigned char *(*)(unsigned, unsigned))entry)(state.hds, 0);
    if (!row) return 0;
    for (unsigned i = 0; i < sizeof(sweep->row); ++i)
        sweep->row[i] = row[i];
    sweep->hts = state.hts;
    return 1;
}

int shen_shot_emit(unsigned actor, unsigned subtype, unsigned sequence, unsigned pitch, unsigned yaw) {
    if (state.retiring || (state.owner && state.owner != actor)) return 0;
    state.owner = actor;
    Shot *shot = 0;
    for (unsigned i = 0; i < MAX_SHOTS; ++i)
        if (!state.shots[i].live && !state.shots[i].submitted) {
            shot = &state.shots[i];
            break;
        }
    if (!shot) return 0;

    ShenEvent3Seed seed = {.pitch = pitch, .world_unit = 1.f, .subtype = subtype, .sequence = sequence};
    if (subtype == 8) {
        seed.yaw = yaw;
    } else {
        float matrix[16];
        ((void (*)(unsigned, unsigned, float *))(shen_game_base + 0xc1660))(actor, 143, matrix);
        if (!shen_attachment_point(matrix, 1.f, seed.position)) return 0;
        unsigned record = AT(unsigned, actor, 0x1428);
        if (!record) return 0;
        seed.yaw = AT(unsigned, record, 0x54) + (yaw & 65535u);
    }
    shot->area = subtype == 8 ? 5 : AT(unsigned char, actor, 0x1054);
    if (!shen_event3_initialize(&shot->flight, &seed, sine, cosine)) return 0;
    float landing[3] = {
        shot->flight.target[0], shot->flight.target[1] + 20.f, shot->flight.target[2],
    };
    shen_projectile_visual_begin(&shot->visual, subtype, landing, seed.pitch, seed.yaw);
    shot->accepted = shot->submitted = 0;
    if (++state.generation == 0) ++state.generation;
    shot->generation = state.generation;
    shot->live = move(shot);
    return shot->live;
}

void shen_shot_retire(unsigned owner) {
    if (!owner || state.owner != owner || state.retiring) return;
    state.retiring = 1;
    for (unsigned i = 0; i < MAX_SHOTS; ++i)
        shen_projectile_visual_stop(&state.shots[i].visual);
    shen_secondary_owner_stop(owner);
}

void shen_shot_scan(unsigned active_owner, unsigned update) {
    if (active_owner) shen_fx_preload();
    if (!state.owner) return;
    if (active_owner != state.owner) shen_shot_retire(state.owner);
    if (state.retiring) {
        if (shen_sdk_projectile_release(state.owner)) {
            release_resource(state.hds);
            release_resource(state.hts);
            unsigned generation = state.generation;
            state = (ProjectileState){.generation = generation};
        }
        return;
    }
    if (state.update == update) return;
    state.update = update;
    shen_secondary_owner_step(state.owner, update);
    Sweep batch[MAX_SHOTS];
    Sweep native = {0};
    unsigned count = 0;
    int resources = get_row(&native);
    for (unsigned i = 0; i < MAX_SHOTS; ++i) {
        Shot *shot = &state.shots[i];
        if (!shot->live) continue;
        shot->live = move(shot);
        if (!shot->live) continue;
        shen_event3_descriptor(&shot->flight);
        if (!resources || shot->accepted || shot->flight.phase != 2) continue;
        Sweep *sweep = &batch[count++];
        *sweep = native;
        sweep->id = i + 1;
        sweep->generation = shot->generation;
        sweep->area = shot->area;
        sweep->scale = 1.f;
        unsigned power = 0;
        if (!shen_event3_attack_power(6.2f, shot->flight.percent77, &power)) {
            --count;
            continue;
        }
        if (shot->flight.subtype != 3) power = (unsigned)(150.f * 6.2f);
        sweep->power = power;
        sweep->amount = power;
        sweep->duration = 1.f;
        sweep->targets = 31;
        sweep->monster_reaction = 255;
        for (unsigned axis = 0; axis < 3; ++axis) {
            sweep->previous[axis] = shot->flight.previous[axis];
            sweep->current[axis] = shot->flight.position[axis];
        }
    }
    if (shen_sdk_projectile_submit(state.owner, batch, count))
        for (unsigned i = 0; i < count; ++i)
            state.shots[batch[i].id - 1].submitted = 1;
}

void shen_shot_result(void) {
    if (!state.owner || state.retiring) return;
    for (unsigned i = 0; i < MAX_SHOTS; ++i) {
        Shot *shot = &state.shots[i];
        if (!shot->submitted) continue;
        shot->submitted = 0;
        int hit = shen_sdk_projectile_result(state.owner, i + 1, shot->generation);
        if (hit == 2) {
            shot->accepted = 1;
            shen_event3_hit_context(&shot->flight);
        }
    }
}
