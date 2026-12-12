#include "stage-m1/shen_scope.h"
#define FIELD(type, base, off) (*(type volatile *)((unsigned)(base) + (off)))

extern unsigned shen_game_base;
typedef unsigned (*Select)(unsigned, const unsigned short *, unsigned char *, unsigned *);
typedef unsigned (*Sequence)(unsigned, unsigned);
static Select original_select;
static Sequence original_sequence;

static int shen_music_quest(void) {
    unsigned cell = FIELD(unsigned, shen_game_base, 0x1838d28);
    unsigned quest = cell ? FIELD(unsigned, cell, 0) : 0;
    return quest && FIELD(unsigned, quest, 0xe0) == SHEN_QUEST_ID;
}

void shen_sdk_set_music_hooks(Select select, Sequence sequence) {
    original_select = select;
    original_sequence = sequence;
}

unsigned shen_music_resource(void) {
    unsigned manager = FIELD(unsigned, shen_game_base, 0x2126a64);
    if (!manager) return 0;
    unsigned vtable = FIELD(unsigned, manager, 0);
    unsigned lookup = FIELD(unsigned, vtable, 0x38);
    unsigned resource = ((unsigned (*)(unsigned, unsigned, unsigned, unsigned))lookup)(
        manager, lookup, 0x241f52feu, 0x167dbbffu);
    if (resource) return resource;
    unsigned load = FIELD(unsigned, vtable, 0x30);
    return ((unsigned (*)(unsigned, unsigned, const char *, unsigned))load)(
        manager, shen_game_base + 0x2125d40u, "sound\\bgm\\battle\\bgm_fu_shen", 1u);
}

unsigned shen_music_select(unsigned ctl, const unsigned short *boss, unsigned char *has, unsigned *id) {
    if (shen_music_quest() && boss && boss[0] == SHEN_EM_ID && has && id) {
        unsigned resource = shen_music_resource();
        if (resource) {
            ((void (*)(unsigned))(shen_game_base + 0x887660u))(resource);
            unsigned area = ((unsigned (*)(void))(shen_game_base + 0x4971cu))();
            *has = 1;
            *id = area == 5 ? 0x9f1u : 0x9f0u;
            return 1;
        }
    }
    return original_select(ctl, boss, has, id);
}

unsigned shen_music_sequence(unsigned resource, unsigned id) {
    if (id >= 0x9f0u && id <= 0x9f2u && shen_music_quest()) {
        unsigned custom = shen_music_resource();
        if (custom) {
            unsigned result = original_sequence(custom, id);
            ((void (*)(unsigned))(shen_game_base + 0x887660u))(custom);
            if (result) return result;
        }
    }
    return original_sequence(resource, id);
}

void shen_intro_music_release(unsigned resource) {
    if (resource)
        ((void (*)(unsigned))(shen_game_base + 0x887660u))(resource);
}
