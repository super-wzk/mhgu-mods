/* JP96 MSS runs on GU's existing sound cursor and request queue. Neither the
 * actor's permanent native resources nor shared sound banks are replaced. */
#include "../build/weapon-heavybowgun/audio/water_hbg_audio_data.h"
#include "../build/weapon-heavybowgun/audio/water_hbg_mss_data.h"
#include "../build/weapon-heavybowgun/environment-audio/water_hbg_environment_data.h"
static uint32_t hbg_audio_mss;
static uint32_t hbg_audio_armor;
static unsigned water_hbg_armor_request(uint32_t resource) {
    if(!resource)return 0;
    if(!span(resource+8,64))return ~0u;
    const char *path=(const char*)(GB+resource+8);
    for(unsigned i=0;i<sizeof water_hbg_armor_sounds/sizeof *water_hbg_armor_sounds;i++)
        if(!strncmp(path,water_hbg_armor_sounds[i].native,64))return water_hbg_armor_sounds[i].request;
    return ~0u;
}
static unsigned water_hbg_armor_select(const unsigned equipped[4],unsigned category,unsigned selected[3]) {
    if(category==4)return 0;
    if(category==1){selected[0]=equipped[3];return equipped[3]?1:0;}
    unsigned count=0;
    for(unsigned i=0;i<3;i++) {
        if(!equipped[i])continue;
        bool duplicate=false;
        for(unsigned j=0;j<count;j++)if(selected[j]==equipped[i])duplicate=true;
        if(!duplicate)selected[count++]=equipped[i];
    }
    return count;
}
static uint32_t water_hbg_audio_load(uint32_t type,const char *path) {
    uint32_t manager=read32(MAIN+0x2126a64),r=0;
    uint32_t fn=manager?read32(read32(manager)+0x30):0;
    if(!fn || !type)return 0;
    memcpy((void*)(GB+scratch+576),path,strlen(path)+1);
    uint32_t args[]={manager,type,scratch+576,1};
    if(!call(fn,args,4,NULL,0,&r) || !r)return 0;
    if(read32(r+0x50)&1)return r;
    uint32_t ignored=0;invoke(0x887660,r,0,0,0,&ignored);return 0;
}
static uint32_t water_hbg_audio_request(uint32_t native) {
    if(!native || !span(native+8,64))return 0;
    const char *name=(const char*)(GB+native+8);
    for(unsigned i=0;i<sizeof water_hbg_audio_banks/sizeof water_hbg_audio_banks[0];i++) {
        if(strncmp(name,water_hbg_audio_banks[i].source,64))continue;
        if(!water_hbg_audio_banks[i].resource) {
            uint32_t type=0,fn=read32(read32(native)+0x14);
            if(fn && call(fn,&native,1,NULL,0,&type))
                water_hbg_audio_banks[i].resource=water_hbg_audio_load(type,water_hbg_audio_banks[i].target);
        }
        return water_hbg_audio_banks[i].resource;
    }
    return water_lance_audio_request(native); /* Exact JP96 common/voice banks. */
}
static bool water_hbg_audio_armor_command(uint32_t a,unsigned category,unsigned bone) {
    /* JP20BC614: legs, waist, body are deduplicated; arms stay independent.
     * GU4E9F5C's actual table159736C=[5,4,2,3] loads exactly these four
     * equipped material sounds into slots5..8. This is not an armor-ID map. */
    if(category==4)return true; /* JP20BB8E8 deliberately submits nothing. */
    unsigned equipped[4]={0},selected[3]={0};uint32_t native=0;
    for(unsigned i=0;i<4;i++) {
        if((category==1 && i!=3) || (category!=1 && i==3))continue;
        uint32_t resource=read32(a+0x128c+4*(5+i));
        equipped[i]=water_hbg_armor_request(resource);
        if(equipped[i]==~0u)return false; /* Explicit GU-only material boundary. */
        if(resource)native=resource;
    }
    unsigned count=water_hbg_armor_select(equipped,category,selected);
    if(!count)return true;
    if(!hbg_audio_armor) {
        uint32_t type=0,fn=read32(read32(native)+0x14);
        if(fn && call(fn,&native,1,NULL,0,&type))
            hbg_audio_armor=water_hbg_audio_load(type,"water\\hbg\\environment\\arm");
    }
    if(!hbg_audio_armor)return false;
    uint32_t manager=read32(MAIN+0x2126a64),ignored=0;
    if(!manager)return false;
    for(unsigned i=0;i<count;i++) {
        uint32_t args[]={manager,hbg_audio_armor,selected[i],0,bone,a};
        /* Never fall back to a second event after part of this event queued. */
        if(!call(MAIN+0x4f0798,args,6,NULL,0,&ignored))return true;
    }
    return true;
}
static void water_hbg_audio_prewarm(uint32_t a) {
    if(!scratch)return;
    if(!hbg_audio_mss) {
        uint32_t type=0;
        /* GU4D9E94 returns the resource class descriptor. GU4D9EA4 is
         * the adjacent extension getter ("mss"), not a type object. */
        if(invoke(0x4d9e94,0,0,0,0,&type))
            hbg_audio_mss=water_hbg_audio_load(type,"water\\hbg\\motions");
    }
    static const unsigned slots[]={0,1,2,4};
    for(unsigned i=0;i<4;i++)(void)water_hbg_audio_request(read32(a+0x128c+4*slots[i]));
}
static unsigned water_hbg_audio_motion(uint32_t a) {
    unsigned packed=u16(a+0x4b4),bank=packed>>8,clip=packed&255;
    if(clip>=sizeof water_hbg_audio_motions/sizeof water_hbg_audio_motions[0] || forced(a))return 0;
    if(a==s.actor && owned(a) && lbg.bank==bank && water_hbg_type(a))
        return water_hbg_audio_motions[clip];
    WaterLbgPeer *p=water_lbg_peer(a,false);
    if(p && water_lbg_net_remote(a) && water_hbg_type(a) && p->runtime.bank==bank)
        return water_hbg_audio_motions[clip];
    return 0;
}
static void water_hbg_audio_update_hook(Cpu *c) {
    uint32_t component=c->r[0],a=read32(component+0x164);
    if(!hbg_audio_mss || !water_hbg_audio_motion(a)) {
        original(c,MAIN+0x4d5e90);return;
    }
    unsigned channel=(u16(a+0x4b4)>>8)==15?4:1;
    uint32_t at=component+0x150+channel*4,native=u32(at),fallback=u32(component+0x160);
    put32(component+0x30,channel);
    put32(at,hbg_audio_mss);
    if(channel!=4)put32(component+0x160,0);
    original(c,MAIN+0x4d5e90);
    put32(at,native);
    put32(component+0x160,fallback);
}
static void water_hbg_audio_clock_hook(Cpu *c) {
    uint32_t component=c->r[0];unsigned slot=c->r[1];
    uint32_t a=read32(component+0x164);unsigned motion=a && slot==0?water_hbg_audio_motion(a):0;
    if(!motion || !hbg_audio_mss){original(c,MAIN+0x4d64a8);return;}
    unsigned channel=u32(component+0x30+slot*4);
    uint32_t key_at=component+0x10+slot*4,resource_at=component+0x150+channel*4;
    uint32_t key=u32(key_at),native=u32(resource_at);
    put32(key_at,motion);put32(resource_at,hbg_audio_mss);
    original(c,MAIN+0x4d64a8);
    put32(key_at,key);put32(resource_at,native);
}
/* Group1 consumer: leave4D74F8 to the independently installed monster module.
 * Its native passthrough tail-calls this consumer with the same ABI. */
static void water_hbg_audio_command_hook(Cpu *c) {
    uint32_t component=c->r[1],command=c->r[2],raw=hbg_audio_mss?read32(hbg_audio_mss+0x64):0;
    uint32_t a=read32(component+0x164);unsigned op=read32(command)&255;
    if(!raw || command<raw || command>=raw+WATER_HBG_MSS_BYTES || !a ||
       !water_hbg_audio_motion(a) || (op<100 || op>104)) {
        original(c,MAIN+0x4d75ec);return;
    }
    if(op==104) {
        unsigned n=u8(command+2);uint32_t values=command+4+n*4;
        Cpu *old=active_cpu;bool nested=in_call;active_cpu=c;in_call=false;
        bool handled=water_hbg_audio_armor_command(a,u16(values),u16(values+2));
        active_cpu=old;in_call=nested;
        if(handled){c->r[0]=0;return;}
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
    converted=water_hbg_audio_request(native);
    if(converted)put32(at,converted);
    original(c,MAIN+0x4d75ec);
    if(converted)put32(at,native);
    active_cpu=old;in_call=nested;
}

