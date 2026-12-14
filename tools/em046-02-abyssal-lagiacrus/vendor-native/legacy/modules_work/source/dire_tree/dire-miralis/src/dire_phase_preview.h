/* D005: separate test queues and original category5 controllers.
 * Staging is explicit test setup. GU owns animation root displacement and
 * scene queries; this adapter owns source mode/height/integrator semantics. */
#include <math.h>
#include "dire_preview_clips.h"
#include "dire_phase_queues.h"
#include "dire_phase.h"
static struct {
    unsigned index,keys,side,queue_kind,action,pending,generation,clip,blend;
    bool started,automatic,transitioning,finished,height_hold;
    uint8_t air_variant;
    float previous,anchor[3];
    DirePhase phase;
} preview;
static float preview_float(uint32_t a){float f;memcpy(&f,(void*)(GB+a),4);return f;}
static void preview_write(uint32_t a,float f){memcpy((void*)(GB+a),&f,4);}
static const unsigned *preview_queue(unsigned *count) {
    if(preview.queue_kind==2){*count=sizeof dire_unclassified_queue/sizeof *dire_unclassified_queue;return dire_unclassified_queue;}
    if(preview.side){*count=sizeof dire_water_queue/sizeof *dire_water_queue;return dire_water_queue;}
    *count=sizeof dire_land_queue/sizeof *dire_land_queue;return dire_land_queue;
}
static const DirePreviewClip *preview_clip(unsigned logical) {
    for(unsigned i=0;i<DIRE_PREVIEW_COUNT;i++)if(dire_preview_clips[i].logical==logical)return dire_preview_clips+i;
    return NULL;
}
static void preview_reset(void) {
    memset(&preview,0,sizeof preview);preview.automatic=true;
    memcpy(preview.anchor,dire_points[10],12);preview.pending=~0u;
}
static unsigned preview_keys(void) {
    DWORD pid=0;HWND window=GetForegroundWindow();
    if(!window || !GetWindowThreadProcessId(window,&pid) || pid!=GetCurrentProcessId() ||
       !(GetAsyncKeyState(VK_CONTROL)&0x8000))return 0;
    /* PageUp/PageDown already control the hunter's swim height. */
    const int keys[]={VK_LEFT,VK_RIGHT,VK_HOME,VK_END,VK_F5,VK_F6,VK_F1,VK_F2,VK_F3};unsigned bits=0;
    for(unsigned i=0;i<sizeof keys/sizeof keys[0];i++)if(GetAsyncKeyState(keys[i])&0x8000)bits|=1u<<i;
    return bits;
}
static void preview_title(void) {
    DWORD pid=0;HWND window=GetForegroundWindow();
    if(!window || !GetWindowThreadProcessId(window,&pid) || pid!=GetCurrentProcessId())return;
    unsigned count=0;preview_queue(&count);char text[180];
    wsprintfA(text,"MHGU - Dire Miralis D005-r2 | %s | %u/%u clip %03u | Auto %s",
        preview.transitioning?(preview.action<2?"WATER -> LAND":"LAND -> WATER"):
        preview.queue_kind==2?"UNCLASSIFIED":preview.side?"WATER":"LAND",
        preview.index+1,count,preview.clip,preview.automatic?"ON":"OFF");
    SetWindowTextA(window,text);
}
static bool preview_mode(unsigned mode) {
    uint32_t r=0;float y=preview.phase.y;
    if(preview.phase.mode!=mode){
        if(mode==0 || (mode==2 && preview.phase.flag_2c6))y=preview.phase.surface;
    }
    if(!invoke(0xbc8b0,dm.actor,mode,0,0,&r))return dmcap_false(__FILE__,__func__,__LINE__);
    /* GU mode2 performs an air-state side effect. Its Y mutation does not
     * replace source25AC54C's explicit flag2C6 rule. */
    /* Source25AC4CC writes ED=0 for these ordinary mode requests. ED is
     * the special FE/FF air variant, not the previous EC mode. */
    preview.air_variant=0;preview.phase.mode=(uint8_t)mode;preview.phase.y=y;
    preview_write(dm.record+0x44,y);return true;
}
static bool preview_model_play(unsigned logical,unsigned blend) {
    if(!preview_clip(logical))return dmcap_false(__FILE__,__func__,__LINE__);
    /* GU flag1 keeps the root in the skeletal pose without consuming it as
     * world motion. A fixed anchor alone still lets 954A68 displace the model
     * between dispatch and rendering. Phase chains retain native root motion. */
    uint32_t args[]={dm.actor,0,logical,preview.transitioning?0:1},r=0;float fp[]={(float)blend,0,1};
    if(!call(0x954640,args,4,fp,3,&r))return dmcap_false(__FILE__,__func__,__LINE__);
    preview.previous=0;preview.clip=logical;preview.blend=blend;preview.started=true;preview.generation++;
    preview_title();
    if(host_log)host_log("[DireMiralisPreview] D005-r2 side=%s catalogue=%u phase=%u/%u clip=%u auto=%u\n",
        preview.side?"water":"land",preview.queue_kind,preview.transitioning?preview.action:99,
        preview.transitioning?preview.phase.phase:0,logical,preview.automatic);
    return true;
}
static bool preview_place(unsigned point,unsigned mode) {
    memcpy(preview.anchor,dire_points[point],12);
    memcpy((void*)(GB+dm.record+0x40),preview.anchor,12);
    memcpy((void*)(GB+dm.actor+0x40),preview.anchor,12);
    preview.phase.y=preview.phase.surface=preview.anchor[1];
    preview.phase.flag_2c6=0;
    if(!preview_mode(mode))return dmcap_false(__FILE__,__func__,__LINE__);
    for(unsigned off=0x50;off<=0x5c;off+=4)put32(dm.record+off,off==0x54?0x8000:0);
    return true;
}
static bool preview_select(unsigned side,unsigned catalogue) {
    preview.side=side;preview.queue_kind=catalogue;preview.index=0;
    preview.started=false;preview.transitioning=false;preview.finished=false;
    preview.phase=(DirePhase){0};preview.air_variant=0;
    return preview_place(side?0:10,side?2:0);
}
static bool preview_begin_phase(unsigned action) {
    preview.transitioning=true;preview.finished=false;preview.action=action;
    preview.pending=~0u;preview.started=false;preview.height_hold=false;
    preview.phase=(DirePhase){0};preview.air_variant=0;
    /* Test setup uses source shoreline points. It deliberately omits the
     * original EMC approach/turn selection, which is not implemented here. */
    unsigned point=action==0?1:7;
    if(!preview_place(point,action==0?2:0))return dmcap_false(__FILE__,__func__,__LINE__);
    const float *from=action==0?dire_points[2]:dire_points[7];
    const float *to=action==0?dire_points[1]:dire_points[6];
    float angle=atan2f(to[0]-from[0],to[2]-from[2]);
    put32(dm.record+0x54,(uint16_t)(int)(angle*(65536.f/6.283185307179586f)));
    if(host_log)host_log("[DireMiralisPreview] phase test staging point=%u; original approach/turn not enabled\n",point);
    return true;
}
static bool preview_service(void *context,unsigned service,unsigned a,unsigned b,unsigned c,unsigned d,
                            float x,float y,unsigned *r,float *f) {
    (void)context;(void)c;(void)d;(void)y;*r=0;*f=0;
    switch(service) {
    case DM_SUPPRESS_REACTION:return invoke(0x7fcbc,dm.actor,0,0,0,r);
    case DM_HOLD_TRANSLATION:
        /* Source25BA88C sets2C1; consumer25AD4C8 skips the wall/movement
         * solver. GU A62F0's918 has this same gate. Clearing velocities alone
         * leaves A71AC free to push the root against the shoreline. */
        *(uint8_t*)(GB+dm.record+0x918)=1;
        return invoke(0x7bdd4,dm.actor,0,0,0,r);
    case DM_SLOPE_HOLD:return true; /* Isolated BE010 hook, same interval. */
    case DM_HOLD_HEIGHT:preview.height_hold=true;return true;
    case DM_MODE:return preview_mode(a);
    case DM_LIFT:
        if(preview.phase.mode==0 || preview.phase.mode==3)
            preview.phase.y+=x*preview_float(dm.record+0x1ac)*preview_float(dm.record+0x1b0);
        return preview_mode(1);
    case DM_PLAY:case DM_PLAY_DEFAULT:return preview_model_play(a,b);
    case DM_DONE:*r=(u8(dm.actor+0x4b6)&4)!=0;return true;
    case DM_FRAME: {
        float frame=preview_float(dm.actor+0x500);
        *r=a==0?(preview.previous<x && x<=frame):a==1?(frame>=x):(frame<x);return true;
    }
    case DM_READY:
        /* Explicit manual-test input. The original record+FF producer and
         * natural approach completion remain outside this preview. */
        *r=1;return true;
    case DM_REQUEST:
        if(a!=5 || (b!=1 && b!=3))return dmcap_false(__FILE__,__func__,__LINE__);
        preview.pending=b;return true;
    case DM_RATE:*f=2.f*preview_float(dm.actor+0x50c);return true;
    case DM_INTEGRATE:
        /* Source25BDC5C tick*.5. DM_RATE already returns2*animation rate;
         * do not multiply the resulting displacement by another tick. */
        preview.phase.y+=preview.phase.velocity[1]*x*(preview_float(dm.actor+0x1c)*.5f);return true;
    case DM_FINISH_LAND:case DM_FINISH_WATER:
        preview.finished=true;return preview_mode(service==DM_FINISH_LAND?0:2);
    default:return dmcap_false(__FILE__,__func__,__LINE__);
    }
}
static void phase_preview_floor(void) {
    if(!preview.started)return;
    if(!preview.transitioning) {
        memcpy((void*)(GB+dm.record+0x40),preview.anchor,12);return;
    }
    if(preview.height_hold)return;
    /* Native BDF1C floor and secondary height queries have run before BF340.
     * The scoped181F40 collector rejects raw SBC water category4 for both.
     * Source metadata75+78/+7C are both0 (not Abyssal's360 clearance).
     * Native query hit/height: source12C/130 -> GU5B0/5B4;
     * source170/174 -> GU944/980. No water-plane=0 substitution. */
    float y=preview_float(dm.record+0x44),ground=preview_float(dm.record+0x5b4);
    unsigned mode=preview.phase.mode;
    if(mode==0 || mode==3 || mode==4)y=ground;
    else {
        if(mode==2 && preview.phase.flag_2c6)y=ground;
        if(mode==1 && u8(dm.record+0x944)) {
            float ceiling=preview_float(dm.record+0x980);
            if(preview.air_variant==2 || y>=ceiling)y=ceiling;
        }
        if(y<=ground)y=ground;
    }
    preview_write(dm.record+0x44,y);preview.phase.y=y;preview.phase.surface=ground;
    if(preview.finished) {
        /* Capture after this update's scene query and source floor rule,
         * never the pre-collision position seen by the action dispatch. */
        preview.side=preview.action<2?0:1;preview.queue_kind=0;preview.index=0;
        preview.transitioning=false;preview.started=false;
        memcpy(preview.anchor,(void*)(GB+dm.record+0x40),12);
        preview_title();
    }
}
static bool preview_play(void) {
    unsigned count=0;const unsigned *queue=preview_queue(&count);
    preview.phase.y=preview.anchor[1];preview.phase.surface=preview.anchor[1];
    if(!preview_mode(preview.side?2:0))return dmcap_false(__FILE__,__func__,__LINE__);
    return preview_model_play(queue[preview.index%count],0);
}
static void preview_dispatch(void) {
    unsigned keys=preview_keys(),pressed=keys&~preview.keys;preview.keys=keys;
    unsigned r=0;bool restart=false;
    if(!invoke(0x7e084,dm.actor,0,0,0,&r) || !invoke(0x7fcbc,dm.actor,0,0,0,&r) ||
       !invoke(0x7bdd4,dm.actor,0,0,0,&r)){block();return;}
    /* Source2C1 is per-update, not a latch. Action2 enables its gate only
     * from frame280; the other three source handlers request it every tick. */
    *(uint8_t*)(GB+dm.record+0x918)=0;
    if(pressed&64){if(!preview_select(0,0)){block();return;}}
    if(pressed&128){if(!preview_select(1,0)){block();return;}}
    if(pressed&256){if(!preview_select(preview.side,2)){block();return;}}
    if(pressed&8){preview.automatic=!preview.automatic;preview_title();}
    if((pressed&16) && !preview.transitioning){if(!preview_begin_phase(0)){block();return;}}
    if((pressed&32) && !preview.transitioning){if(!preview_begin_phase(2)){block();return;}}
    if(preview.transitioning) {
        if((pressed&4) && !preview_begin_phase(preview.action<2?0:2)){block();return;}
        preview.phase.y=preview_float(dm.record+0x44);
        if(read32(dm.record+0x5b0)==1)preview.phase.surface=preview_float(dm.record+0x5b4);
        preview.height_hold=false;unsigned generation=preview.generation;
        float frame=preview_float(dm.actor+0x500);
        if(!dire_phase_step(&preview.phase,preview.action,preview_service,NULL)){block();return;}
        preview_write(dm.record+0x44,preview.phase.y);
        if(generation==preview.generation)preview.previous=frame;
        if(preview.pending!=~0u){preview.action=preview.pending;preview.pending=~0u;preview.phase.phase=0;}
        return;
    }
    *(uint8_t*)(GB+dm.record+0x918)=1;
    unsigned count=0;preview_queue(&count);
    if(pressed&1){preview.index=(preview.index+count-1)%count;restart=true;}
    if(pressed&2){preview.index=(preview.index+1)%count;restart=true;}
    if(pressed&4)restart=true;
    memcpy((void*)(GB+dm.record+0x40),preview.anchor,12);
    memcpy((void*)(GB+dm.actor+0x40),preview.anchor,12);
    if(!preview.started || restart){if(!preview_play())block();return;}
    float frame=preview_float(dm.actor+0x500);const DirePreviewClip *clip=preview_clip(preview.clip);
    bool ended=(u8(dm.actor+0x4b6)&4)!=0 || frame>=(float)(clip->frames-1) || frame<preview.previous;
    preview.previous=frame;
    if(preview.automatic && ended){preview.index=(preview.index+1)%count;if(!preview_play())block();}
}
