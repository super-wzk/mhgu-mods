/* Opt-in battle continuation. FU base part table replaces the old uniform
 * debug threshold. Full quest uses approved FU G-rank multiplier1.2; the
 * historical action labs retain multiplier1. GU part input rate remains1.
 * AD8048 sets bit1 in entity+774 and the species manager byte. Its complete
 * AD8170 table scan has no matching species55 entry (combat_audit.py).
 * Full quest forwards each persistent FU mark once to GU's own break list,
 * under the new Shen identity; never award a Daimyo part reward. */
/* FU species 55 base part table, from stage-m3b/combat_audit.py. */
static const int shen_fu_base_parts[8] = {400, 800, 1000, 500, 500, 500, 500, 880};
extern void shen_sdk_mark_break(unsigned owner, unsigned index);
typedef struct {
    unsigned version,owner,entity_marks,species_marks,mark_requests,new_marks;
    unsigned special_started,special_finished,last_sub;
    int thresholds[8];
    unsigned game_base,reported_marks,reward_requests,reward_commits,reward_rejected;
} ShenCombatParts;
ShenCombatParts shen_combat_parts={.version=2};
#ifdef SHEN_FULL_QUEST
#include "../stage-m4/combat_tuning.h"
float shen_combat_debug_threshold_multiplier=SHEN_QUEST_PART_MULTIPLIER;
#else
float shen_combat_debug_threshold_multiplier=1.f;
#endif
static int combat_threshold(unsigned part) {
    /* Original CVT.S.W -> MUL.S -> TRUNC.W.S -> SH/LH. */
    unsigned raw=(unsigned)(int)((float)shen_fu_base_parts[part]*shen_combat_debug_threshold_multiplier);
    return (int)(raw&32767u)-(int)(raw&32768u);
}
static void combat_parts_reset(void) {
    for(unsigned i=0;i<sizeof(shen_combat_parts);i++)((volatile unsigned char *)&shen_combat_parts)[i]=0;
    shen_combat_parts.version=2;
}
static void combat_parts_bind(unsigned owner,unsigned game_base) {
    shen_combat_parts.owner=owner;
    shen_combat_parts.game_base=game_base;
    for(unsigned i=0;i<8;i++)shen_combat_parts.thresholds[i]=combat_threshold(i);
}
static void combat_break_mark(unsigned index) {
    ShenCombatParts *s=&shen_combat_parts;
    unsigned bit=1u<<index;
    if(!(s->entity_marks&bit))s->new_marks++;
    s->entity_marks=(unsigned short)(s->entity_marks|bit);
    s->species_marks=(unsigned char)(s->species_marks|bit);
#ifdef SHEN_FULL_QUEST
    if(s->reported_marks&bit)return;
    /* The native list adder increments an existing entry; it is NOT an
     * idempotent bit setter. Latch this owner attempt before invoking it. */
    s->reported_marks|=bit;s->reward_requests++;
    unsigned owner=s->owner,base=s->game_base;
    unsigned rec=owner?FIELD(unsigned,owner,0x1428):0;
    unsigned cell=FIELD(unsigned,base+0x1838d28,0);
    unsigned quest=cell?FIELD(unsigned,cell,0):0;
    if(!rec || !quest || FIELD(unsigned,quest,0xe0)!=SHEN_QUEST_ID ||
       !shen_sdk_identity((void *)owner) || FIELD(u8,quest,0x55) ||
       FIELD(u8,quest,0x564)>=60) {s->reward_rejected++;return;}
    shen_sdk_mark_break(owner,index);
    unsigned before=FIELD(u8,quest,0x564);
    ((void (*)(unsigned,unsigned,unsigned,unsigned,unsigned))(base+0x49964))
        (SHEN_EM_ID,FIELD(u8,rec,0x5cb6),index+1u,0,0);
    unsigned after=FIELD(u8,quest,0x564),found=0;
    for(unsigned i=0;i<after && i<60;i++) {
        unsigned row=quest+0x566+6*i;
        /* GU ordinary groups are1..5 ->20..60. Group0 with flags0 is
         * rejected; flags1/group0 is tail severing and must not be borrowed. */
        if(FIELD(u16,row,0)==SHEN_EM_ID && FIELD(u8,row,2)==10u*(index+2u) &&
           FIELD(u8,row,3) && !FIELD(u16,row,4)){found=1;break;}
    }
    if(found && after>=before)s->reward_commits++;
    else s->reward_rejected++;
#endif
}
static void combat_shell_break(unsigned reset_mask,unsigned count) {
    /* FU AD4A40 row20: species55/part2/count4 -> AD8048(index0).
     * Row19/count2 changes appearance only, reward indexFFFF. */
    if((reset_mask&4u) && count==4u)combat_break_mark(0);
}
static void combat_mark(unsigned sub) {
    ShenCombatParts *s=&shen_combat_parts;
    s->mark_requests++;s->special_started++;s->last_sub=sub;
    combat_break_mark(1);
}
