/* Source scene49 -> native GU event camera stack. Observe the actual event
 * stage1DE34, as fortress does at21AFC, AFTER ordinary camera control.
 * The conditional normal-camera consumer149C0 is not a scene-start service. */
#include "ceadeus_intro.h"
static uint32_t ce_demo_scratch;
static uint32_t ce_demo_admission_mask;
static unsigned ce_demo_admission_logs;
static bool ce_demo_event_observed;
static bool ce_demo_applying;
static struct {uint32_t root,widgets[24],visible;} ce_demo_hud;

static void ce_demo_record(const CeDemoPose *pose,float record[16]) {
    memset(record,0,64);record[0]=pose->fov;
    memcpy(record+4,pose->eye,12);memcpy(record+8,pose->target,12);
    /* Source227E184 ->227D134: quantize roll BEFORE the basis rotation.
     * The scene49 zero bin retains its exact existing world-Y record. */
    float radians=-(pose->roll*0.01745329424738884f);
    float biased=fmaf(radians,651.8986206054688f,12582912.f);
    uint32_t bits;memcpy(&bits,&biased,4);unsigned bin=bits&4095u;
    record[13]=1;
    if(bin) {
        float back[3],right[3],up[3];
        for(unsigned i=0;i<3;i++)back[i]=pose->eye[i]-pose->target[i];
        float length=sqrtf(back[0]*back[0]+back[1]*back[1]+back[2]*back[2]);
        for(unsigned i=0;i<3;i++)back[i]/=length;
        right[0]=back[2];right[1]=0;right[2]=-back[0];
        length=sqrtf(right[0]*right[0]+right[2]*right[2]);
        right[0]/=length;right[2]/=length;
        up[0]=back[1]*right[2];up[1]=back[2]*right[0]-back[0]*right[2];up[2]=-back[1]*right[0];
        float angle=(float)bin*(6.2831854820251465f/4096.f),sn=sinf(angle),cs=cosf(angle);
        for(unsigned i=0;i<3;i++)record[12+i]=fmaf(sn,right[i],cs*up[i]);
    }
}
static bool ce_demo_request(unsigned action) {
    uint32_t result=0,args[]={ce.actor,13,action,1,0};
    return guest_call(NULL,0x76154,args,5,NULL,0,&result) &&
        read8(ce.actor+0x73e0)==13 && read8(ce.actor+0x73e1)==action;
}
static void ce_demo_release(bool exit_action) {
    if(ce.demo.playing && ce.demo.stack &&
       read32(ce.demo.stack+0x39c)==ce.demo.level) {
        uint32_t args[]={ce.demo.stack,0},result=0;float blend[]={1};
        guest_call(NULL,0x1635c,args,2,blend,1,&result);
    }
    ce_music_release();
    ce.demo.playing=false;ce.demo.waiting=false;ce.demo.surface_hold=false;
    if(exit_action && read8(ce.actor+0x73e0)==13 && read8(ce.actor+0x73e1)==(ce.demo.scene==50?2:0)) {
        if(!ce_demo_request(ce.demo.scene==50?5:4))ce.gu.failed=1;
        else if(ce.demo.scene==50) {
            /* Commit 13/5 phase 0 (Area 3 start combat pose) immediately, then enter
             * GU's native discovered/combat state (0x7e2a4 -> 0xbcb9c alert=1 +
             * 0xa4444 red-eye/lock-on + group 5 combat AI + 0x82510 think). */
            if(active_cpu) {
                Cpu actor_cpu=*active_cpu;actor_cpu.r[0]=ce.actor;dispatch_hook(&actor_cpu);
            }
            uint32_t r=0;
            invoke(0x7e2a4,ce.actor,1,1,0,&r);
        }
    }
}
static bool ce_demo_camera_owned(void) {
    uint32_t manager=read32(MAIN+0x184d750);
    return manager && read32(manager+0x54)==ce.demo.camera &&
        ce.demo.stack && read32(ce.demo.stack+0x39c)>=ce.demo.level;
}
static void ce_demo_consumer_hook(Cpu *c) {
    /* 2225C can call254A0 ->149C0 before21AFC's event stage. Once our
     * movie owns this stack, defer that consumption to the event stage.
     * Otherwise the native blend/stack clocks advance twice per update.
     * The explicit event application still runs all preceding owners. */
    if(ce.demo.playing && !ce_demo_applying &&
       c->r[0]==ce.demo.stack && c->r[1]==ce.demo.camera && ce_demo_camera_owned()) {
        c->r[0]=0;return;
    }
    forward_shared(c,CE_HOST_INTRO_CONSUMER,intro_consumer_previous);
}
static void ce_demo_reset_hook(Cpu *c) {
    /* Like fortress, observe the real1E954 lifecycle, not a fabricated
     * count loss:1E954 clears resource slots230/2F0, NOT stack+490. */
    Cpu *old=active_cpu;active_cpu=c;
    if(ce.demo.playing && c->r[0]==ce.demo.camera)ce_demo_release(true);
    forward_shared(c,CE_HOST_INTRO_RESET,intro_reset_previous);
    active_cpu=old;
}
static void ce_demo_hunter_hook(Cpu *c) {
    /* A request is not an accepted movie. In particular29B8E8 also owns
     * entry/action/scene state and WaterSwim's lifecycle. Never stop it
     * while waiting for the camera and actor to finish their admission.
     * Acquire control only after the real162A8 has accepted our camera. */
    if(ce.ready && ce.demo.playing && private_actor(ce.actor)) {
        /* Stack loss or camera replacement is also cancellation. The real
         * reset is handled separately at1E954, since it retains this stack. */
        if(!ce_demo_camera_owned()) {
            Cpu *old=active_cpu;active_cpu=c;ce_demo_release(true);active_cpu=old;
        }
        if(ce.demo.playing && ce.demo.hunter && c->r[0]==ce.demo.hunter){c->r[0]=0;return;}
    }
    uint32_t hunter=c->r[0];
    forward_shared(c,CE_HOST_INTRO_HUNTER,intro_hunter_previous);
    ce_test_place_hunter(c,hunter);
}
static void ce_demo_hud_hook(Cpu *c) {
    Cpu *old=active_cpu;active_cpu=c;
    uint32_t hud=c->r[0],table=read32(hud+0x34),result=0;
    bool movie=ce.ready && ce.demo.playing && private_actor(ce.actor) && ce_demo_camera_owned();
    /* Restore actual prior visibility before native interaction decisions.
     * Read only the current root/table; never dereference an old widget. */
    if(ce_demo_hud.root && (!movie || ce_demo_hud.root!=hud)) {
        if(ce_demo_hud.root==hud && read8(hud+0xf0))
            for(unsigned i=0;i<24;i++)
                if((ce_demo_hud.visible&(1u<<i)) &&
                   read32(table+4*i)==ce_demo_hud.widgets[i])
                    invoke(0x65cbe8,hud,i,0,0,&result);
        memset(&ce_demo_hud,0,sizeof ce_demo_hud);
    }
    forward_shared(c,CE_HOST_INTRO_HUD,intro_hud_previous);
    /* 66601C owns24 root widgets, not only interaction groups4/19/20.
     * Native56DDB4 gates draw event1 on root widget18. WaterStageAlias's
     * full-map child can update normally while its root cannot draw. */
    if(movie) {
        ce_demo_hud.root=hud;
        for(unsigned i=0;i<24;i++) {
            uint32_t widget=read32(table+4*i);
            if(widget!=ce_demo_hud.widgets[i]) {
                ce_demo_hud.widgets[i]=widget;ce_demo_hud.visible&=~(1u<<i);
                if(widget && read8(widget+0x18))ce_demo_hud.visible|=1u<<i;
            }
            invoke(0x65cc0c,hud,i,0,0,&result);
        }
    }
    active_cpu=old;
}
/* GU native event-camera input20944/20958 reads the edge field and
 * obtains the configured confirm mask65F9B4. Do not read frozen hunter
 * input or host OS keys while its update is gated. */
