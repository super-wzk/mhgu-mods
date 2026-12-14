/* Original Cafe EFLs through native GU particles. No retained unit pointer, renderer or
 * per-particle update. ABI: pinned super-wzk SDK particle.rs. Optional visuals
 * never write the hunter or decide whether movement can continue. */
#include "water_effect_emitters.h"
#ifndef WATER_NIGHT_HUNT
#define WATER_NIGHT_HUNT 0
#endif
#define WATER_EMITTERS (sizeof water_splash_emitters/sizeof water_splash_emitters[0])
static uint32_t a033_scene_resource;
static struct {
    uint32_t actor; unsigned area,attempts,posts,failures;
    float retry,bubble[2],shore[WATER_EMITTERS],previous_y;
    uint32_t random;
    uint8_t logged[WATER_FX_SELECTORS];
    unsigned cursor;
    uint32_t mist,mist_vtable;
    bool mist_started,mist_live_logged;
    bool initialized,disabled;
    double peak_us;
} a033_water_fx;

/* Local visual RNG never consumes the host's combat/item random stream.
 * Source uStageEffect 237D788/237DAxx chooses min+U*(max-min); identical
 * source random draws are not claimed for this engine adapter. */
static float water_fx_period(float minimum,float maximum) {
    uint32_t x=a033_water_fx.random?a033_water_fx.random:0x6222a501;
    x^=x<<13;x^=x>>17;x^=x<<5;a033_water_fx.random=x;
    return minimum+(maximum-minimum)*(float)(x>>8)*(1.0f/16777216.0f);
}

