/* FU event motion and gate, with native swept contact submitted through MonsterWorldAttack. */
#include "stage-m1/event3_runtime.h"
#include "behavior-core/gu_shen_attachment.c"
#include "stage-m4/projectile_ground.c"
#include "stage-m4/projectile_runtime.c"

extern void shen_fx_preload(void);

#define AT(type, addr, off) (*(type volatile *)((unsigned)(addr) + (off)))
#define MAX_SHOTS 16
extern unsigned shen_game_base;
extern int shen_sdk_floor(unsigned actor, const float *position, float *height);
extern unsigned shen_sdk_attack_spawn(unsigned owner, unsigned hts, const void *row);
extern void shen_sdk_attack_sweep(unsigned owner, unsigned id, const void *sweep);
extern int shen_sdk_attack_contact(unsigned owner, unsigned id);
extern void shen_sdk_attack_cancel(unsigned owner, unsigned id);
typedef float (__attribute__((pcs("aapcs-vfp"))) *NativeTrig)(float);

typedef struct {
    float previous[3], current[3], radius, duration;
    unsigned short power, amount;
    unsigned status_flags;
} Sweep;
_Static_assert(sizeof(Sweep) == 40, "MWS1 sweep ABI");

typedef struct {
    ShenEvent3State flight;
    ShenProjectileVisual visual;
    unsigned attack, area, live, accepted;
} Shot;

typedef struct {
    Shot shots[MAX_SHOTS];
    unsigned owner, hds, hts, view;
} ProjectileState;
static ProjectileState state;

typedef struct {
    Shot *shot;
    unsigned view;
} ShotPresentation;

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
    const ShotPresentation *presentation = user;
    Shot *shot = presentation->shot;
    unsigned view = presentation->view;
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

static unsigned move(Shot *shot, unsigned view) {
    ShotPresentation presentation = {shot, view};
    unsigned live = shen_event3_move_present(&shot->flight, 1.f, ground, shot, present, &presentation) != 0;
    if (!live) shen_projectile_visual_stop(&shot->visual);
    return live;
}

static const unsigned char *get_row(void) {
    if (!state.hds)
        state.hds = load(0x1892448u, "shell\\fu_fortress\\shen\\event3_hitdata");
    if (!state.hts)
        state.hts = load(0x1857810u, "shell\\fu_fortress\\shen\\event3_hitsize");
    if (!state.hds || !state.hts ||
        (AT(unsigned, state.hds, 0x50) & 0x51u) != 1 ||
        (AT(unsigned, state.hts, 0x50) & 0x51u) != 1)
        return 0;
    unsigned entry = AT(unsigned, AT(unsigned, state.hds, 0), 0x44);
    return ((const unsigned char *(*)(unsigned, unsigned))entry)(state.hds, 0);
}

int shen_shot_emit(unsigned actor, unsigned subtype, unsigned sequence, unsigned pitch, unsigned yaw) {
    if (state.owner && state.owner != actor) return 0;
    state.owner = actor;
    Shot *shot = 0;
    for (unsigned i = 0; i < MAX_SHOTS; ++i)
        if (!state.shots[i].live) {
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
    shot->accepted = 0;
    unsigned view = ((unsigned (*)(void))(shen_game_base + 0x4971cu))();
    shot->live = move(shot, view);
    return shot->live;
}

static void cancel(Shot *shot) {
    if (!shot->attack) return;
    shen_sdk_attack_cancel(state.owner, shot->attack);
    shot->attack = 0;
}

void shen_shot_retire(unsigned owner) {
    if (!owner || state.owner != owner) return;
    for (unsigned i = 0; i < MAX_SHOTS; ++i) {
        cancel(&state.shots[i]);
        shen_projectile_visual_stop(&state.shots[i].visual);
    }
    shen_secondary_owner_stop(owner);
    release_resource(state.hds);
    release_resource(state.hts);
    state = (ProjectileState){0};
}

void shen_shot_update(unsigned actor, unsigned update, unsigned view) {
    shen_fx_preload();
    if (state.owner != actor) return;

    if (state.view != view) {
        shen_secondary_owner_stop(actor);
        state.view = view;
    }
    shen_secondary_owner_step(actor, update);
    unsigned area = AT(unsigned char, actor, 0x1054);
    for (unsigned i = 0; i < MAX_SHOTS; ++i) {
        Shot *shot = &state.shots[i];
        if (!shot->live) continue;
        if (shot->attack && shen_sdk_attack_contact(actor, shot->attack) == 2) {
            shot->accepted = 1;
            shen_event3_hit_context(&shot->flight);
            cancel(shot);
        }
        shot->live = move(shot, view);
        if (shot->live) shen_event3_descriptor(&shot->flight);
        if (!shot->live || shot->flight.phase != 2 || shot->area != area) {
            cancel(shot);
            continue;
        }
        if (shot->accepted) continue;

        unsigned power = 0;
        if (!shen_event3_attack_power(6.2f, shot->flight.percent77, &power)) continue;
        if (shot->flight.subtype != 3) power = (unsigned)(150.f * 6.2f);
        if (!shot->attack) {
            const unsigned char *row = get_row();
            if (!row) continue;
            shot->attack = shen_sdk_attack_spawn(actor, state.hts, row);
            if (!shot->attack) continue;
        }
        // Group 0 of the final event3_hitsize HTS stores a 450-unit radius.
        Sweep sweep = {.radius = 450.f, .duration = 1.f, .power = power, .amount = power};
        for (unsigned axis = 0; axis < 3; ++axis) {
            sweep.previous[axis] = shot->flight.previous[axis];
            sweep.current[axis] = shot->flight.position[axis];
        }
        shen_sdk_attack_sweep(actor, shot->attack, &sweep);
    }
}

#include "ashen_environment.c"
