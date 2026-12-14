/* JP96 MSS runs on GU's existing sound cursor and request queue. Neither the
 * actor's permanent native resources nor shared sound banks are replaced. */
#include "../build/weapon-bow/audio/water_bow_audio_data.h"
#include "../build/weapon-bow/audio/water_bow_mss_data.h"
static uint32_t bow_audio_mss;
static uint32_t bow_audio_common;
static uint32_t water_bow_audio_load(uint32_t type,const char *path) {
    uint32_t manager=read32(MAIN+0x2126a64),r=0;
    uint32_t fn=manager?read32(read32(manager)+0x30):0;
    if(!fn || !type)return 0;
    memcpy((void*)(GB+scratch+576),path,strlen(path)+1);
    uint32_t args[]={manager,type,scratch+576,1};
    if(!call(fn,args,4,NULL,0,&r) || !r)return 0;
    if(read32(r+0x50)&1)return r;
    uint32_t ignored=0;invoke(0x887660,r,0,0,0,&ignored);return 0;
}
static uint32_t water_bow_audio_request(uint32_t native) {
    if(!native || !span(native+8,64))return 0;
    const char *name=(const char*)(GB+native+8);
    for(unsigned i=0;i<sizeof water_bow_audio_banks/sizeof water_bow_audio_banks[0];i++) {
        if(strncmp(name,water_bow_audio_banks[i].source,64))continue;
        if(!water_bow_audio_banks[i].resource) {
            uint32_t type=0,fn=read32(read32(native)+0x14);
            if(fn && call(fn,&native,1,NULL,0,&type))
                water_bow_audio_banks[i].resource=water_bow_audio_load(type,water_bow_audio_banks[i].target);
        }
        return water_bow_audio_banks[i].resource;
    }
    return water_hm_audio_request(native); /* Existing private JP96 voice/common banks. */
}
/* JP2097E88 uses name table10015348 and enum2096840: index1 is
 * snd_common, enum7. Reuse its already converted baseline resource. */
static uint32_t water_bow_audio_common(uint32_t actor) {
    if(!bow_audio_common) {
        uint32_t native=read32(actor+0x128c),type=0;
        uint32_t getter=native?read32(read32(native)+0x14):0;
        if(getter && call(getter,&native,1,NULL,0,&type))
            bow_audio_common=water_bow_audio_load(type,"water\\hm\\common");
    }
    return bow_audio_common;
}
static void water_bow_audio_world(uint32_t actor,unsigned request,bool player_bank,const float position[3]) {
    /* Source20BCA38/20BCB3C/20BD768 are local-owner producers. GU's real
     * shell spatial queue uses mode11; 4EE980 copies XYZ and retains SRQR.
     * Keep no shell pointer in the deferred queue after its phase2 destroy. */
    if(actor!=local_actor)return;
    uint32_t manager=read32(MAIN+0x1896f5c),r=0;
    if(!manager)return;
    uint32_t resource=player_bank?water_bow_audio_request(read32(actor+0x1298)):
        water_bow_audio_common(actor);
    if(!resource)return;
    uint32_t sp=active_cpu->r[13],out=(sp-16)&~15u;uint8_t saved[16];
    memcpy(saved,(void*)(GB+out),16);memcpy((void*)(GB+out),position,12);active_cpu->r[13]=out;
    uint32_t args[]={manager,11,resource,request,actor,out,actor};
    call(MAIN+0x4ee980,args,7,NULL,0,&r);
    memcpy((void*)(GB+out),saved,16);active_cpu->r[13]=sp;
}
/* JP20BC9F0 selects4/5/6 plus50 in water posture3, then20BB5B0
 * mode2/category0 retains that request ID. GU mode4/category0 selects
 * the weapon bank at129C. The source position is the actor's world position,
 * also the native queue's default anchor; no camera/joint anchor is substituted. */
static void water_bow_audio_charge_level(uint32_t actor,unsigned level) {
    if(level<1 || level>3)return;
    uint32_t manager=read32(MAIN+0x1896f5c),at=actor+0x129c,r=0;
    if(!manager)return;
    uint32_t native=u32(at),converted=water_bow_audio_request(native);
    if(!converted)return;
    put32(at,converted);
    uint32_t args[]={manager,actor,53+level,2,2,4,0};
    call(MAIN+0x4f0be8,args,7,NULL,0,&r);
    put32(at,native);
}
static void water_bow_audio_prewarm(uint32_t a) {
    if(!scratch)return;
    if(!bow_audio_mss) {
        uint32_t type=0;
        /* GU4D9E94 returns the resource class descriptor. GU4D9EA4 is
         * the adjacent extension getter ("mss"), not a type object. */
        if(invoke(0x4d9e94,0,0,0,0,&type))
            bow_audio_mss=water_bow_audio_load(type,"water\\bow\\motions");
    }
    static const unsigned slots[]={0,1,2,3,4};
    for(unsigned i=0;i<5;i++)(void)water_bow_audio_request(read32(a+0x128c+4*slots[i]));
}
static unsigned water_bow_audio_motion(uint32_t a) {
    return forced(a)?0:water_bow_logical(a);
}
static void water_bow_audio_clock_hook(Cpu *c) {
    uint32_t component=c->r[0];unsigned slot=c->r[1];
    uint32_t a=read32(component+0x164);unsigned motion=a && slot==0?water_bow_audio_motion(a):0;
    if(!motion || !bow_audio_mss){original(c,MAIN+0x4d64a8);return;}
    unsigned channel=u32(component+0x30+slot*4);
    uint32_t key_at=component+0x10+slot*4,resource_at=component+0x150+channel*4;
    uint32_t key=u32(key_at),native=u32(resource_at);
    put32(key_at,motion);put32(resource_at,bow_audio_mss);
    original(c,MAIN+0x4d64a8);
    put32(key_at,key);put32(resource_at,native);
}
/* Group1 consumer: leave4D74F8 to the independently installed monster module.
 * Its native passthrough tail-calls this consumer with the same ABI. */
static void water_bow_audio_command_hook(Cpu *c) {
    uint32_t component=c->r[1],command=c->r[2],raw=bow_audio_mss?read32(bow_audio_mss+0x64):0;
    uint32_t a=read32(component+0x164);unsigned op=read32(command)&255;
    if(!raw || command<raw || command>=raw+WATER_BOW_MSS_BYTES || !a ||
       !water_bow_audio_motion(a) || (op<100 || op>104)) {
        original(c,MAIN+0x4d75ec);return;
    }
    /* Source mode2 (20BB660) keeps the request ID. Source mode3's terrain
     * attribute mapping is not used by opcode102. GU mode4 selects2/3/4. */
    unsigned slot=op==101?1:0;
    if(op==102) {
        unsigned n=u8(command+2);uint32_t values=command+4+n*4;
        int category=(int16_t)u16(values);slot=category==1?2:category==2?3:4;
    }
    uint32_t at=a+0x128c+4*slot,native=u32(at),converted=0;
    Cpu *old=active_cpu;bool nested=in_call;active_cpu=c;in_call=false;
    converted=water_bow_audio_request(native);
    if(converted)put32(at,converted);
    original(c,MAIN+0x4d75ec);
    if(converted)put32(at,native);
    active_cpu=old;in_call=nested;
}
