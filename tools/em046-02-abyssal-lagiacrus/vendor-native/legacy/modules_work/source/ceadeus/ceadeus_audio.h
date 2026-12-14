/* Source family39/136 emits request4 at the just-created world pose.
 * Retain a private SRQR; native spatial queue owns its own reference/copy.
 * Do not substitute sound4 in the donor bank or attach it to the actor origin.
 */
static uint32_t ce_attack_audio_resource,ce_wall_audio_resource;
static bool ce_audio_load(uint32_t *resource,const char *name) {
    uint32_t manager=read32(MAIN+0x2126a64),r=0,type=0;
    if(!manager || !shell16_scratch)return false;
    if(!*resource) {
        /* Real SRQR vtable1794210+14 ->B68308 type getter. */
        if(!invoke(0xb68308,0,0,0,0,&type) || !type)return false;
        memcpy((void *)(GB+shell16_scratch+256),name,strlen(name)+1);
        if(!shell16_virtual(manager,48,type,shell16_scratch+256,1,&r) || !r)return false;
        *resource=r;
    }
    return (read32(*resource+80)&17u)==1;
}
static bool ce_audio_resources(void) {
    bool attack=ce_audio_load(&ce_attack_audio_resource,"ceadeus\\snd\\attack");
    bool wall=ce_audio_load(&ce_wall_audio_resource,"ceadeus\\snd\\wall");
    return attack && wall;
}
static void ce_wall_audio(unsigned i) {
    uint32_t manager=read32(MAIN+0x1896f5c),r=0;
    if(!manager || !ce_wall_audio_resource || !shell16_scratch)return;
    unsigned area=ce_wall_desc[i].area,slot=ce_wall_desc[i].slot;
    /* Source20C19F8: current area1 request5; area2 slot0 request6,
     * other slots request7. No monster-owner area predicate. The source
     * descriptor XYZ is authoritative, even when all coordinates are0. */
    unsigned request=area==1?5:slot==0?6:7;
    memcpy((void *)(GB+shell16_scratch+448),ce_wall_desc[i].sound_position,12);
    uint32_t args[]={manager,11,ce_wall_audio_resource,request,0,shell16_scratch+448,0};
    (void)guest_call(NULL,0x4ee980,args,7,NULL,0,&r);
}
static bool ce_attack_audio(unsigned request,const float position[3]) {
    uint32_t stage=read32(MAIN+0x188ca48),manager=read32(MAIN+0x1896f5c),r=0;
    /* Source233D438 and owner vt10C/25B2900 both compare source areas.
     * A skipped/missing sound is not failure of the monster's interpreter. */
    if(!stage || read8(ce.actor+0x1054)!=read8(stage+0x49) ||
       !manager || !ce_attack_audio_resource || !shell16_scratch)return false;
    memcpy((void *)(GB+shell16_scratch+448),position,12);
    /* Established water weapon spatial adapter: explicit SRQR, mode11,
     * copied world XYZ, owner cancellation token; no permanent bank swap. */
    uint32_t args[]={manager,11,ce_attack_audio_resource,request,ce.actor,shell16_scratch+448,ce.actor};
    return guest_call(NULL,0x4ee980,args,7,NULL,0,&r)!=0;
}
static void ce_attack_audio4(const float position[3]) {
    if(!ce_attack_audio(4,position))ce.pending_source_events[CE_EVENT_FAMILY39]++;
}
static void ce_audio_release(void) {
    uint32_t r=0;
    if(ce_attack_audio_resource)invoke(0x887660,ce_attack_audio_resource,0,0,0,&r);
    if(ce_wall_audio_resource)invoke(0x887660,ce_wall_audio_resource,0,0,0,&r);
    ce_attack_audio_resource=ce_wall_audio_resource=0;
}
