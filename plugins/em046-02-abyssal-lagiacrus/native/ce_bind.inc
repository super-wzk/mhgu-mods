/* 002's 44 entry points are split between private tables, a single
 * water callback at shared sites, and the remaining native prologues. */
#include "ce_camera.inc"
extern GuestFn water_outer(uint32_t,GuestFn);
static uint32_t private_stubs[COUNT];
static const uint16_t virtual_slot[COUNT]={
    [0]=0x18,[2]=0x1d8,[3]=0x1f4,[4]=0x1dc,[5]=0x208,[6]=0x210,
    [7]=0x234,[8]=0x1fc,[9]=0x1d0,[10]=0x214,[12]=0x228,[14]=0x204,
    [25]=0x158,[28]=0x2a0,[36]=0x370
};
static void ce_destroy(uint32_t actor,unsigned slot) {
    if(ce.actor==actor){
        Cpu frame={0};uint32_t stack[544];
        frame.r[0]=actor;frame.r[13]=(uintptr_t)&stack[512];
        bool nested=in_call;in_call=false;destroy_hook(&frame);in_call=nested;
    }
    ((void (*)(uint32_t))(MAIN+(slot?0xf09970:0xf09964)))(actor);
}
static void ce_free(uint32_t a){ce_destroy(a,1);}
static void ce_drop(uint32_t a){ce_destroy(a,0);}
bool ce_bind_actor(uint32_t actor) {
    uint32_t *v=(uint32_t*)read32(actor);
    if(!v || (uintptr_t)v==MAIN+0x17d3094)return false;
    if(v[0]==(uintptr_t)ce_drop && v[1]==(uintptr_t)ce_free)return true;
    if(v[0]!=MAIN+0xf09964 || v[1]!=MAIN+0xf09970)return false;
    for(unsigned i=0;i<COUNT;i++)if(virtual_slot[i] &&
       (v[virtual_slot[i]/4]!=MAIN+hooks[i].rva || !private_stubs[i]))return false;
    for(unsigned i=0;i<COUNT;i++)if(virtual_slot[i])v[virtual_slot[i]/4]=private_stubs[i];
    v[0]=(uintptr_t)ce_drop;v[1]=(uintptr_t)ce_free;
    return true;
}
static bool ce_preflight(void) {
    /* GU 1.4. Check both displaced instructions before publishing any
     * water wrapper. Never layer one Forge trampoline on another. */
    static const struct {unsigned i;uint32_t first,second;} sites[]={
        {11,0xe92d4bf0u,0xe24dd008u}, /* CE_HOST_SOURCE_POINT */
        {13,0xe92d4bf0u,0xe24dd008u}, /* CE_HOST_TARGET_COMMAND */
        {17,0xe92d4ff0u,0xe28db01cu}, /* CE_HOST_WALL_CONTACT */
        {20,0xe92d4800u,0xe24dd008u}, /* CE_HOST_WALL_QUERY */
        {21,0xe5920000u,0xe30f3fffu}, /* CE_HOST_STAGE_GATE */
        {26,0xe92d4830u,0xe1a04000u}, /* CE_HOST_ATTACK_FX_TICK */
        {27,0xe92d4010u,0xe1a04000u}, /* CE_HOST_ATTACK_FX_DESTROY */
        {31,0xe92d4ff0u,0xe24dd004u}, /* CE_HOST_INTRO_CONSUMER */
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
static bool install(void) {
    if(!ce_preflight())return false;
    for(unsigned i=0;i<COUNT;i++){
        uint32_t pc=MAIN+hooks[i].rva;
        switch(i) {
        case 1:case 16:case 19:case 23:case 29:case 32:case 37:case 38:case 41:case 42:continue;
        case 15:case 18:case 22:case 30:case 40: {
            GuestFn previous=water_outer(pc,hooks[i].fn);
            if(!previous)return false;
            uint32_t *dest=i==15?&completion_previous:i==18?&orientation_previous:
                i==22?&shell16_tick_previous:i==30?&intro_hunter_previous:&damage_previous;
            *dest=(uint32_t)previous;continue;
        }}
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
