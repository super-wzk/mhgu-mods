/* Opt-in final-area test: FU selects and counts siege events; native GU stores
 * fort durability and handles failure in its regular quest traversal.
 * Does not write monster or hunter HP and never suppresses death handling. */
#include "fortress_actions.c"
#include "fortress_services.c"
#include "gu_siege.c"
typedef struct {
    unsigned version,events,high_events,low_events,terminal;
    int count,percent;
    unsigned last_sub,last_q;
    float tick,point[3];
} FortressLogState;
FortressLogState shen_fortress_state;
static void fortress_reset(void) {
    fortress_gu_reset();
    for(unsigned i=0;i<sizeof(shen_fortress_state);i++)((volatile u8 *)&shen_fortress_state)[i]=0;
    shen_fortress_state.version=1;shen_fortress_state.percent=100;
}
static void fortress_action(MarchAction *s,const MarchActionInput *in,MarchActionOutput *out) {
    FortressAction state={s->step,s->pose,s->flags,s->wake,s->speed,s->timer};
    FortressOutput o;shen_fortress_action(&state,&in->clock,in->sub,&o);
    out->action.clip=-1;out->action.count=out->action.finished=0;out->action.released=!o.supported;out->services=0;
    for(unsigned n=0;n<o.count;n++) {
        FortressCall *c=o.calls+n;
        if(c->kind==SHEN_FORT_PLAY)out->action.clip=c->a;
        else if(c->kind==SHEN_FORT_COUNTER)out->services|=1;
        else if(c->kind==SHEN_FORT_MAP_EVENT)out->services|=2;
        else if(c->kind==SHEN_FORT_ACTION)out->action.finished=1;
    }
    s->step=state.step;s->pose=state.pose;s->flags=state.flags;s->wake=state.wake;s->speed=state.speed;s->timer=state.timer;
}
static void fortress_count_event(const MarchActionInput *in,unsigned services,unsigned base) {
    if(!(services&1u))return;
    if(!fortress_gu_running(base))return;
    FortressLogState *l=&shen_fortress_state;
    FortressDurability d={l->count,l->count,l->terminal};
    /* Running GU quest was checked above. FU phase0 is an adapter input,
     * not an alias of the GU phase enum. Rendered castle HUD is pending. */
    if(shen_fortress_count(&d,in->active,0)) {
        l->events++;if(in->sub==8)l->low_events++;else l->high_events++;
        fortress_gu_damage(base);
    }
    l->count=d.count;l->percent=shen_fortress_percent(d.mirror);l->terminal=d.terminal;
    l->last_sub=in->sub;l->tick=in->clock.current;
    shen_fortress_event_point(12,in->sub!=8,l->point);
    l->point[0]-=7600.f;l->point[2]-=11600.f;
}
