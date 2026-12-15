/* Compile-time identity, shared by motion, HP, parts, siege and corpse paths.
 * The low byte at+B5F4 is the class species; +B5F5 is the variant. Testing
 * only the first byte would also accept an ordinary Daimyo in our quest.
 * Historical builds retain task201/em019_00 defaults. */
#ifndef SHEN_SCOPE_H
#define SHEN_SCOPE_H
#define ASH_QUEST_ID 11003127u
static inline int old_fort_quest(unsigned id) {
    return id==10011580u || id==ASH_QUEST_ID;
}
static inline int ash_identity(const void *actor) {
    const unsigned char *p=actor;
    return p && *(const unsigned short *)(p+0xb5f0)==0x090c && p[0xb5f5]==9;
}
/* Initialize reads the native fields populated by SPC7. */
static inline int shen_sdk_identity(const void *actor) {
    const unsigned char *bytes = actor;
    return actor && *(const unsigned short *)(bytes + 0xb5f0) == 0x0213u
        && bytes[0xb5f5] == 2u;
}
void shen_sdk_original_motion(void *actor);
#ifndef SHEN_QUEST_ID
#define SHEN_QUEST_ID 201u
#endif
#ifndef SHEN_EM_ID
#define SHEN_EM_ID 19u
#endif
#endif
