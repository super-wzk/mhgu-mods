/* JP96 2187F98 -> uShell008/1. Separate equipped-player contact, not a
 * second hammer-head row. 212784C/21279A0 consumes record30 and60 as a
 * radius170 capsule. 27DAC6C offsets only30; 27DAFF8 owns lifetime4. */
#include "water_hm_wave_data.h"
typedef struct {
    uint32_t object,owner,geometry;unsigned area;
    float remaining,tip[3],tail[3];
    bool ending;
} WaterHmWave;
static WaterHmWave hm_waves[4];
static uint32_t hm_wave_geometry,hm_wave_pending,hm_wave_owner;
static const unsigned char *hm_wave_pending_attack;
static uint32_t hm_wave_pending_geometry;
static float hm_wave_pending_lifetime;
static bool hm_wave_pending_yaw_only;
static bool hm_wave_pending_independent_contact;
static WaterHmWave *water_hm_wave(uint32_t object) {
    if(object)for(unsigned i=0;i<4;i++)if(hm_waves[i].object==object)return &hm_waves[i];
    return NULL;
}
static uint32_t water_hm_wave_geometry(uint32_t object) {
    WaterHmWave *w=water_hm_wave(object);return w?w->geometry:0;
}
static bool water_hm_wave_row(Cpu *c) {
    if(hm_wave_owner && c->r[0]==hm_wave_owner) {
        memcpy((void*)(GB+scratch+448),hm_wave_pending_attack,sizeof water_hm_wave_attack);
        c->r[0]=scratch+448;return true;
    }
    return false;
}
static bool water_hm_wave_ready(void) {
    if(hm_wave_geometry)return true;
    uint32_t type=0,manager=read32(MAIN+0x2126a64),result=0;
    uint32_t load=manager?read32(read32(manager)+0x30):0;
    if(!load || !invoke(0x16a4b8,0,0,0,0,&type) || !type)return false;
    uint32_t args[]={manager,type,scratch+1408,1};
    if(!call(load,args,4,NULL,0,&result) || !result)return false;
    if((read32(result+0x50)&0x51)!=1){invoke(0x887660,result,0,0,0,&type);return false;}
    hm_wave_geometry=result;return true;
}
static void water_hm_wave_endpoints(uint32_t object) {
    WaterHmWave *w=water_hm_wave(object);if(!w)return;
    memcpy((void*)(GB+object+0x40),w->tip,12);
    memcpy((void*)(GB+object+0x1000),w->tail,12);
}
static void water_hm_wave_finish(WaterHmWave *w) {
    uint32_t object=w->object,r=0,fn=read32(read32(object)+0x40);
    invoke(0x4a2a50,object,0,0,0,&r);
    if(fn)call(fn,&object,1,NULL,0,&r);
    memset(w,0,sizeof *w);
}
static void water_hm_wave_forget(uint32_t actor) {
    for(unsigned i=0;i<4;i++)if(hm_waves[i].object && hm_waves[i].owner==actor)
        water_hm_wave_finish(&hm_waves[i]);
}
static void water_hm_wave_init_hook(Cpu *c) {
    uint32_t object=c->r[0],request=c->r[1];
    if(!hm_wave_pending || request!=hm_wave_pending || u32(request+12)!=hm_wave_owner) {
        original(c,MAIN+0x46991c);return;
    }
    WaterHmWave *w=NULL;
    for(unsigned i=0;i<4;i++)if(!hm_waves[i].object){w=&hm_waves[i];break;}
    if(!w){c->r[0]=0;return;}
    uint32_t owner=hm_wave_owner,r=0,row=0;
    *w=(WaterHmWave){.object=object,.owner=owner,.geometry=hm_wave_pending_geometry,
        .area=u8(owner+0x1054),.remaining=hm_wave_pending_lifetime};
    Cpu *old=active_cpu;bool nested=in_call;active_cpu=c;in_call=false;
    /* Native common shell init retains the real request/resource lifecycle.
     * The donor's 47C6C0 rejects role1 before constructing contact. Use its
     * common4A24F8 + owner metadata path for both native local/remote roles;
     * 2B7520 retains the native attribution, network flags and KO skills. */
    bool ok=invoke(0x4a24f8,object,request,0,0,&r) && r==1;
    if(ok) {
        *(uint16_t*)(GB+object+0x159e)=u16(owner+0x2522);
        *(uint8_t*)(GB+object+0x15a0)=u8(owner+0x2524);
        for(unsigned i=0;i<3;i++)put32(object+0xfe8+4*i,u32(owner+0xfe8+4*i));
        for(unsigned i=0;i<3;i++)w->tail[i]=f32(owner+0x40+4*i);
        float yaw=u16(owner+0xfec)*(2*PI/65536),pitch=hm_wave_pending_yaw_only?0:u16(owner+0xfe8)*(2*PI/65536);
        w->tip[0]=w->tail[0]+200*sinf(yaw)*cosf(pitch);
        w->tip[1]=w->tail[1]-200*sinf(pitch);
        w->tip[2]=w->tail[2]+200*cosf(yaw)*cosf(pitch);
        float roll=hm_wave_pending_yaw_only?0:u16(owner+0xff0)*(2*PI/65536);
        float dx=w->tip[0]-w->tail[0],dy=w->tip[1]-w->tail[1];
        w->tip[0]=w->tail[0]+cosf(roll)*dx-sinf(roll)*dy;
        w->tip[1]=w->tail[1]+sinf(roll)*dx+cosf(roll)*dy;
        water_hm_wave_endpoints(object);
        ok=invoke(0x4a3060,object,0,0,0,&row);
        uint32_t previous=u32(owner+0x319c);put32(owner+0x319c,w->geometry);
        uint32_t args[]={owner,object,object+0x13a8,1,row,0};
        if(ok)ok=call(MAIN+0x2b7520,args,6,NULL,0,&r) && u8(object+0x13ad);
        put32(owner+0x319c,previous);
        /* HH JP27DAFCC installs4040, without normal weapon flags20/2000.
         * Their GU counterparts8/200 enable owner hitstop and owner-rate
         * contact clocks. Keep native damage/network flags and attribution,
         * but let this independent contact use the global clock as JP does. */
        if(ok && hm_wave_pending_independent_contact)
            put32(object+0x13d8,u32(object+0x13d8)&~0x208u);
    }
    if(!ok)memset(w,0,sizeof *w);
    active_cpu=old;in_call=nested;c->r[0]=ok?1:0;
}
/* Same JP2187F98 shell factory also serves HH subtype6. Its row/shape,
 * yaw-only placement and lifetime differ from hammer subtype1. */
