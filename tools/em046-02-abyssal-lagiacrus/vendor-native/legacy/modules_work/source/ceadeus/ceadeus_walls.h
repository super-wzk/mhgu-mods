/* Included by CeadeusRuntime.c: real GU receivers, source damage and open bits.
 * GU retains object construction, geometry, serial history and list lifetime.
 * Wall meshes/debris and remote repeat presentation are separate consumers.
 */
#include "ceadeus_wall_data.h"
enum {CE_WALL_COUNT=4,CE_WALL_STRIDE=0x70,CE_WALL_SHAPES=CE_WALL_COUNT*CE_WALL_STRIDE};
static uint32_t wall_data,collision_previous,contact_previous;
static void ce_wall_audio(unsigned i);
static void ce_wall_visual_update(unsigned current);

static bool prepare_wall_data(void) {
    if(wall_data)return true;
    uint32_t a=alloc_guest(CE_WALL_SHAPES+sizeof ce_wall_shapes);
    if(!a || !span(a,CE_WALL_SHAPES+sizeof ce_wall_shapes))return false;
    memcpy((void *)(GB+a+CE_WALL_SHAPES),ce_wall_shapes,sizeof ce_wall_shapes);
    wall_data=a;return true;
}
static void disable_walls(void) {
    if(wall_data)for(unsigned i=0;i<CE_WALL_COUNT;i++)
        *(uint8_t *)(GB+wall_data+i*CE_WALL_STRIDE+5)=0;
}
static bool initialize_walls(void) {
    if(ce.walls_ready)return true;
    uint32_t result;
    for(unsigned i=0;i<CE_WALL_COUNT;i++) {
        uint32_t receiver=wall_data+i*CE_WALL_STRIDE;
        if(!invoke(0x1699bc,receiver,0,0,0,&result))return false;
        uint32_t args[]={receiver,wall_data+CE_WALL_SHAPES+i*88,4,0,0};
        if(!guest_call(NULL,0x169b08,args,5,NULL,0,&result))return false;
        /* Native type4 with no owner has no actor area to inherit. As in
         * original218FE58, assign the descriptor's area after native setup. */
        *(uint8_t *)(GB+receiver+7)=ce_wall_desc[i].area;
    }
    ce.walls_ready=true;
    /* Fresh map state only. Save restoration remains a separate producer;
     * do not turn all unknown scene queries into false. */
    ce.scene_known|=(1u<<6)|(1u<<7)|(1u<<8);
    return true;
}
static void forward_shared(Cpu *c,uint32_t rva,uint32_t previous) {
    if(previous){c->pc=previous;runtime_dispatch(c);}
    else original(c,MAIN+rva);
}
static void wall_open(unsigned i,bool presentation) {
    unsigned area=ce_wall_desc[i].area,bit=1u<<ce_wall_desc[i].slot;
    ce.wall_bits[area]|=(uint8_t)bit;
    if(presentation) {
        ce.wall_pending[area]|=(uint8_t)bit;
        ce_wall_audio(i);
    }
    unsigned scene=ce_wall_desc[i].scene;
    if(scene!=255) {
        ce.scene_known|=1u<<scene;ce.scene_values|=1u<<scene;
        if(presentation)ce.scene_pending|=1u<<scene;
    }
}
static void collision_hook(Cpu *c) {
    /* Enter after the native per-frame list clear, immediately before real
     * pair processing. This avoids relying on actor/species callback order. */
    if(ce.ready && ce.walls_ready && private_actor(ce.actor)) {
        Cpu *old=active_cpu;active_cpu=c;uint32_t result;
        uint32_t stage=read32(MAIN+0x188ca48);
        unsigned current=read8(stage+0x49);
        for(unsigned i=0;i<CE_WALL_COUNT;i++) {
            uint32_t r=wall_data+i*CE_WALL_STRIDE;
            unsigned area=ce_wall_desc[i].area,bit=1u<<ce_wall_desc[i].slot;
            bool active=read8(r+5)==1,contact=read8(r+6)==1;
            bool opened_active=(ce.wall_bits[area]&bit) && active;
            int16_t amount;memcpy(&amount,(void *)(GB+r+0x34),2);
            /* Original218D5E4: current area requires active contact (or
             * an already-open active receiver); remote area accepts a
             * contact, but only active->disabled changes the open state. */
            bool eligible=area==current?((contact && active)||opened_active):(contact||opened_active);
            if(eligible && (amount>=ce_wall_desc[i].threshold || opened_active)) {
                *(uint8_t *)(GB+r+5)=0;
                if(area==current || active)wall_open(i,area==current);
            }
            /* Native update resets contact FF and owns cooldown. Source
             * private amount remains in native+34, with signed16 semantics. */
            if(!invoke(0x169ad0,r,0,0,0,&result)){ce.gu.failed=1;break;}
            /* GU16ACB8 likewise skips shape caching for inactive receivers. */
            if(read8(r+5) && (!invoke(0x169c3c,r,0,0,0,&result) ||
               !invoke(0x169c24,r,0,0,0,&result))){ce.gu.failed=1;break;}
        }
        ce_wall_visual_update(current);
        active_cpu=old;
    }
    forward_shared(c,CE_HOST_COLLISION_PROCESS,collision_previous);
}
static void wall_contact_hook(Cpu *c) {
    uint32_t receiver=c->r[2],attack=c->r[1];
    bool ours=ce.ready && ce.walls_ready && receiver>=wall_data &&
        receiver<wall_data+CE_WALL_SHAPES && (receiver-wall_data)%CE_WALL_STRIDE==0 &&
        private_actor(ce.actor);
    int16_t amount=0;uint8_t history=0;uint32_t packed=0;
    if(ours) {
        memcpy(&amount,(void *)(GB+receiver+0x34),2);
        history=read8(receiver+0x44);packed=read32(attack+0x48);
    }
    forward_shared(c,CE_HOST_WALL_CONTACT,contact_previous);
    /* 169D04 advances the native20-entry serial ring only after real
     * geometry succeeds. No synthetic contact, new deduper or HP polling. */
    if(ours && read8(receiver+0x44)!=history) {
        unsigned index=((packed>>18)&15u)%9u;
        uint16_t total=(uint16_t)((int32_t)amount+ce_wall_damage[index]);
        memcpy((void *)(GB+receiver+0x34),&total,2);
    }
}
