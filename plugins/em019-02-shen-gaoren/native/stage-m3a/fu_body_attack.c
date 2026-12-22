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

/* 09D1E7E0: bit 0 requests generic attack 9 at the foot, bit 1 requests
 * camera mode 2. 6/35 have bit 0 only. 09D1E988 fires both independently. */
static unsigned step_mask(unsigned clip,unsigned id) {
    if(id<18 || id>21)return 0;
    return clip==6 || clip==35 ? 1u : 3u;
}
static const ShenBodyAttackEvent combo_quakes[]={
    {12,30,64.f},{12,30,206.f},{12,26,96.f},{12,31,126.f},
    {12,27,176.f},{12,28,256.f},{12,29,346.f},
    {42,26,96.f},{42,28,256.f},{42,29,346.f}
};
unsigned shen_quake_at(unsigned clip,float current,float increment,float loop,float end,unsigned flags) {
    ShenBodyAttackClock clock={current,increment,loop,end,flags,0,1};
    if(!(increment>0.f))return 0;
    for(unsigned i=0;i<SHEN_BODY_ATTACK_EVENT_COUNT;i++) {
        const ShenBodyAttackEvent *e=shen_body_attack_events+i;
        if(clip==e->clip && (step_mask(clip,e->id)&2u) && crosses(&clock,e->tick))return 1;
    }
    for(unsigned i=0;i<sizeof(combo_quakes)/sizeof(*combo_quakes);i++)
        if(combo_quakes[i].clip==clip && crosses(&clock,combo_quakes[i].tick))return 1;
    return 0;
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
    /* Native body contact keeps first choice of the two GU attack slots. */
    unsigned direct=count;
    for(unsigned i=0;ids && i<direct && i<capacity;i++)if(step_mask(clip,ids[i])&1u) {
        if(count<capacity)ids[count]=26+ids[i]-18;
        count++;
    }
    for(unsigned i=0;i<sizeof(combo_quakes)/sizeof(*combo_quakes);i++) {
        const ShenBodyAttackEvent *e=combo_quakes+i;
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
