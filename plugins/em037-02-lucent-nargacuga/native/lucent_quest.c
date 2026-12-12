/* 11401..11499 are occupied in DE3.1. 11400 is a new list/file identity.
 * GU's two boolean classifiers reject an ordinal of zero. Classify only
 * our new ID like 11401 (Hub G4); do not rename a list entry, quest data,
 * save bit, resource path, or bypass the game's rank / hub checks.
 * MT016: apply the same G4 classification to the appended four-monster ID 11500.
 * Both original functions read config and return a predicate; no quest
 * record or manager field is written by either (GU1.4 disassembly).
 */
#include <stdint.h>
#include "lucent_config.h"
extern void lc_call(void *, void *);
extern void lc_quest_filter_original(void);
extern void lc_quest_is_g_original(void);

static void classify(uint32_t *regs, void *original)
{
    uint32_t id = regs[1];
    if (LC_QUEST_MATCH(id)) regs[1] = 11401u;
    lc_call(regs, original);
    if (LC_QUEST_MATCH(id)) regs[1] = id;
}

void lc_quest_filter_c(uint32_t *regs) { classify(regs, lc_quest_filter_original); }
void lc_quest_is_g_c(uint32_t *regs) { classify(regs, lc_quest_is_g_original); }