static bool water_hm_wave_spawn(uint32_t geometry,const unsigned char *attack,float lifetime,bool yaw_only,bool independent_contact) {
    uint32_t manager=read32(MAIN+0x1892550),request=0,object=0;
    if(!manager)return false;
    /* 48C4F0 rejects a class whose manager resource is unregistered. HH
     * does not register the hammer donor. Reuse native owner registration,
     * as st003 does, once per owner; retain native quest/owner cleanup. */
    bool registered=false;uint32_t ignored=0;
    for(unsigned i=0;i<16;i++)if(read32(manager+0x68c+36*0x40+4*i)==s.actor)registered=true;
    if(!registered && !invoke(0x48c388,manager,s.actor,36,0,&ignored))return false;
    if(!read32(manager+0x1c+36*4) || !invoke(0x49ae0c,0,0,0,0,&request) || !span(request,16))return false;
    /* Native constructor supplies vtable and DTI. Native manager owns request. */
    put32(request+4,36);put32(request+8,0);put32(request+12,s.actor);
    hm_wave_pending=request;hm_wave_owner=s.actor;hm_wave_pending_attack=attack;
    hm_wave_pending_geometry=geometry;hm_wave_pending_lifetime=lifetime;hm_wave_pending_yaw_only=yaw_only;
    hm_wave_pending_independent_contact=independent_contact;
    bool ok=invoke(0x48c4f0,manager,request,0,0,&object) && object && water_hm_wave(object);
    hm_wave_pending=hm_wave_owner=hm_wave_pending_geometry=0;hm_wave_pending_attack=NULL;
    return ok;
}
static bool water_hm_wave_fire(void) {
    if(hm.wave_fired)return true;
    if(!water_hm_wave_ready())return false;
    if(!water_hm_wave_spawn(hm_wave_geometry,water_hm_wave_attack,4,false,false))return false;
    hm.wave_fired=true;return true;
}
static void water_hm_wave_update_hook(Cpu *c) {
    WaterHmWave *w=water_hm_wave(c->r[0]);
    if(!w){original(c,MAIN+0x469a18);return;}
    Cpu *old=active_cpu;bool nested=in_call;active_cpu=c;in_call=false;
    if(w->ending || !quest_active() || u8(w->owner+0x1054)!=w->area)
        water_hm_wave_finish(w);
    else {
        if(u8(w->object+0x13ad))w->remaining-=f32(w->object+0x1c)*.5f;
        /* 27DAFF8 truncates remaining to int before selecting phase2;
         * 27DB0E0 runs cleanup on the following update, not this one. */
        if(!u8(w->object+0x13ad) || (int)w->remaining<=0)w->ending=true;
        water_hm_wave_endpoints(w->object);original(c,MAIN+0x469a18);
    }
    active_cpu=old;in_call=nested;
}
static void water_hm_wave_destroy_hook(Cpu *c) {
    water_bow_native_forget_object(c->r[0]);
    WaterHmWave *w=water_hm_wave(c->r[0]);if(w)memset(w,0,sizeof *w);
    original(c,MAIN+0x47c68c);
}