static bool a033_water_fx_ready(void) {
    if(a033_scene_resource)return (read32(a033_scene_resource+0x50)&0x51)==1;
    uint32_t manager=read32(MAIN+0x2126a64),vt=read32(manager),load=read32(vt+0x30);
    if(!manager || !load || !scratch)return false;
    const char bank[]="wsm07\\fx\\bank";
    memcpy((void*)(GB+scratch+160),bank,sizeof bank);
    uint32_t args[]={manager,MAIN+0x1889fdc,scratch+160,2}; /* Native async queue. */
    return call(load,args,4,NULL,0,&a033_scene_resource) && a033_scene_resource &&
        (read32(a033_scene_resource+0x50)&0x51)==1;
}
static uint32_t a033_water_fx_spawn(unsigned selector,const float pos[3],const float angles[3]) {
    if(selector>=WATER_FX_SELECTORS)return false;
    uint32_t manager=read32(MAIN+0x188a0d4),handle=0,r=0;
    if(!manager || !read32(MAIN+0x2126f48) || !a033_scene_resource)return false;
    /* Resolve the whole required ABI before acquiring native ownership. */
    const uint32_t calls[]={0x3268d8,0x3288c4,0x328900,0x3267d0,0x326c78};
    for(unsigned i=0;i<sizeof calls/sizeof calls[0];i++)if(!lookup(MAIN+calls[i]))return false;
    if(!invoke(0x3268d8,manager,a033_scene_resource,0,0,&handle) || !handle)return false;
    unsigned accepted=0;uint32_t id=read32(handle+4),posted_unit=0;
    if(id!=UINT32_MAX)do {
        uint32_t unit=0;
        if(!invoke(0x3288c4,416,16,0,0,&unit) || !unit)break;
        if(!span(unit,416))break; /* Native allocator returned an invalid span. */
        invoke(0x328900,unit,0,0,0,&r);
        uint32_t proof=unit+128;
        put32(proof+4,0xa);put32(proof+12,1);*(uint8_t*)(GB+proof+70)=3;
        for(unsigned i=0;i<3;i++) {
            putf(proof+176+4*i,pos[i]);putf(proof+32+4*i,angles[i]*180/PI);
        }
        uint32_t args[]={manager,unit,id,1,selector,0};
        if(call(MAIN+0x3267d0,args,6,NULL,0,&r) && r){accepted++;posted_unit=unit;}
        else {
            uint32_t vt=read32(unit),destroy=read32(vt+4),arg[]={unit};
            if(destroy)call(destroy,arg,1,NULL,0,&r);
        }
    } while(0);
    invoke(0x326c78,manager,handle,0,0,&r);
    a033_water_fx.posts+=accepted;
    if(!accepted)a033_water_fx.failures++;
    if(log_line && accepted && a033_water_fx.logged[selector]<2) {
        a033_water_fx.logged[selector]++;
        log_line("[WaterFX] selector=%u source=%s area=%u submitted=%u bank=%08x pos=(%.1f,%.1f,%.1f) native_emitter=1 rendered_unverified=1\n",
            selector,selector==21?"moya_01":selector==22?"moya_02":
                selector>=WATER_CAMERA_MIST_SELECTOR?"camera_mist_100":"water",
            a033_water_fx.area,accepted,a033_scene_resource,pos[0],pos[1],pos[2]);
    }
    return posted_unit;
}
static bool a033_water_fx_post(unsigned selector,const float pos[3],const float angles[3]) {
    return a033_water_fx_spawn(selector,pos,angles)!=0;
}
static bool water_mist_live(void) {
    uint32_t h=a033_water_fx.mist;
    if(!h || read32(h)!=a033_water_fx.mist_vtable || read32(h+48)==2)return false;
    unsigned life=read32(h+12)&7u;
    return life==1 || life==2;
}
static void water_mist_stop(void) {
    uint32_t r=0;
    if(water_mist_live())invoke(0x32a400,a033_water_fx.mist,0,0,0,&r);
    a033_water_fx.mist=0;a033_water_fx.mist_started=false;a033_water_fx.mist_live_logged=false;
}
static void water_camera_mist_tick(unsigned area) {
    /* JP20D7A58/20D7C78 creates kind4 in map7 areas1..3. Its actual
     * dispatch is2322414->2321E44 (not the kind0/3 surface controller).
     * JP2321F8C rejects an above-water CAMERA;23222020/208C anchors
     * the emitter150 units along the normalized eye->target vector.
     * The original EFL owns emission and particle fades, not a new timer. */
    uint32_t manager=read32(MAIN+0x2126504),camera=manager?read32(manager+84):0;
    if(!area || area>3 || !camera){water_mist_stop();return;}
    const float *eye=(const float*)(GB+camera+64),*target=(const float*)(GB+camera+96);
    if(eye[1]>0){water_mist_stop();return;}
    float direction[3],length=0;
    for(unsigned i=0;i<3;i++){direction[i]=target[i]-eye[i];length+=direction[i]*direction[i];}
    length=sqrtf(length);if(!(length>0))return;
    float position[3];
    for(unsigned i=0;i<3;i++)position[i]=eye[i]+150*direction[i]/length;
    uint32_t r=0;
    if(!water_mist_live()) {
        a033_water_fx.mist=0;a033_water_fx.mist_started=false;
        const float zero[3]={0,0,0};
        a033_water_fx.mist=a033_water_fx_spawn(WATER_CAMERA_MIST_SELECTOR+area-1,position,zero);
        if(!a033_water_fx.mist)return;
        a033_water_fx.mist_vtable=read32(a033_water_fx.mist);a033_water_fx.mist_started=true;
    }
    if(!water_mist_live())return;
    uint32_t h=a033_water_fx.mist;
    /* Keep the queued request's initial anchor current as well as both
     * native draw children: async creation can finish on a later update. */
    memcpy((void*)(GB+h+304),position,12);
    memcpy((void*)(GB+scratch+192),position,12);
    invoke(0x32a45c,h,scratch+192,0,0,&r);
    if(!a033_water_fx.mist_live_logged && (read32(h+336) || read32(h+340))) {
        a033_water_fx.mist_live_logged=true;
        if(log_line)log_line("[WaterMist] source=m07a%02ud_100 kind=4 area=%u handle=%08x draws=%08x/%08x eye=(%.1f,%.1f,%.1f) anchor=(%.1f,%.1f,%.1f) distance=150 native_lifecycle=1 rendered_unverified=1\n",
            area,area,h,read32(h+336),read32(h+340),eye[0],eye[1],eye[2],
            position[0],position[1],position[2]);
    }
}
static void a033_water_fx_tick(uint32_t actor,float dt) {
    if(!isfinite(dt) || dt<=0 || s.fault)return;
    unsigned area=u8(actor+0x1054);
    if(area>3){water_mist_stop();return;}
    if(a033_water_fx.actor!=actor) {
        water_mist_stop();
        memset(&a033_water_fx,0,sizeof a033_water_fx);a033_water_fx.actor=actor;
    }
    if(!a033_water_fx.initialized || a033_water_fx.area!=area) {
        water_mist_stop();
        a033_water_fx.initialized=true;a033_water_fx.area=area;a033_water_fx.cursor=0;
        for(unsigned i=0;i<2;i++)a033_water_fx.bubble[i]=water_fx_period(water_bubble_periods[i][0],water_bubble_periods[i][1]);
        a033_water_fx.previous_y=f32(actor+0x44);
        for(unsigned i=0;i<WATER_EMITTERS;i++)a033_water_fx.shore[i]=
            water_fx_period(water_splash_emitters[i].minimum,water_splash_emitters[i].maximum);
    }
    if(a033_water_fx.disabled)return;
    /* Native ticks. No catch-up emission after pause, load or long frame. */
    dt=fminf(dt,2);a033_water_fx.retry-=dt;
    if(!a033_scene_resource || (read32(a033_scene_resource+0x50)&0x51)!=1) {
        if(a033_water_fx.retry>0)return;
        a033_water_fx.retry=60;
        if(!a033_water_fx_ready()) {
            if(++a033_water_fx.attempts>=10) {
                a033_water_fx.disabled=true;
                if(log_line)log_line("[WaterFX] optional bank unavailable; swimming remains active\n");
            }
            return;
        }
        if(log_line)log_line("[WaterFX] private bank ready: %u source scene objects; full EFL layers; hunter bubble activation adapted\n",(unsigned)WATER_EMITTERS);
    }
    LARGE_INTEGER begun,end,freq;QueryPerformanceCounter(&begun);
    water_camera_mist_tick(area);
    const float zero[3]={0,0,0};bool posted=false;
    if(area==0) {
        float y=f32(actor+0x44);
        if(a033_water_fx.previous_y>50 && y<=50) {
            float pos[]={f32(actor+0x40),50,f32(actor+0x48)};
            a033_water_fx_post(WATER_ENTRY_SELECTOR,pos,zero);posted=true;
        }
        a033_water_fx.previous_y=y;
    } else if(!WATER_NIGHT_HUNT && s.swimming && !forced(actor)) {
        for(unsigned i=0;i<2;i++)a033_water_fx.bubble[i]-=dt;
        for(unsigned i=0;i<2;i++)if(!posted && a033_water_fx.bubble[i]<0) {
            /* Source two-layer resource, native spatial spread and curves.
             * Trigger/anchor are explicitly still a visual adapter. */
            float yaw=u16(actor+0xfec)*(2*PI/65536);
            float pos[]={f32(actor+0x40)-22*sinf(yaw),f32(actor+0x44)-35,
                         f32(actor+0x48)-22*cosf(yaw)};
            a033_water_fx_post(i,pos,zero);
            a033_water_fx.bubble[i]+=water_fx_period(water_bubble_periods[i][0],water_bubble_periods[i][1]);posted=true;
        }
    }
    /* Scene particles are independent of the hunter's swimming/item state.
     * The original reference names identify their area; the eight formerly
     * omitted objects include the camp leaves and seven area3 emitters.
     * Simultaneous source deadlines stay simultaneous, without a frame queue. */
    for(unsigned i=0;i<WATER_EMITTERS;i++) {
        const WaterEmitter *e=water_splash_emitters+i;
        /* A033 now uses the original m07d quest environment. Restore its
         * two mist emitters; the old m21 flag must not suppress them. Keep
         * unrelated ambient/bubble adapters outside this focused change. */
        if(e->area!=area || (WATER_NIGHT_HUNT && e->selector!=21 && e->selector!=22))continue;
        a033_water_fx.shore[i]-=dt;
        if(a033_water_fx.shore[i]<0) {
            a033_water_fx_post(e->selector,e->pos,e->angle);
            a033_water_fx.shore[i]+=water_fx_period(e->minimum,e->maximum);
        }
    }
    QueryPerformanceCounter(&end);QueryPerformanceFrequency(&freq);
    double us=(double)(end.QuadPart-begun.QuadPart)*1000000/freq.QuadPart;
    if(us>a033_water_fx.peak_us)a033_water_fx.peak_us=us;
    if(a033_water_fx.failures>=6) {
        a033_water_fx.disabled=true;
        if(log_line)log_line("[WaterFX] repeated native post failure; optional effects stopped, swimming retained\n");
    }
}
