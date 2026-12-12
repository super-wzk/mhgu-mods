/* Native query first, then the MG005-r3 collector for an already bound hunter. */
#include "stage-m1/shen_scope.h"

extern unsigned shen_game_base;
extern void shen_back_after_bones(void *);
extern int shen_back_source_ground(unsigned, float *, void *, void *, int);
extern unsigned shen_back_bomb_attachment(unsigned, unsigned *, unsigned *, float *);

typedef void (*Bones)(void *);
typedef unsigned (*Ground)(unsigned);
typedef int (*Ray)(unsigned, void *, const float *, const float *, unsigned,
                   float *, void *, void *, unsigned, unsigned);
typedef unsigned (*Bomb)(unsigned, unsigned *, unsigned *, float *);
static Bones original_bones;
static Ground original_ground;
static Ray original_ray;
static Bomb original_bomb;

void shen_sdk_set_back_hooks(Bones bones, Ground ground, Ray ray, Bomb bomb) {
    original_bones = bones;
    original_ground = ground;
    original_ray = ray;
    original_bomb = bomb;
}

void shen_sdk_back_bones(void *actor) {
    unsigned caller = (unsigned)__builtin_return_address(0);
    original_bones(actor);
    if (caller == shen_game_base + 0xae22cu && shen_sdk_identity(actor))
        shen_back_after_bones(actor);
}

unsigned shen_back_original_ground(unsigned hunter) {
    return original_ground(hunter);
}

int shen_sdk_back_ray(unsigned scene, void *hunter, const float *position,
                      const float *previous, unsigned area, float *height,
                      void *hit, void *attributes, unsigned a8, unsigned a9) {
    unsigned caller = (unsigned)__builtin_return_address(0);
    int native_hit = original_ray(scene, hunter, position, previous, area, height, hit, attributes, a8, a9);
    if (caller == shen_game_base + 0x2e85a4u && hunter && height && hit)
        return shen_back_source_ground((unsigned)hunter, height, hit, attributes, native_hit);
    return native_hit;
}

unsigned shen_back_original_bomb(unsigned hunter, unsigned *owner, unsigned *joint, float *local) {
    return original_bomb(hunter, owner, joint, local);
}

unsigned shen_sdk_back_bomb(unsigned hunter, unsigned *owner, unsigned *joint, float *local) {
    if ((unsigned)__builtin_return_address(0) == shen_game_base + 0x45fa50u)
        return shen_back_bomb_attachment(hunter, owner, joint, local);
    return original_bomb(hunter, owner, joint, local);
}
