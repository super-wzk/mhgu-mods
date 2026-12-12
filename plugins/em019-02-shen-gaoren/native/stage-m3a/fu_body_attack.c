/* FU 08864348 event-crossing branch and em55 EA08/E7E0 attack requests.
 * These are body attacks, independent of BDD hurt/push volumes and projectiles.
 * Resource/lifetime/collision and target HP remain the engine adapter's job.
 * Supported event callback starts with its event-state byte reset, matching
 * the current march use; no natural AI selection is implemented here.
 */
#include "fu_body_attack.h"
#include "fu_body_attack_events.inc"

static int crosses(const ShenBodyAttackClock *c, float tick) {
    if(c->blocked)return 0;
    float next=c->current+c->increment;
    unsigned wrap=0;
    if(next>c->end) {
        if(c->flags&2u) {
            next=c->loop_start+(next-c->end);wrap=1;
        } else next=c->end;
    }
    if(!(tick>=c->current))return 0;
    /* Original wrapped branch compares computed next with end; do not
     * invent a head interval or emit all earlier footsteps at loop wrap. */
    return wrap ? next<c->end : tick<next;
}

unsigned shen_fu_body_attack_events(unsigned clip, const ShenBodyAttackClock *c,
                                    unsigned *ids, unsigned capacity) {
    if(!c || !c->same_area)return 0;
    unsigned count=0;
    for(unsigned i=0;i<SHEN_BODY_ATTACK_EVENT_COUNT;i++) {
        const ShenBodyAttackEvent *e=shen_body_attack_events+i;
        if(e->clip!=clip || !crosses(c,e->tick))continue;
        if(ids && count<capacity)ids[count]=e->id;
        count++;
    }
    return count;
}

void shen_fu_body_attack_window(ShenBodyAttackWindow *s) {
    if(s->frozen)return;
    if(s->phase==1) {
        if(s->delay) {s->delay=(s->delay-1)&255u;return;}
        s->delay=0;s->phase=2;
    } else if(s->phase!=2)return;
    if(s->remaining)s->remaining=(s->remaining-1)&255u;
    else {s->phase=0;s->delay=0;s->remaining=0;}
    /* phase2/remaining0 is the last eligible pass; do not disable it here. */
}
