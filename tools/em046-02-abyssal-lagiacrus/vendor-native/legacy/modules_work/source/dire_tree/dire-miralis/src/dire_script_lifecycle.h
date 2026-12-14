/* JP v96 25BF850/8C0/8D0/8F0/994/9B8/A44. Source script state;
 * all addresses below are guest pointers, never C pointers. Source offsets
 * name the semantic state, not a claim about GU's object layout. */
#ifndef DIRE_SCRIPT_LIFECYCLE_H
#define DIRE_SCRIPT_LIFECYCLE_H
#include "dire_combat_owner.h"

typedef bool (*DireScriptRead)(void *,unsigned,void *,unsigned);
typedef struct {
    unsigned root,cursor;                  /* B04/B08 */
    uint8_t group,slot,selected,field_b15;  /* B0C/B0D/B14/B15 */
    float timer;                          /* B10 */
    uint8_t returns,field_3fa,depth;        /* B16/3FA/B5C */
    uint8_t loop_count,loop_active,loop_exit; /* B4D/B4E/B4F */
    uint8_t field_104;
    unsigned selector;                    /* BB4 */
    uint8_t selector_baf,selector_bb0,selector_bb1,selector_bb2,selector_bb3;
} DireScriptLifecycle;

typedef struct {
    DireCombatOwner *actor;
    DireScriptLifecycle state;
    void *context;
    DireScriptRead read; /* little-endian normalized EMC runtime tables */
} DireCombatScriptOwner;

static inline void dire_script_selector_clear(DireScriptLifecycle *s) {
    s->selector=0;s->selector_bb1=0;s->selector_baf=0;
    s->selector_bb2=0;s->selector_bb0=0;
}
static inline void dire_script_reset(DireCombatScriptOwner *h,unsigned reason,bool ready) {
    DireScriptLifecycle *s=&h->state;
    s->returns=0;s->field_3fa=0;s->depth=0;
    s->loop_active=0;s->loop_exit=0;s->loop_count=0;
    if(ready)s->field_104=0;
    s->timer=0.0f;
    if(reason==1) {
        dire_script_selector_clear(s);s->selector_bb3=0;
        h->actor->common.script_state=0;
    } else {
        if(s->selector && !s->selector_bb3)dire_script_selector_clear(s);
        s->selector_bb3=0;
    }
}
/*25BF76C checks group pointer only;25BF850 does NOT validate the slot
 * pointer. Preserve a present group with NULL slot rather than falling back.
 * em075's runtime has thirteen groups; callers use verified source indices. */
static inline bool dire_script_group(DireCombatScriptOwner *h,unsigned group,unsigned *table) {
    *table=0;
    if(!h->state.root)return true;
    return h->read(h->context,h->state.root+4*group,table,4);
}
static inline bool dire_script_select(DireCombatScriptOwner *h,unsigned group,unsigned slot,
        unsigned *selected) {
    unsigned table,cursor;*selected=0;
    if(!dire_script_group(h,group,&table))return dmcap_false(__FILE__,__func__,__LINE__);
    if(!table)return true;
    if(!h->read(h->context,table+4*slot,&cursor,4))return dmcap_false(__FILE__,__func__,__LINE__);
    h->state.slot=(uint8_t)slot;h->state.selected=0;
    h->state.group=(uint8_t)group;h->state.cursor=cursor;
    *selected=1;return true;
}
static inline bool dire_script_initialize(DireCombatScriptOwner *h,unsigned root,bool ready) {
    h->state.root=root;
    unsigned selected;
    if(!dire_script_select(h,0,0,&selected))return dmcap_false(__FILE__,__func__,__LINE__);
    if(!selected)h->state.cursor=h->state.group=h->state.slot=0;
    h->state.field_b15=0;
    dire_script_reset(h,1,ready);return true;
}
static inline bool dire_script_restart(DireCombatScriptOwner *h,unsigned reason,bool ready) {
    unsigned selected=0;
    if(h->actor->common.status==3 && !dire_script_select(h,9,0,&selected))return dmcap_false(__FILE__,__func__,__LINE__);
    if(!selected && !dire_script_select(h,0,0,&selected))return dmcap_false(__FILE__,__func__,__LINE__);
    if(!selected)h->state.cursor=h->state.group=h->state.slot=0;
    /* Restart does NOT clear B15.25BF9B8 initialization does. */
    dire_script_reset(h,reason,ready);return true;
}
#endif
