/* Ceadeus (0x043A) / Goldbeard (0x053A) WR03 CommonLarge binding.
 *
 * - Both species instantiate MonsterBase::CommonLarge (uFestaEnemy, 0x1734D44).
 * - Binds 14 private CL vtable slots per species (0, 1, 6, 116, 118, 119, 125,
 *   127, 129, 132, 138, 141, 168, 220); slots 5 and 133 stay SDK-owned;
 *   slots 86 (0x06BE94) and 130 (0x06BF20) are native CL no-ops and explicitly skipped.
 * - Keeps independent model vtable slot 9 (CE_MODEL_VT, 0x176BBE0 + 0x24).
 * - Keeps all 10 exclusive function hooks (incl. M12 0x43224) + 2 mid-hooks = 12 hooks.
 * - Registers 8 shared role callbacks with mhgu-water-runtime at LAYER_CEADEUS (1). */
#include "ce_camera.inc"

extern int32_t water_content_register_shared(uint32_t role, uint32_t layer, GuestFn fn);
extern GuestFn water_content_shared_next_tramp(uint32_t role, uint32_t layer);

enum {
    CE_CL_VT    = 0x1734d44u,
    CE_HOST_VT  = 0x17d3094u,
    CE_CL_DTOR0 = 0x00c9d98u,
    CE_CL_DTOR1 = 0x00c9e80u,
};

typedef void (*CeDestructor)(uint32_t);
static CeDestructor ce_saved_dtor[2];
static uint32_t ce_destroying_actor;
static uint32_t private_stubs[COUNT];

/* 13 active CommonLarge data slots (+ destructors 0/1 = 15 private slots).
 * hooks[5] (slot 130) and hooks[25] (slot 86) are retired and skipped in install(). */
