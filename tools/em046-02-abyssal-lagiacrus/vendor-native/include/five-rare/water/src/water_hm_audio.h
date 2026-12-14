/* JP96 MSS runs on GU's existing sound cursor and request queue. Neither the
 * actor's permanent native resources nor shared sound banks are replaced. */
#include "../build/weapon-hammer/audio/water_hm_audio_data.h"
#include "../build/weapon-hammer/audio/water_hm_mss_data.h"
static uint32_t hm_audio_mss;
static uint32_t water_hm_audio_load(uint32_t type,const char *path) {
    uint32_t manager=read32(MAIN+0x2126a64),r=0;
    uint32_t fn=manager?read32(read32(manager)+0x30):0;
    if(!fn || !type)return 0;
    memcpy((void*)(GB+scratch+576),path,strlen(path)+1);
    uint32_t args[]={manager,type,scratch+576,1};
    if(!call(fn,args,4,NULL,0,&r) || !r)return 0;
    if(read32(r+0x50)&1)return r;
    uint32_t ignored=0;invoke(0x887660,r,0,0,0,&ignored);return 0;
}
static uint32_t water_hm_audio_request(uint32_t native) {
    if(!native || !span(native+8,64))return 0;
    const char *name=(const char*)(GB+native+8);
    for(unsigned i=0;i<sizeof water_hm_audio_banks/sizeof water_hm_audio_banks[0];i++) {
        if(strncmp(name,water_hm_audio_banks[i].source,64))continue;
        if(!water_hm_audio_banks[i].resource) {
            uint32_t type=0,fn=read32(read32(native)+0x14);
            if(fn && call(fn,&native,1,NULL,0,&type))
                water_hm_audio_banks[i].resource=water_hm_audio_load(type,water_hm_audio_banks[i].target);
        }
        return water_hm_audio_banks[i].resource;
    }
    return 0; /* GU-exclusive equipment has no matching JP96 sound identity. */
}
/* JP20BC754/798/77C ->20BB5B0 bankmode2: the request is unchanged,
 * category0 selects the equipment bank. GU mode4/category0 selects slot4.
 * GU4F0BE8 retains a native resource reference before this scope restores it. */
static void water_hm_audio_charge_post(uint32_t a,unsigned request) {
    uint32_t manager=read32(MAIN+0x1896f5c),at=a+0x129c;
    if(!manager)return;
    uint32_t native=u32(at),converted=water_hm_audio_request(native),r=0;
    if(converted)put32(at,converted);
    uint32_t args[]={manager,a,request,2,2,4,0};
    call(MAIN+0x4f0be8,args,7,NULL,0,&r);
    if(converted)put32(at,native);
}
static void water_hm_audio_charge_event(uint32_t a,unsigned event) {
    /* Source initializer14 and exit77C run for each actor. The two level
     * transitions in2324494 explicitly require the local actor identity. */
    if(event==0)water_hm_audio_charge_post(a,1);
    else if(event==3)water_hm_audio_charge_post(a,0);
    else if(a==local_actor) {
        if(event==1){water_hm_audio_charge_post(a,2);water_hm_audio_charge_post(a,7);}
        else if(event==2)water_hm_audio_charge_post(a,8);
    }
}
static void water_hm_audio_prewarm(uint32_t a) {
    if(!scratch)return;
    if(!hm_audio_mss) {
        uint32_t type=0;
        /* GU4D9E94 returns the resource class descriptor. GU4D9EA4 is
         * the adjacent extension getter ("mss"), not a type object. */
        if(invoke(0x4d9e94,0,0,0,0,&type))
            hm_audio_mss=water_hm_audio_load(type,"water\\hm\\motions");
    }
    static const unsigned slots[]={0,1,2,4};
    for(unsigned i=0;i<4;i++)(void)water_hm_audio_request(read32(a+0x128c+4*slots[i]));
}
static unsigned water_hm_audio_motion(uint32_t a) {
    unsigned packed=u16(a+0x4b4),bank=packed>>8,clip=packed&255;
    if(clip>=39 || forced(a))return 0;
    if(a==s.actor && owned(a) && hm.bank==bank && water_hm_type(a))
        return water_hm_motions[clip];
    WaterHmPeer *p=water_hm_peer(a,false);
    if(p && water_hm_net_remote(a) && water_hm_type(a) && p->runtime.bank==bank)return water_hm_motions[clip];
    return 0;
}
static void water_hm_audio_clock_hook(Cpu *c) {
    uint32_t component=c->r[0];unsigned slot=c->r[1];
    uint32_t a=read32(component+0x164);unsigned motion=a && slot==0?water_hm_audio_motion(a):0;
    if(!motion || !hm_audio_mss){original(c,MAIN+0x4d64a8);return;}
    unsigned channel=u32(component+0x30+slot*4);
    uint32_t key_at=component+0x10+slot*4,resource_at=component+0x150+channel*4;
    uint32_t key=u32(key_at),native=u32(resource_at);
    put32(key_at,motion);put32(resource_at,hm_audio_mss);
    original(c,MAIN+0x4d64a8);
    put32(key_at,key);put32(resource_at,native);
}
/* Group1 consumer: leave4D74F8 to the independently installed monster module.
 * Its native passthrough tail-calls this consumer with the same ABI. */
static void water_hm_audio_command_hook(Cpu *c) {
    uint32_t component=c->r[1],command=c->r[2],raw=hm_audio_mss?read32(hm_audio_mss+0x64):0;
    uint32_t a=read32(component+0x164);unsigned op=read32(command)&255;
    if(!raw || command<raw || command>=raw+WATER_HM_MSS_BYTES || !a ||
       !water_hm_audio_motion(a) || (op!=100 && op!=101 && op!=102)) {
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
    converted=water_hm_audio_request(native);
    if(converted)put32(at,converted);
    original(c,MAIN+0x4d75ec);
    if(converted)put32(at,native);
    active_cpu=old;in_call=nested;
}
