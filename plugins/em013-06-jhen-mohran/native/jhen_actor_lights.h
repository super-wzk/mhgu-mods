extern void *jhen_alloc(unsigned);
extern void jhen_free(void *,unsigned);
/* GU actor lights refresh from StageDataSet at53D554. m06 has no GU
 * StageDataSet: restore JP96 2816C68's ordered source colour at that
 * producer, then read the same value at the final constant producer. */
#include "jhen_actor_light_inputs.h"
typedef struct JhenLightState {
    uint32_t light,owner;
    uint8_t rgb[3];
    struct JhenLightState *next;
} JhenLightState;
static JhenLightState *g_jhen_light_states;

static bool jhen_light_task(void) {
    uint32_t stage=read32(MAIN+0x188CA48u);
    return is_jhen_quest() && stage;
}
static void jhen_light_forget(uint32_t light) {
    JhenLightState **link=&g_jhen_light_states;
    while (*link) {
        JhenLightState *s=*link;
        if (!light || s->light==light) {*link=s->next;jhen_free(s,sizeof(*s));}
        else link=&s->next;
    }
}
static void jhen_source_actor_light(uint32_t light,bool advance) {
    if (!jhen_light_task()) {jhen_light_forget(0);return;}
    if (read32(light)!=MAIN+0x176BFE0u || !read32(light+52u)) return;
    uint32_t owner=read32(light+976u);
    unsigned role=read8(light+980u);
    if (!owner || role>1u || ((read32(owner+12u)&7u)-1u)>=2u) return;
    unsigned area=read8(owner+0x1054u),kind=read8(owner+0x1061u);
    if (area>=3u || kind>=3u) return;
    const float *source=(is_hallowed_quest() ? jhen_actor_lights_night : jhen_actor_lights)[area][role][kind];
    JhenLightState *s=g_jhen_light_states;
    while (s && s->light!=light) s=s->next;
    if (!s && advance) {
        s=jhen_alloc(sizeof(*s));
        if (!s) return;
        s->light=light;s->next=g_jhen_light_states;g_jhen_light_states=s;
    }
    if (!s) return;
    if (advance) {
        for (unsigned i=0;i<3;i++) {
            unsigned target=(unsigned)lroundf(source[i]*255.f);
            if (s->owner!=owner) s->rgb[i]=(uint8_t)target;
            else {
                /* JP96 214A554, byte arithmetic once per update. */
                float delta=((float)target-(float)s->rgb[i])/255.f;
                delta=delta/5.f*255.f;
                if (delta>0.f && delta<1.f) delta=1.f;
                s->rgb[i]=(uint8_t)((float)s->rgb[i]+delta);
            }
        }
        s->owner=owner;
    }
    for (unsigned i=0;i<3;i++) writef32(light+80u+4u*i,(float)s->rgb[i]/255.f);
    write_bytes(light+960u,source+3,12u);
    writef32(light+56u,0.f);
    write32(light+68u,3u);
}
static void hook_jhen_actor_light_update(Cpu *cpu) {
    uint32_t light=cpu->r[0];
    call_prev_or_orig(cpu,54u);
    jhen_source_actor_light(light,true);
}
static void hook_jhen_light_constants(Cpu *cpu) {
    jhen_source_actor_light(cpu->r[0],false);
    call_prev_or_orig(cpu,55u);
}
static void hook_jhen_light_delete(Cpu *cpu) {
    jhen_light_forget(cpu->r[0]);
    call_prev_or_orig(cpu,56u);
}