static const uint16_t virtual_slot[COUNT]={
    [0]=0x18,[2]=0x1d8,[3]=0x1f4,[4]=0x1dc,[6]=0x210,
    [7]=0x234,[8]=0x1fc,[9]=0x1d0,[12]=0x228,[14]=0x204,
    [28]=0x2a0,[36]=0x370
};
static const uint32_t cl_slot_rva[COUNT]={
    [0]=0x0c9eb0u,  /* slot   6: init -> b #0xad59c */
    [2]=0x06d6ecu,  /* slot 118: spawn (CL bx lr) */
    [3]=0x06d6f4u,  /* slot 125: dispatch (CL bx lr) */
    [4]=0x06d6f0u,  /* slot 119: species update (CL bx lr) */
    [6]=0x06bf28u,  /* slot 132: parts visibility (CL bx lr) */
    [7]=0x06bf5cu,  /* slot 141: final part permission (CL mov r0,#1) */
    [8]=0x06d6f8u,  /* slot 127: request filter (CL bx lr) */
    [9]=0x0a3e98u,  /* slot 116: presentation */
    [12]=0x06bf48u, /* slot 138: area committed (CL bx lr) */
    [14]=0x0afc04u, /* slot 129: action entered (CL bx lr) */
    [28]=0x06c01cu, /* slot 168: pose sync / goldbeard horns (CL bx lr) */
    [36]=0x0a3cb0u, /* slot 220: horn mask */
};
static void ce_destroy(uint32_t actor,unsigned slot) {
    CeDestructor dtor=ce_saved_dtor[slot];
    if(!dtor)dtor=(CeDestructor)(uintptr_t)(MAIN+(slot?CE_CL_DTOR1:CE_CL_DTOR0));
    if(ce_destroying_actor==actor){
        dtor(actor);
        return;
    }
    uint32_t prev=ce_destroying_actor;
    ce_destroying_actor=actor;
    if(ce.actor==actor){
        Cpu frame={0};uint32_t stack[544];
        frame.r[0]=actor;frame.r[13]=(uintptr_t)&stack[512];
        bool nested=in_call;in_call=false;destroy_hook(&frame);in_call=nested;
    }
    dtor(actor);
    ce_destroying_actor=prev;
}
static void ce_free(uint32_t a){ce_destroy(a,1);}
static void ce_drop(uint32_t a){ce_destroy(a,0);}
static bool ce_vtable_bound(uint32_t actor) {
    uint32_t vt=read32(actor);
    if(!vt || vt==MAIN+CE_CL_VT || vt==MAIN+CE_HOST_VT)return false;
    uint32_t *v=(uint32_t*)(uintptr_t)vt;
    return v[0]==(uintptr_t)ce_drop && v[1]==(uintptr_t)ce_free;
}
bool ce_bind_actor(uint32_t actor) {
    uint32_t vt=read32(actor);
    if(!vt || vt==MAIN+CE_CL_VT || vt==MAIN+CE_HOST_VT)return false;
    uint32_t *v=(uint32_t*)(uintptr_t)vt;
    if(v[0]==(uintptr_t)ce_drop && v[1]==(uintptr_t)ce_free){
        for(unsigned i=0;i<COUNT;i++)if(virtual_slot[i] &&
           (!private_stubs[i] || v[virtual_slot[i]/4]!=private_stubs[i]))return false;
        return true;
    }
    if(v[0]!=MAIN+CE_CL_DTOR0 || v[1]!=MAIN+CE_CL_DTOR1)return false;
    for(unsigned i=0;i<COUNT;i++)if(virtual_slot[i] &&
       (v[virtual_slot[i]/4]!=MAIN+cl_slot_rva[i] || !private_stubs[i]))return false;
    ce_saved_dtor[0]=(CeDestructor)(uintptr_t)v[0];
    ce_saved_dtor[1]=(CeDestructor)(uintptr_t)v[1];
    for(unsigned i=0;i<COUNT;i++)if(virtual_slot[i])v[virtual_slot[i]/4]=private_stubs[i];
    v[0]=(uintptr_t)ce_drop;v[1]=(uintptr_t)ce_free;
    return true;
}
static bool ce_cl_vtable_preflight(void) {
    if(read32(MAIN+CE_CL_VT)!=MAIN+CE_CL_DTOR0 ||
       read32(MAIN+CE_CL_VT+4u)!=MAIN+CE_CL_DTOR1){
        init_log("[Ceadeus] CL base vtable dtor mismatch\n");return false;
    }
    for(unsigned i=0;i<COUNT;i++)if(virtual_slot[i]){
        if(read32(MAIN+CE_CL_VT+virtual_slot[i])!=MAIN+cl_slot_rva[i]){
            init_log("[Ceadeus] CL base slot +%x mismatch\n",virtual_slot[i]);return false;
        }
    }
    return true;
}
static bool ce_preflight(void) {
    if(!ce_cl_vtable_preflight())return false;
    /* GU 1.4. Check exclusive CE sites before installing.
     * Shared sites 13 (862CC), 27 (4201C), 31 (149C0) are owned by mhgu-water-runtime. */
    static const struct {unsigned i;uint32_t first,second;} sites[]={
        {11,0xe92d4bf0u,0xe24dd008u}, /* CE_HOST_SOURCE_POINT */
        {17,0xe92d4ff0u,0xe28db01cu}, /* CE_HOST_WALL_CONTACT */
        {20,0xe92d4800u,0xe24dd008u}, /* CE_HOST_WALL_QUERY */
        {21,0xe5920000u,0xe30f3fffu}, /* CE_HOST_STAGE_GATE */
        {26,0xe92d4830u,0xe1a04000u}, /* CE_HOST_ATTACK_FX_TICK (M12 retained in WR03) */
        {33,0xe92d4010u,0xe1a04000u}, /* CE_HOST_INTRO_HUD */
        {34,0xe5920000u,0xe3110101u}, /* CE_HOST_ROUTE_GATE */
        {35,0xe92d4ff0u,0xe28db01cu}, /* CE_HOST_HORN_PHYSICS */
        {39,0xe92d4ff0u,0xe24dd01cu}, /* CE_HOST_MUSIC_PLAY */
        {43,0xe92d4ff0u,0xe28db01cu}, /* CE_HOST_SIS_EXIT */
    };
    for(unsigned j=0;j<sizeof sites/sizeof sites[0];j++){
        uint32_t pc=MAIN+hooks[sites[j].i].rva;
        if(read32(pc)!=sites[j].first || read32(pc+4)!=sites[j].second){
            init_log("[Ceadeus] entry occupied +%x\n",pc-MAIN);return false;
        }
    }
    return ce_camera_sites_ready();
}
static int ce_shared_role_for_index(unsigned i) {
    switch (i) {
    case 31: return 0;  /* 0x0149C0 IntroConsumer */
    case 27: return 2;  /* 0x04201C FxDestroy */
    case 15: return 3;  /* 0x075224 ReactionComplete */
    case 13: return 5;  /* 0x0862CC TargetCommand */
    case 40: return 6;  /* 0x097DDC MonsterDamage */
    case 18: return 8;  /* 0x0BE010 SlopeOrientation */
    case 30: return 10; /* 0x29B8E8 HunterMain */
    case 22: return 11; /* 0x3FBCB4 ShellTick */
    default: return -1;
    }
}
static bool install(void) {
    if(!ce_preflight())return false;
    for(unsigned i=0;i<COUNT;i++){
        uint32_t pc=MAIN+hooks[i].rva;
        /* Explicitly skip retired CL no-op slots 5 (vt+208 / 0x06BF20) and 25
         * (vt+158 / 0x06BE94) plus framework/SDK-owned entries so none ever fall
         * through to set_hook. */
        switch(i) {
        case 10:continue; /* CE_HOST_QUERY is dispatched through the SDK, never set_hook. */
        case 1:case 5:case 16:case 19:case 23:case 25:case 29:case 32:case 37:case 38:case 41:case 42:continue;
        default: break;
        }
        int role = ce_shared_role_for_index(i);
        if (role >= 0) {
            if (water_content_register_shared((uint32_t)role, 1u, hooks[i].fn) != 0)
                return false;
            GuestFn next = water_content_shared_next_tramp((uint32_t)role, 1u);
            if (!next) return false;
            if (i == 31) intro_consumer_previous = (uint32_t)next;
            else if (i == 27) attack_fx_destroy_previous = (uint32_t)next;
            else if (i == 15) completion_previous = (uint32_t)next;
            else if (i == 18) orientation_previous = (uint32_t)next;
            else if (i == 22) shell16_tick_previous = (uint32_t)next;
            else if (i == 30) intro_hunter_previous = (uint32_t)next;
            else if (i == 40) damage_previous = (uint32_t)next;
            continue;
        }
        uint32_t stub=reg_hle(hooks[i].name,hooks[i].fn);
        if(!stub)return false;
        if(virtual_slot[i]){private_stubs[i]=stub;continue;}
        if(i==24) {
            /* 539D74 is a one-word BX LR. Patch only our models' vt+24. */
            memcpy(ce_model_methods,(void*)(MAIN+0x176bbe0-8),sizeof ce_model_methods);
            if(ce_model_methods[2+9]!=pc)return false;
            ce_model_methods[2+9]=stub;continue;
        }
        if(get_hook(pc)|| !set_hook(pc,stub)){
            init_log("[Ceadeus] hook failed +%x\n",hooks[i].rva);
            return false;
        }
    }
    return install_ce_camera();
}
bool ce_install(void) {
    init_log=mhgu_guest_log;lookup=mhgu_guest_lookup;reg_hle=mhgu_guest_register;
    get_hook=mhgu_guest_get;set_hook=mhgu_guest_set;original=mhgu_guest_original;
    alloc_guest=mhgu_guest_alloc;runtime_dispatch=mhgu_guest_rt_dispatch;
    return prepare_turn_data() && prepare_reaction_data() && prepare_wall_data() &&
           shell16_prepare_scratch() && install();
}
typedef struct {
    uint32_t status;
    uint32_t root;
} CeShellResult;
void ce_shell_provider(uint32_t actor, uint32_t family, uint32_t request, CeShellResult *out) {
    (void)request;
    out->status = 0u;
    out->root = 0u;
    if (!actor || family != 231u) return;
    uint32_t root = ce_shell_root(actor);
    if (root) {
        out->status = 2u;
        out->root = root;
    }
}
uint32_t ce_theme(uint32_t kind){
    return (kind==0x43a || kind==0x53a) && ce_music_quest() && !ce_music_terminal()
        ? ce_music_battle():0;
}
bool ce_music_active(void){return ce_music_quest();}
void ce_particle_release(uint32_t unit) {
    if(!unit)return;
    CeFollowFx **slot=ce_fx_find(unit);
    if(*slot)ce_fx_remove(slot,false);
}
void ce_authority(uint32_t a,bool local) {
    if (a!=ce.actor)return;
    ce_local=local;
    if(!local)ce_cancel_beam();
}
void ce_retire(uint32_t a) {
    if(a==ce.actor){beam.live=false;ce_cancel_beam();}
}

/* The SDK owns vtable[133]. EMC 0x6f only consumes the selector and r0 result. */
int32_t ce_emc_query(uint32_t actor, uint32_t selector) {
    if (!private_actor(actor)) return 0;
    Cpu frame = {0};
    frame.r[0] = actor;
    frame.r[1] = selector;
    query_hook(&frame);
    return (int32_t)frame.r[0];
}
