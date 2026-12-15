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
typedef void (*AfterBones)(unsigned);
static AfterBones after_bones;
typedef int (*BackRayObserver)(unsigned, float *, void *, void *, int);
static BackRayObserver back_ray_observer;
typedef void (*BackGroundCallback)(unsigned);
static BackGroundCallback back_ground_before;
static BackGroundCallback back_ground_after;

/* Called during serialized species startup. Both NROs live until process exit. */
unsigned shen_attach_after_bones(AfterBones callback) {
    if (!original_bones || !callback || (after_bones && after_bones != callback))
        return 0;
    after_bones = callback;
    return 1;
}
static Ground original_ground;
static Ray original_ray;
static Bomb original_bomb;

unsigned shen_attach_back_ray(BackRayObserver callback) {
    if (!original_ray || !callback || (back_ray_observer && back_ray_observer != callback))
        return 0;
    back_ray_observer = callback;
    return 1;
}

unsigned shen_attach_back_ground(BackGroundCallback before, BackGroundCallback after) {
    if (!original_ground || !before || !after)
        return 0;
    if ((back_ground_before && back_ground_before != before) ||
        (back_ground_after && back_ground_after != after))
        return 0;
    back_ground_before = before;
    back_ground_after = after;
    return 1;
}

void shen_back_ground_notify_before(unsigned hunter) {
    if (back_ground_before)
        back_ground_before(hunter);
}

void shen_back_ground_notify_after(unsigned hunter) {
    if (back_ground_after)
        back_ground_after(hunter);
}

void shen_sdk_set_back_hooks(Bones bones, Ground ground, Ray ray, Bomb bomb) {
    original_bones = bones;
    original_ground = ground;
    original_ray = ray;
    original_bomb = bomb;
}

void shen_sdk_back_bones(void *actor) {
    unsigned caller = (unsigned)__builtin_return_address(0);
    original_bones(actor);
    /* Only AE228 in enemy_update owns this post-pass. Keep the other caller native. */
    if (caller != shen_game_base + 0xae22cu) return;
    if (shen_sdk_identity(actor))
        shen_back_after_bones(actor);
    else if (after_bones)
        after_bones((unsigned)actor);
}

unsigned shen_back_original_ground(unsigned hunter) {
    return original_ground(hunter);
}

int shen_sdk_back_ray(unsigned scene, void *hunter, const float *position,
                      const float *previous, unsigned area, float *height,
                      void *hit, void *attributes, unsigned a8, unsigned a9) {
    unsigned caller = (unsigned)__builtin_return_address(0);
    int native_hit = original_ray(scene, hunter, position, previous, area, height, hit, attributes, a8, a9);
    if (caller == shen_game_base + 0x2e85a4u && hunter && height && hit) {
        int res = shen_back_source_ground((unsigned)hunter, height, hit, attributes, native_hit);
        if (back_ray_observer)
            res = back_ray_observer((unsigned)hunter, height, hit, attributes, res);
        return res;
    }
    return native_hit;
}

unsigned shen_back_original_bomb(unsigned hunter, unsigned *owner, unsigned *joint, float *local) {
    return original_bomb(hunter, owner, joint, local);
}

unsigned shen_sdk_back_bomb(unsigned hunter, unsigned *owner, unsigned *joint, float *local) {
    /* GU 504D00 -> 5B19C resolves attribute 51 to exact kind 12 and
     * joint 1. Resolve the private kind through the same live roster. */
    if ((unsigned)__builtin_return_address(0) == shen_game_base + 0x45fa50u && hunter) {
        unsigned q=*(unsigned *)(shen_game_base+0x188ad90u);
        if(q && *(unsigned *)(q+0xe0)==ASH_QUEST_ID && *(unsigned char *)(hunter+11991)==51) {
            unsigned family=*(unsigned short *)(hunter+9478),act=*(unsigned short *)(hunter+9482);
            if((family==1 && (act==343 || act==345)) || (family==0x4000 && (act==15 || act==16))) {
                unsigned list=*(unsigned *)(shen_game_base+0x1851fe0);
                unsigned a=list?((unsigned(*)(unsigned,unsigned))(shen_game_base+0x5d108))(list,0x090c):0;
                if(a && *(unsigned char *)(a+51904) && *(unsigned char *)(a+4180)==*(unsigned char *)(hunter+4180)) {
                    *owner=a;*joint=1;
                    for(unsigned i=0;i<3;i++)local[i]=*(float *)(hunter+12304+4*i);
                    local[3]=0;
                    return 1;
                }
            }
        }
    }
    if ((unsigned)__builtin_return_address(0) == shen_game_base + 0x45fa50u)
        return shen_back_bomb_attachment(hunter, owner, joint, local);
    return original_bomb(hunter, owner, joint, local);
}