static bool ce_demo_skip_down(void) {
    uint32_t input=read32(MAIN+0x188c670),mask=0;
    if(!input || !invoke(0x65f9b4,0,0,0,0,&mask))return false;
    return (read32(input+0x6ba4)&mask)!=0;
}
static void ce_demo_camera_hook(Cpu *c) {
    Cpu *old=active_cpu;active_cpu=c;
    uint32_t camera=c->r[0],stack=camera+0x490;
    /* Keep the native event updater and preceding owners. This entry is
     * reached by21A90 independently of2225C's ACC/A98 early exits. Apply
     * our accepted event at this stage, not before normal/event control can
     * overwrite it. guest_call preserves the native updater's CPU result. */
    forward_shared(c,CE_HOST_INTRO_CAMERA,intro_camera_previous);
    uint32_t manager=read32(MAIN+0x184d750);
    if(ce.demo.scene==50 && (ce.demo.playing || ce.demo.waiting) &&
       (read8(ce.actor+0x1054)!=3 || read8(ce.actor+0x73e0)!=13 || read8(ce.actor+0x73e1)!=2))
        ce_demo_release(false);
    if(ce.demo.playing && !ce_demo_camera_owned())ce_demo_release(true);
    bool ours=ce.ready && private_actor(ce.actor) && manager && read32(manager+0x54)==camera;
    if(ce.ready && ce.demo.waiting && !ce_demo_event_observed) {
        ce_demo_event_observed=true;
        if(logger)logger("[Ceadeus] scene49 native event update camera=%08x current=%08x private=%u request=%u/%u phase=%u\n",
            camera,manager?read32(manager+0x54):0,(unsigned)private_actor(ce.actor),
            ce.category,ce.action,ce.gu.action.phase);
    }
    /* Source210FF34/quest1515 flag2A4 (scene 50) & quest12502 flag2B2 (scene 62):
     * both participants must have arrived in 3. Initial Area 3 spawn on 11499
     * retains pending area 3 at world+0x4a (same as camp initial spawn retains 0). */
    uint32_t movie_world=read32(MAIN+0x188ca48),movie_registry=read32(MAIN+0x1885b58),movie_hunter=0;
    if(ours && !ce.demo.playing && !ce.demo.waiting && !ce.demo.scene50_seen &&
       read8(ce.actor+0x1054)==3 && movie_world &&
       read8(movie_world+0x49)==3 &&
       (read8(movie_world+0x4a)==255 || (ce_is_goldbeard() && read8(movie_world+0x4a)==3)) &&
       read8(movie_world+0x4b)==255 && movie_registry &&
       invoke(0x276278,movie_registry,0,0,0,&movie_hunter) && movie_hunter &&
       read8(movie_hunter+0x1054)==3 && read32(camera+0x85c)==movie_hunter) {
        if(ce_demo_request(2)) {
            ce.demo.scene=50;ce.demo.clock=ce.demo.previous_clock=0;
            ce.demo.waiting=true;
            Cpu actor_cpu=*c;actor_cpu.r[0]=ce.actor;dispatch_hook(&actor_cpu);
        }
    }
    if(ours && ce.demo.waiting && ce.action_valid && ce.category==13 &&
       ce.action==(ce.demo.scene==50?2:0) && ce.gu.action.phase>=1) {
        uint32_t world=read32(MAIN+0x188ca48),registry=read32(MAIN+0x1885b58),hunter=0;
        /* Source210FF34 admits scene49 in camp. GU task entry6C0364
         * obtains pending area0 from3BD314/3AD988, retaining previousFF;
         * first placement6BF4 then binds/resets the camera6C08/6C10.
         * Unlike fortress's later area transition, it does NOT retire
         * pending toFF at6A067C. Keep rejecting a different pending area
         * and an unretired previous area; require the actual local follow. */
        bool local=registry && invoke(0x276278,registry,0,0,0,&hunter);
        unsigned area=ce.demo.scene==50?3:0;
        uint32_t mask=(world?1u:0u)|(world && read8(world+0x49)==area?2u:0u)|
            (world && (read8(world+0x4a)==255 || (area==0 && read8(world+0x4a)==0) ||
             (ce_is_goldbeard() && area==3 && read8(world+0x4a)==3))?4u:0u)|
            (world && read8(world+0x4b)==255?8u:0u)|
            (local?16u:0u)|(hunter?32u:0u)|(hunter && read8(hunter+0x1054)==area?64u:0u)|
            (hunter && read32(camera+0x85c)==hunter?128u:0u);
        if((!ce_demo_admission_logs || mask!=ce_demo_admission_mask) && ce_demo_admission_logs<16) {
            ce_demo_admission_mask=mask;ce_demo_admission_logs++;
            if(logger)logger("[Ceadeus] scene49 event-stage camera=%08x gate=%02x world=%u/%u/%u local=%08x follow=%08x\n",
                camera,mask,world?read8(world+0x49):256,world?read8(world+0x4a):256,
                world?read8(world+0x4b):256,hunter,read32(camera+0x85c));
        }
        if(mask==255) {
            if(!ce_demo_scratch)ce_demo_scratch=alloc_guest(64);
            if(ce_demo_scratch) {
                CeDemoPose pose;float record[16];ceadeus_demo_scene_sample(ce.demo.scene,0,&pose);ce_demo_record(&pose,record);
                memcpy((void *)(GB+ce_demo_scratch),record,64);
                uint32_t args[]={stack,ce_demo_scratch,0},result=0;float blend[]={1};
                if(guest_call(NULL,0x162a8,args,3,blend,1,&result) && result) {
                    ce.demo.waiting=false;ce.demo.playing=true;ce.demo.clock=ce.demo.previous_clock=0;
                    ce.demo.stack=stack;ce.demo.camera=camera;ce.demo.hunter=hunter;
                    ce.demo.level=read32(stack+0x39c);
                    ce.demo.skip_armed=false;
                    if(ce.demo.scene==50)ce.demo.scene50_seen=true;
                    if(logger)logger("[Ceadeus] scene49 camera accepted actor=%08x camera=%08x level=%u\n",
                        ce.actor,camera,ce.demo.level);
                }
            }
        }
    }
    bool consume=ours && ce.demo.playing && stack==ce.demo.stack && camera==ce.demo.camera;
    if(consume) {
        CeDemoPose pose;
        bool down=ce_demo_skip_down();
        bool skip=ce.demo.skip_armed && down;
        if(!down)ce.demo.skip_armed=true;
        if(skip || ceadeus_demo_scene_sample(ce.demo.scene,ce.demo.clock,&pose))ce_demo_release(true);
        else {
            float record[16];ce_demo_record(&pose,record);
            memcpy((void *)(GB+stack+0x110+64*ce.demo.level),record,64);
        }
    }
    bool advance=ours && ce.demo.playing && stack==ce.demo.stack && camera==ce.demo.camera;
    if(consume) {
        uint32_t result=0;
        ce_demo_applying=true;
        if(!invoke(0x149c0,stack,camera,0,0,&result)) {
            ce.gu.failed=1;ce_demo_release(true);advance=false;
        }
        ce_demo_applying=false;
    }
    /* Camera consumes this clock first. Advance exactly once per native
     * camera logic update, using its pause-aware engine time increment. */
    if(advance) {
        uint32_t core=read32(MAIN+0x2126764);
        ce.demo.previous_clock=ce.demo.clock;
        if(core)ce.demo.clock+=readf(core+104)*.5f;
    }
    ce_music_sync();
    active_cpu=old;
}
