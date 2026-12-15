#include "../stage-m1/shen_scope.h"
/* Single-fort adapter. FU owns event timing/count; GU owns durability storage,
 * native notifications and the ordinary quest-failure traversal. No quest-result
 * byte or hunter/monster HP writes. HUD map26 eligibility remains unmodified. */
typedef struct {unsigned quest,status,events,before,after,phase,blocked;} FortressGuState;
FortressGuState shen_fortress_gu;
static void fortress_gu_reset(void) {
    for(unsigned i=0;i<sizeof(shen_fortress_gu);i++)((volatile u8 *)&shen_fortress_gu)[i]=0;
}
static void *fortress_gu_quest(unsigned base) {
    void *p=(void *)FIELD(unsigned,base+0x1838d28,0);p=p?(void *)FIELD(unsigned,p,0):0;
    return p && old_fort_quest(FIELD(unsigned,p,0xe0))?p:0;
}
static int fortress_gu_bind(unsigned base) {
    FortressGuState *s=&shen_fortress_gu;void *q=fortress_gu_quest(base);
    if(!q){s->status=2;return 0;}
    if(s->quest==(unsigned)q && s->status==1)return 1;
    void *bundle=(void *)FIELD(unsigned,q,0xac),*plus=bundle?(void *)FIELD(unsigned,bundle,0x3c):0;
    void *row=plus?((void *(*)(void *,unsigned))(base+0x39c660))(plus,0):0;
    if(!row || FIELD(u16,row,0x12)!=100 || FIELD(u16,row,0x14)!=100){s->status=3;return 0;}
    /* Native setter mode4 writes both forts, mode3 selects the final one.
     * Two GU fields are storage compatibility; FU has one ten-event counter. */
    ((void (*)(void *,unsigned,unsigned,unsigned))(base+0x3aea24))(q,100,100,4);
    ((void (*)(void *,unsigned,unsigned,unsigned))(base+0x3aea24))(q,0,0,3);
    s->quest=(unsigned)q;s->status=1;s->before=s->after=100;s->phase=3;return 1;
}
static int fortress_gu_running(unsigned base) {
    void *q=fortress_gu_quest(base);
    if(!q || shen_fortress_gu.quest!=(unsigned)q || shen_fortress_gu.status!=1)return 0;
    /* Native end/transition query, not a guessed FU<->GU enum alias. */
    /* Query1 covers success/transition; query0 also covers failure phases5/6.
     * The FU source guard excludes all terminal phases, not just victory. */
    int blocked=((unsigned (*)(void *,unsigned,unsigned))(base+0x3a5ed0))(q,1,1)!=0 ||
        ((unsigned (*)(void *,unsigned,unsigned))(base+0x3a5ed0))(q,0,1)!=0;
    if(blocked)shen_fortress_gu.blocked++;
    return !blocked;
}
static void fortress_gu_damage(unsigned base) {
    FortressGuState *s=&shen_fortress_gu;void *q=(void *)s->quest;
    s->before=FIELD(u16,q,0x1774);
    ((void (*)(void *,unsigned))(base+0x3aec00))(q,10);
    s->after=FIELD(u16,q,0x1774);s->phase=FIELD(u8,q,0x1776);s->events++;
}
