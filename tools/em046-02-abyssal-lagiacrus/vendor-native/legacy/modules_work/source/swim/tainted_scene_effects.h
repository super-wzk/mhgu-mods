/* Native particle ABI reused from the accepted water-combat emitter adapter.
 * m14 owns its schedules and kind0 camera controller; no m07 scene positions. */
#include "tainted_scene_resources.h"
#include "tainted_scene_controller.h"
static uint32_t tainted_scene_resource;
static struct {
    uint32_t actor,child[3],vtable[3];
    unsigned area,attempts,posts,failures;
    float retry,previous_y,phase,height;
    bool initialized,disabled;
    double peak_us;
} water_fx;
static bool water_fx_ready(void){
    if(tainted_scene_resource)return (read32(tainted_scene_resource+0x50)&0x51)==1;
    uint32_t manager=read32(MAIN+0x2126a64),vt=read32(manager),load=read32(vt+0x30);
    if(!manager || !load || !scratch)return false;
    const char bank[]="wsm14\\fx\\bank";
    memcpy((void*)(GB+scratch+160),bank,sizeof bank);
    uint32_t args[]={manager,MAIN+0x1889fdc,scratch+160,2};
    return call(load,args,4,NULL,0,&tainted_scene_resource) && tainted_scene_resource &&
        (read32(tainted_scene_resource+0x50)&0x51)==1;
}
static uint32_t tainted_fx_spawn(uint32_t resource,unsigned limit,unsigned selector,const float pos[3],const float angles[3]){
    if(selector>=limit)return 0;
    uint32_t manager=read32(MAIN+0x188a0d4),handle=0,r=0,posted=0;
    if(!manager || !read32(MAIN+0x2126f48) || !resource)return 0;
    if(!invoke(0x3268d8,manager,resource,0,0,&handle) || !handle)return 0;
    uint32_t id=read32(handle+4);
    if(id!=UINT32_MAX)do{
        uint32_t unit=0;
        if(!invoke(0x3288c4,416,16,0,0,&unit) || !unit)break;
        invoke(0x328900,unit,0,0,0,&r);
        uint32_t proof=unit+128;
        put32(proof+4,0xa);put32(proof+12,1);*(uint8_t*)(GB+proof+70)=3;
        for(unsigned i=0;i<3;i++){putf(proof+176+4*i,pos[i]);putf(proof+32+4*i,angles?angles[i]*180/PI:0);}
        uint32_t args[]={manager,unit,id,1,selector,0};
        if(call(MAIN+0x3267d0,args,6,NULL,0,&r) && r)posted=unit;
        else{
            uint32_t destroy=read32(read32(unit)+4),arg[]={unit};
            if(destroy)call(destroy,arg,1,NULL,0,&r);
        }
    }while(0);
    invoke(0x326c78,manager,handle,0,0,&r);
    if(posted)water_fx.posts++;else water_fx.failures++;
    return posted;
}
static uint32_t water_fx_spawn(unsigned selector,const float pos[3]){
    return tainted_fx_spawn(tainted_scene_resource,TAINTED_FX_SELECTORS,selector,pos,NULL);
}
static bool tainted_fx_live(unsigned i){
    uint32_t h=water_fx.child[i];
    if(!h || read32(h)!=water_fx.vtable[i] || read32(h+48)==2)return false;
    unsigned life=read32(h+12)&7u;
    return life==1 || life==2;
}
static void tainted_fx_stop(void){
    for(unsigned i=0;i<3;i++){
        uint32_t r=0;
        if(tainted_fx_live(i))invoke(0x32a400,water_fx.child[i],0,0,0,&r);
        water_fx.child[i]=0;
    }
}
/* Source2379568/2B887F4 selects the water draw bucket, never alpha=0.
 * GU AEC900 stores the bucket in each generator's byte45; AFCCC8 restores
 * the authored bucket from unit+0 bits8..15. Native uWater9A71A8 submits
 * bucket16, while the default effect bucket is17. Keep the native queue
 * and EFL blend/colour/alpha functions; do not replace them with a shader. */
