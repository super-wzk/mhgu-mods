/* GU 1.4, isolated integration reference. Include in JhenMohranRuntime.c after guest_call.
 * Never register a hook here. Caller owns quest/species/map and single-player authority.
 * Resolve on the game thread; never retain a live pointer through unload. */
#ifndef DAHREN_DECK_GU_H
#define DAHREN_DECK_GU_H
typedef struct {
    uint32_t obj, scheduler, model;
    uint8_t state, id;
    float frame;
} DahrenDeckView;
typedef enum {
    DAHREN_SKIP, DAHREN_MISSING, DAHREN_SAME, DAHREN_REJECTED, DAHREN_SUBMITTED
} DahrenDeckResult;

/* Must pass true ONLY for the new quest's active deck, never a generic sandship check. */
static inline bool dahren_deck_resolve(bool own_area1, DahrenDeckView *out) {
    if (!out) return false;
    *out=(DahrenDeckView){0};
    if (!own_area1) return false;
    uint32_t sm=read32(MAIN+0x18977A0u);
    uint32_t sys=read32(MAIN+0x188CA48u);
    if (!sm || !sys || read8(sys+73u)!=1u) return false;
    uint32_t found=0;
    for (unsigned j=0;j<24u;++j) {
        uint32_t o=read32(sm+540u+4u*j);
        if (!o || read32(o)!=MAIN+0x176A848u || read8(o+386u)!=1u ||
            read8(o+392u)!=1u || read8(o+393u)!=2u) continue;
        if (found) return false; /* duplicate owner */
        found=o;
    }
    if (!found || read8(found+395u)!=14u || read32(found+324u)!=14u) return false;
    uint32_t sd=read32(found+344u), model=read32(found+340u);
    if (!sd || read32(sd)!=MAIN+0x176A94Cu || !read32(sd+84u) ||
        !read8(sd+88u) || read8(sd+89u)!=1u || !model ||
        read32(model)!=MAIN+0x176A8BCu) return false;
    uint32_t phase=read32(sd+12u)&7u;
    if (phase!=1u && phase!=2u) return false;
    *out=(DahrenDeckView){found,sd,model,read8(found+388u),read8(found+389u),readf32(sd+52u)};
    return true;
}

/* Check actual GU dynamic array by Id. Source table order begins with 16,15. */
static inline bool dahren_deck_clip(const DahrenDeckView *v, unsigned id,
                                   uint32_t *start, uint32_t *end) {
    if (!v || !v->obj || id<15u || id>28u) return false;
    uint32_t arr=read32(v->obj+336u);
    if (!arr) return false;
    uint32_t seen=0, selected=0;
    for (unsigned i=0;i<14u;++i) {
        uint32_t p=read32(arr+i*4u);
        if (!p) return false;
        unsigned k=read8(p+48u);
        if (k<15u || k>28u || read8(p+49u)!=0u) return false;
        seen|=1u<<(k-15u);
        if (k==id) selected=p;
    }
    if (seen!=0x3FFFu || !selected) return false;
    *start=read16(selected+44u);
    *end=*start+read16(selected+40u);
    return *end>*start;
}

/* Only call on a new, accepted MH4U event. follow is for 0x1CF55C style successors.
 * Explicit commands 14,15 come from the monster, not from timer expiration. */
static inline DahrenDeckResult dahren_deck_submit(Cpu *cpu, bool own_area1,
        bool local_authority, unsigned id, bool follow) {
    if (!cpu || !own_area1 || !local_authority || id<15u || id>28u) return DAHREN_SKIP;
    DahrenDeckView v;
    uint32_t start,end;
    if (!dahren_deck_resolve(own_area1,&v) || v.state<2u ||
        !dahren_deck_clip(&v,id,&start,&end)) return DAHREN_MISSING;
    if (v.id==id) return DAHREN_SAME;
    uint32_t args[5]={v.obj,id,0u,follow?1u:0u,0u};
    if (!guest_call(cpu,0x515328u,args,5u,NULL,0u,NULL)) return DAHREN_REJECTED;
    return read8(v.obj+389u)==id && read8(v.obj+388u)==(follow?4u:3u)
           ? DAHREN_SUBMITTED : DAHREN_REJECTED;
}

/* Poll the actual instance, with a fresh view. Caller records the observed running
 * edge per accepted event. A completed event must be consumed exactly once. */
static inline bool dahren_deck_running(const DahrenDeckView *v, unsigned id) {
    uint32_t start,end;
    return v && v->id==id && (v->state==6u || v->state==7u) &&
           dahren_deck_clip(v,id,&start,&end) && read32(v->obj+356u)==end &&
           !read8(v->scheduler+64u) && (read32(v->scheduler+12u)&0x400u) &&
           v->frame>=(float)start;
}
static inline bool dahren_deck_ended(const DahrenDeckView *v, unsigned id,
                                     bool seen_running_for_this_event) {
    uint32_t start,end;
    return seen_running_for_this_event && v && v->id==id && v->state==2u &&
           dahren_deck_clip(v,id,&start,&end) && read32(v->obj+356u)==end &&
           read8(v->scheduler+64u) && !(read32(v->scheduler+12u)&0x400u) &&
           v->frame==(float)end;
}
/* Area 1 only, after successful contact. Keep the old surface test outside scope. */
static inline bool dahren_ship_sea(bool own_area1, unsigned surface) {
    return surface==(own_area1?0u:1u);
}
#endif
