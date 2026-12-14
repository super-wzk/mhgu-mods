/* Native uModel lifecycle from LS/HM; only the Bow guide owns this object.
 * JP2361774 writes world-space bones. GU93F200 must not replace them with
 * bind/animation pose after submission; GU94E250 still submits skin bounds. */
#include "water_bow_guide_rules.h"
static uint32_t bow_guide_resource,bow_guide_model;
static WaterBowGuide bow_guide={1.1f,0};
static void water_bow_guide_stop(bool release) {
    uint32_t r=0;
    if(water_ls_model_live(bow_guide_model))water_ls_model_virtual(bow_guide_model,64,0,0,0);
    bow_guide_model=0;
    if(release && bow_guide_resource){invoke(0x887660,bow_guide_resource,0,0,0,&r);bow_guide_resource=0;bow_guide=(WaterBowGuide){1.1f,0};}
}
static void water_bow_guide_prewarm(void) {
    if(!bow_guide_resource)bow_guide_resource=water_bow_audio_load(MAIN+0x21251c8,"water\\bowguide\\normal");
}
static bool water_bow_guide_create(uint32_t actor) {
    uint32_t model=0,r=0,manager=read32(MAIN+0x2126f48);
    water_bow_guide_prewarm();
    if(!manager || !bow_guide_resource || !invoke(0x539820,4976,16,0,0,&model) || !model)return false;
    if(!invoke(0x53985c,model,8,0,0,&r))return false;
    uint32_t args[]={manager,model,19,MAIN+0x162b858,1};
    if(!call(MAIN+0x3ea218,args,5,NULL,0,&r))return false;
    bow_guide_model=model;
    if(!water_ls_model_virtual(model,164,u8(actor+0x1054),0,0) ||
       !water_ls_model_virtual(model,88,bow_guide_resource,0,0) ||
       read32(model+0x490)!=15 || !read32(model+0x494)) {water_bow_guide_stop(false);return false;}
    put32(model+256,4);putf(model+344,1);
    /*94E224's animation stage and94E250's per-bone pose stage are distinct.
     * Native94E2A4 bit08000000 preserves externally supplied world bones;
     * FBE alone leaves94E7B4 enabled and replaces them with the bind pose. */
    *(uint8_t*)(GB+model+0xfbe)=0;
    put32(model+0x4a8,read32(model+0x4a8)|0x08000000u);
    uint32_t mats=read32(model+248),n=read32(model+252);
    for(unsigned i=0;mats && i<n;i++) {
        uint32_t mat=read32(mats+4*i),set=mat?read32(mat+116):0;
        for(unsigned slot=0;set && slot<4;slot++) {
            uint32_t index=read32(mat+80+8*slot);
            if(index!=UINT16_MAX)invoke(0xb0cab0,mat,slot,index,0,&r);
        }
    }
    return true;
}
static void water_bow_guide_tick(uint32_t actor,float tick) {
    unsigned motion=water_bow_logical(actor);
    if(!water_bow_host_state(actor) || bow.mode!=BOW_ACTION ||
       /* JP22775B0's blend veto corresponds to real GU53A0D8, actor4F4>0. */
       !water_bow_guide_gate(bow.body.request,motion,f32(actor+0x500),f32(actor+0x4f4)>0,(bow.common[0]&(1u<<28))!=0,(u8(actor+0x2749)&1)!=0)) {
        water_bow_guide_stop(false);return;
    }
    const WaterBowSourceEquipment *equipment=water_bow_equipment_source(actor);
    if(!equipment || bow.charge.level>3){water_bow_guide_stop(false);return;}
    unsigned shot=equipment->shot[bow.charge.level];if(shot>=15){water_bow_guide_stop(false);return;}
    /* JP23619D0 indexes the source arrow spec, byte4: its main arrow type.
     * The existing volley table retains source order (main arrow last). */
    const WaterBowVolley *v=&water_bow_volleys[shot];unsigned type=v->arrow[v->count-1].type;
    WaterBowOrigin origin;
    if(!water_bow_native_origin(actor,0,0,0,&origin)){water_bow_guide_stop(false);return;}
    if(!water_ls_model_live(bow_guide_model)){bow_guide_model=0;if(!water_bow_guide_create(actor))return;}
    float matrices[15][16];uint32_t colour=water_bow_guide_step(&bow_guide,type,bow.charge.level,origin.matrix,tick*.5f,matrices);
    uint32_t bones=read32(bow_guide_model+0x494),r=0;
    for(unsigned i=0;i<15;i++)memcpy((void*)(GB+bones+0xa0*i+16),matrices[i],64);
    memcpy((void*)(GB+bow_guide_model+64),origin.matrix+12,12);
    put32(scratch+944,colour);invoke(0x72c08,bow_guide_model,scratch+944,0,0,&r);
}