static void tainted_fx_pass(uint32_t draw,bool opposite){
    static const uint8_t native_pass[]={17,23,19,15};
    for(uint32_t node=read32(draw+0x1f0);node;node=read32(node+12)){
        uint32_t unit=read32(node+0x34);
        unsigned authored=unit?(read32(unit)>>8)&255:0;
        *(uint8_t*)(GB+node+0x45)=opposite?16:
            (authored<4?native_pass[authored]:17);
    }
}
static void tainted_fx_camera(uint32_t actor,float dt){
    uint32_t manager=read32(MAIN+0x2126504),camera=manager?read32(manager+84):0;
    if(!camera || f32(camera+68)>0){tainted_fx_stop();return;}
    const float *eye=(const float*)(GB+camera+64),*target=(const float*)(GB+camera+96);
    /* Original virtual query uses the selected player's latest source ground
     * result, with water overriding land for record+12C (28A2CF4).
     * Source ground byte6 is group[3] bits16..23, not GU material ID. */
    TaintedGround q=tainted_ground(f32(actor+0x40),f32(actor+0x44),f32(actor+0x48));
    if(isfinite(q.land))water_fx.height=q.land;
    if(isfinite(q.water))water_fx.height=q.water;
    TaintedSceneFrame frame=tainted_scene_frame(eye,target,water_fx.height,
        (q.land_flags&0x80)!=0,water_fx.phase,dt);
    water_fx.phase=frame.phase;
    for(unsigned i=0;i<3;i++){
        if(!tainted_fx_live(i)){
            water_fx.child[i]=water_fx_spawn(TAINTED_CAMERA_SELECTOR+i,frame.anchor[i]);
            if(!water_fx.child[i])continue;
            water_fx.vtable[i]=read32(water_fx.child[i]);
        }
        uint32_t h=water_fx.child[i],r=0;
        memcpy((void*)(GB+h+304),frame.anchor[i],12);
        memcpy((void*)(GB+scratch+192),frame.anchor[i],12);
        invoke(0x32a45c,h,scratch+192,0,0,&r);
        /* 2376B04 classifies all three using the surface anchor. The camera
         * is underwater here: a negative anchor is the same water half. */
        bool opposite=frame.anchor[0][1]>=0;
        float alpha=i==1?(float)frame.alpha/255.f:1.f;
        for(unsigned j=0;j<2;j++){
            uint32_t draw=read32(h+336+4*j);
            if(draw){
                tainted_fx_pass(draw,opposite);
                call(MAIN+0x9bcd00,&draw,1,&alpha,1,&r);
            }
        }
    }
    static bool logged;
    if(!logged && log_line){logged=true;log_line("[TaintedScene] kind=0 effects=100,101,102 source=2321544 actor_vtable=1007d184 surface=%.6f phase=%.3f alpha=%u native_lifecycle=1 rendered_unverified=1\n",water_fx.height,water_fx.phase,frame.alpha);}
}
static void water_fx_tick(uint32_t actor,float dt){
    if(!isfinite(dt) || dt<=0 || s.fault)return;
    unsigned area=u8(actor+0x1054);
    if(water_fx.actor!=actor || !water_fx.initialized || water_fx.area!=area){
        tainted_fx_stop();memset(&water_fx,0,sizeof water_fx);
        water_fx.actor=actor;water_fx.area=area;water_fx.initialized=true;
        water_fx.previous_y=f32(actor+0x44);
    }
    if(area!=1 || water_fx.disabled)return;
    water_fx.retry-=dt;
    if(!tainted_scene_resource || (read32(tainted_scene_resource+0x50)&0x51)!=1){
        if(water_fx.retry>0)return;
        water_fx.retry=60;water_fx.attempts++;
        if(!water_fx_ready())return;
    }
    /* Authored fires belong to the arena SDL. mLoopFrame=100 is native
     * first-update warmup (2A630A4 / GU9B92E0), not a respawn interval. */
    float y=f32(actor+0x44);
    if(water_fx.previous_y>TAINTED_SURFACE_Y && y<=TAINTED_SURFACE_Y){
        float pos[]={f32(actor+0x40),TAINTED_SURFACE_Y,f32(actor+0x48)};
        water_fx_spawn(2,pos); /* Existing common entry splash; unchanged. */
    }
    water_fx.previous_y=y;
    tainted_fx_camera(actor,dt);
}
