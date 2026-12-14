/* JP96 horn note selectors; native GU PEL construction and cleanup. */
#include "water_hh_effect_vectors.h"
static uint32_t hh_fx_bank;
static struct {uint32_t actor,unit;unsigned selector,joint;} hh_fx_units[32];
static void water_hh_fx_cleanup_hook(Cpu *c) {
    for(unsigned i=0;i<32;i++)if(hh_fx_units[i].unit==c->r[0])memset(&hh_fx_units[i],0,sizeof hh_fx_units[i]);
}
static void water_hh_fx_stop(uint32_t actor) {
    for(unsigned i=0;i<32;i++)if(hh_fx_units[i].unit && (!actor || hh_fx_units[i].actor==actor)) {
        uint32_t unit=hh_fx_units[i].unit,r=0;memset(&hh_fx_units[i],0,sizeof hh_fx_units[i]);
        invoke(0x32a400,unit,1,0,0,&r);
    }
}
static void water_hh_fx_action_stop(uint32_t actor) {
    /* Recipient notification is independent of the performer's action. */
    for(unsigned i=0;i<32;i++)if(hh_fx_units[i].unit && hh_fx_units[i].actor==actor &&
       hh_fx_units[i].selector!=11 && hh_fx_units[i].selector!=14) {
        uint32_t unit=hh_fx_units[i].unit,r=0;memset(&hh_fx_units[i],0,sizeof hh_fx_units[i]);
        invoke(0x32a400,unit,1,0,0,&r);
    }
}
static void water_hh_fx_colour(uint32_t child,uint32_t parent) {
    static const uint32_t colours[]={0xffffffff,0xffff14f0,0xff1414ff,0xffff4b0a,0xff00ff0a,0xff0affff,0xffffd21e,0xff005aff};
    for(unsigned i=0;i<32;i++)if(hh_fx_units[i].unit==parent && hh_fx_units[i].selector>=3 && hh_fx_units[i].selector<=10) {
        put32(child+724,colours[hh_fx_units[i].selector-3]);
        *(uint8_t*)(GB+child+695)=0;*(uint8_t*)(GB+child+738)=1;*(uint8_t*)(GB+child+739)=0;return;
    }
}
static uint32_t water_hh_fx_spawn_vectors(uint32_t a,unsigned selector,unsigned joint,const float pos[3],const float rot[3],const float scale[3]) {
    unsigned slot=0;while(slot<32 && hh_fx_units[slot].unit)slot++;if(slot==32 || !hh_fx_bank)return 0;
    uint32_t parent=water_ls_fx_parent(a),manager=read32(MAIN+0x188a0d4),handle=0,unit=0,r=0,proof=scratch+704;
    if(!parent || !manager || !read32(MAIN+0x2126f48) || !invoke(0x40b10,proof,0,0,0,&r))return 0;
    put32(proof+0x14,joint==255?1:5);{put32(proof+0x1c,2);put32(proof+0xd0,parent);}
    *(uint16_t*)(GB+proof+0x50)=(uint16_t)joint;
    memcpy((void*)(GB+proof+0x20),pos,12);
    if(rot){put32(proof+0x14,u32(proof+0x14)|2);memcpy((void*)(GB+proof+0x30),rot,12);}
    if(scale){put32(proof+0x14,u32(proof+0x14)|0x40000000);memcpy((void*)(GB+proof+0x40),scale,12);}
    if(!invoke(0x3268d8,manager,hh_fx_bank,0,0,&handle) || !handle)return 0;
    uint32_t id=read32(handle+4);
    if(id!=UINT32_MAX && invoke(0x3288c4,416,16,0,0,&unit) && unit) {
        invoke(0x328900,unit,0,0,0,&r);uint32_t args[]={manager,unit,id,2,selector,proof+16};
        if(call(MAIN+0x3267d0,args,6,NULL,0,&r) && r)hh_fx_units[slot]=(typeof(hh_fx_units[slot])){a,unit,selector,joint};
        else {uint32_t fn=read32(read32(unit)+4);if(fn)call(fn,&unit,1,NULL,0,&r);unit=0;}
    }
    invoke(0x326c78,manager,handle,0,0,&r);return unit;
}
static void water_hh_fx_note(uint32_t actor,unsigned colour) {
    if(!hh_fx_bank)hh_fx_bank=water_hh_audio_load(MAIN+0x1889fdc,"water\\hhfx\\bank");
    water_hh_fx_spawn_vectors(actor,colour+2,8,hh_note_position,hh_note_rotation,hh_note_scale);
    float surface;
    uint32_t manager=read32(MAIN+0x2126504),camera=manager?read32(manager+84):0;
    /* REC E4 is actor Y; REC12C is the water surface. JP28D65D0
     * requires both the hunter and the current camera to be submerged. */
    if(camera && water_ls_surface(actor,&surface) && f32(actor+0x44)<surface-70 && f32(camera+68)<surface)
        water_hh_fx_spawn_vectors(actor,13,8,hh_note_position,hh_note_rotation,hh_note_scale);
}

static void water_hh_song_presentation(Cpu *cpu,uint32_t actor,unsigned effect) {
    if(effect==41)return;
    Cpu *old=active_cpu;bool nested=in_call;active_cpu=cpu;in_call=false;
    if(!hh_fx_bank)hh_fx_bank=water_hh_audio_load(MAIN+0x1889fdc,"water\\hhfx\\bank");
    /* JP28D8280 selects14 for water posture3,11 otherwise.2371A54
     * supplies no joint or explicit vectors; native PEL owns its duration. */
    bool water=(actor==s.actor && s.swimming) || water_net_remote(actor) ||
        water_ls_net_remote(actor) || water_sns_net_remote(actor) || water_db_net_remote(actor) ||
        water_lance_net_remote(actor) || water_hm_net_remote(actor) || water_hh_net_remote(actor);
    static const float zero[3]={0,0,0};
    water_hh_fx_spawn_vectors(actor,water?14:11,255,zero,NULL,NULL);
    active_cpu=old;in_call=nested;
}
