/* M001 same-actor land -> normal3U entry -> accepted em069 water executor.
 * Source JP96 24229F0 /24236F8; half-HP trigger/protection are quest policy.
 * No replacement actor, resurrection, timer teleport or permanent guard bit. */
#include "tainted_geometry.h"
#include "mixed_resources.h"
#include "mixed_entry_pose.h"
#define MIXED_RESOURCE_COUNT (sizeof mixed_resources/sizeof mixed_resources[0])
#ifndef MIXED_TEST_START_HP_PERCENT
#define MIXED_TEST_START_HP_PERCENT 100
#endif
enum MixedPhase { MX_LAND,MX_PENDING,MX_APPROACH,MX_PREPARE,MX_AIR,MX_IMPACT,MX_FOLLOW,MX_HANDOFF,MX_WATER,MX_FAILED };
static struct {
    uint32_t actor,record,resources[MIXED_RESOURCE_COUNT],splash;
    enum MixedPhase phase;
    int32_t max_hp;
    bool initialized,loaded,owned_request,finishing_existing,cut,recentering;
    bool driving_ground,ground_done;
    unsigned route_step;
    float velocity[3],safe[3];
    unsigned blocked_hits,blocked_hp,blocked_reactions;
    float combat_targets[2][4];
} mx;
static uint32_t mixed_damage_previous;
static void (*mixed_runtime_dispatch)(Cpu*);
static unsigned mixed_cut_state(uint32_t rec){ return ab_current_qid()==11582u ? (u16(rec+948)&1u) : (unsigned)(rec==mx.record && mx.cut); }
static void mixed_apply_parts(uint32_t a) {
    uint32_t rec=read32(a+RECORD);
    if(rec)memcpy((void*)(GB+a+VIS),water_abyssal_visible[part_visibility_index(rec)],sizeof water_abyssal_visible[0]);
}
static bool mixed_is_a033(void){ return ab_current_qid()==11582u; }
static bool mixed_is_f001(void){ return ab_current_qid()==11503u; }
static bool mixed_water(void){ return mixed_is_a033() || (mixed_is_f001() && mx.phase==MX_WATER); }
static bool mixed_protected(uint32_t a) {
    return a==mx.actor && mx.phase>=MX_PENDING && mx.phase<MX_WATER;
}
static void mixed_log(const char *why) {
    if(log_line)log_line("[MixedEntry] %s phase=%u actor=%08x hp=%d/%d mode=%u action=%u/%u clip=%u frame=%.2f xyz=(%.2f,%.2f,%.2f) blocked=%u/%u/%u\n",
        why,mx.phase,mx.actor,(int32_t)u32(mx.record+0x370),mx.max_hp,u8(mx.record+442),
        u8(mx.actor+0x73e0),u8(mx.actor+0x73e1),u16(mx.actor+0x4b4),f32(mx.actor+0x500),
        f32(mx.record+64),f32(mx.record+68),f32(mx.record+72),mx.blocked_hits,mx.blocked_hp,mx.blocked_reactions);
}
static void mixed_failed(const char *why){mx.phase=MX_FAILED;mixed_log(why);}
static void mixed_latch(uint32_t a) {
    if(a!=mx.actor || !mx.initialized || mx.phase!=MX_LAND || !mx.loaded)return;
    int32_t hp=(int32_t)u32(mx.record+0x370);
    if(hp>0 && (int64_t)hp*2<mx.max_hp) {
        mx.phase=MX_PENDING;mixed_log("half HP crossed; protection begins immediately");
    }
}
static bool mixed_load(void) {
    uint32_t manager=read32(MAIN+0x2126a64),r=0;
    /* Like the existing native archive bootstrap and water FX loader, own
     * each asynchronous request until its actual completion flag is set.
     * Dispatch can also be reached inside a guest bridge: defer that call,
     * rather than permanently marking this actor's preload as failed. */
    if(!manager || in_call)return false;
    bool ready=true;
    for(unsigned i=0;i<MIXED_RESOURCE_COUNT;i++) {
        if(!mx.resources[i]) {
            const char *name=mixed_resources[i].name;
            memcpy((void*)(GB+effect_scratch+256),name,strlen(name)+1);
            if(!native_virtual(manager,48,MAIN+mixed_resources[i].dti,effect_scratch+256,2,&r) || !r)return false;
            mx.resources[i]=r;
            if(log_line)log_line("[MixedEntry] preload index=%u name=%s resource=%08x flags=%08x\n",i,name,r,u32(r+0x50));
        }
        uint32_t flags=u32(mx.resources[i]+0x50);
        if(!(flags&1) || (flags&16))ready=false;
    }
    if(!mx.splash) {
        const char *name="water\\handoff\\splashbank";
        memcpy((void*)(GB+effect_scratch+256),name,strlen(name)+1);
        if(!native_virtual(manager,48,MAIN+0x1889fdc,effect_scratch+256,2,&r) || !r)return false;
        mx.splash=r;
        if(log_line)log_line("[MixedEntry] preload splash resource=%08x flags=%08x\n",r,u32(r+0x50));
    }
    uint32_t flags=u32(mx.splash+0x50);
    if(!ready || !(flags&1) || (flags&16))return false;
    const unsigned clips[]={62,65,63,66,50,77,100,101,102,103,104,108,111,112};
    for(unsigned i=0;i<sizeof clips/sizeof clips[0];i++)
        if(!invoke(0xb49e54,mx.resources[1],clips[i],0,0,&r) || !r)return false;
    return true;
}
static bool mixed_request(unsigned category,unsigned action) {
    uint32_t result=0,args[]={mx.actor,category,action,1,0};
    mx.owned_request=true;bool ok=call(0x76154,args,5,NULL,0,&result);mx.owned_request=false;
    return ok;
}
static void mixed_setup(uint32_t a) {
    if(mx.actor==a && mx.loaded)return;
    uint32_t rec=read32(a+RECORD);
    if(!rec || (int32_t)u32(rec+0x374)<=0 || !u8(a+0x7652))return;
    *(uint8_t*)(GB+a+0xb5f5)=0;
    if(mx.actor!=a || !mx.initialized) {
        memset(&mx,0,sizeof mx);mx.actor=a;mx.record=rec;mx.max_hp=(int32_t)u32(rec+0x374);
        mx.initialized=true;ab.actor=a;ab.record=rec;electrical_material_reset();
        memcpy(mx.safe,(void*)(GB+rec+64),12);
        mixed_log("preloading entry context; native land update retained until ready");
    }
    mx.loaded=mixed_load();
    if(mx.loaded) {
        /* Test shortcut only after entry resources are ready. Never heal a
         * monster already below this value, or change its maximum HP. */
        int32_t start=(int32_t)((int64_t)mx.max_hp*MIXED_TEST_START_HP_PERCENT/100);
        if((int32_t)u32(rec+0x370)>start) {
            uint32_t r=0;invoke(0x9a764,a,(uint32_t)start,0,0,&r);
        }
        mixed_log("resources preloaded; configured test HP ready; entry below half HP");
    }
}
static bool mixed_rebind(void) {
    uint32_t r=0,a=mx.actor;
    float land_pose[37][12],source_pose[37][12];
    uint32_t bones=read32(a+0x494);
    for(unsigned i=0;i<37;i++)memcpy(land_pose[i],(void*)(GB+bones+i*0xa0+0x60),48);
    mixed_entry_convert_pose(source_pose,land_pose);
    persistent_electric_stop();black_fx_stop();clear_attack();invoke(0x7bdd4,a,0,0,0,&r);
    for(unsigned i=0;i<MIXED_RESOURCE_COUNT;i++) {
        if(!mixed_resources[i].setter)continue;
        uint32_t old=read32(a+mixed_resources[i].field);
        bool motion=mixed_resources[i].setter==0x957400;
        unsigned bank=motion?(mixed_resources[i].field-0xf04)/4:0;
        if(!invoke(mixed_resources[i].setter,a,mx.resources[i],bank,0,&r))return false;
        /* Model/motion setters release their previous resource themselves;
         *7051C's other callbacks assume first bind, so release that old ref. */
        if(i!=0 && !motion && old)invoke(0x887660,old,0,0,0,&r);
    }
    uint32_t oldbase=read32(a+0x75e8),oldtune=read32(a+0x75ec);
    if(!invoke(0x70a1c,a,mx.resources[5],mx.resources[6],0,&r))return false;
    if(oldbase)invoke(0x887660,oldbase,0,0,0,&r);
    if(oldtune)invoke(0x887660,oldtune,0,0,0,&r);
    /*7109C/826B4 establish that the real parsed EMC groups start at+68.
     * Set only the resource root now; source_natural_begin installs0/14
     * after66 finishes, without running the donor's root initialiser. */
    put32(a+0x72f4,mx.resources[8]+0x68);
    *(uint8_t*)(GB+a+0x734c)=0;
    memcpy((void*)(GB+a+VIS),water_abyssal_visible[part_visibility_index(mx.record)],sizeof water_abyssal_visible[0]);
    electrical_material_reset();
    bones=read32(a+0x494);
    for(unsigned i=0;i<37;i++)memcpy((void*)(GB+bones+i*0xa0+0x60),source_pose[i],48);
    if(log_line)log_line("[MixedEntry] water model bound model=%08x materials=%u body=%08x camera=%08x shell00=%08x shell01=%08x\n",
        u32(a+0xf0),u32(a+0xfc),u32(a+0x75cc),u32(a+0x75d0),mx.resources[13],mx.resources[14]);
    return true;
}
static void mixed_shell_bind(Cpu *c) {
    if(!mixed_is_f001()){original(c,MAIN+0x4a1c84u);return;}
    /* Native48C4F0 keeps its request in r6 through the4A1C84 bind call,
     * before constructor virtual13C receives that request. Change only this
     * actor's new water shell resource; global class slots remain land-owned.
     * The native setter retains the replacement and releases its predecessor. */
    uint32_t request=c->r[6];
    if(mixed_water() && c->r[14]==MAIN+0x48c630 && span(request,48) &&
       u32(request+12)==mx.actor && private_actor(mx.actor)) {
        unsigned kind=u32(request+4);
        if(kind==230 || kind==231) {
            c->r[1]=mx.resources[13+kind-230];
            static unsigned logged;
            if(log_line && logged++<8)log_line("[MixedEntry] water shell bind class=%u variant=%u resource=%08x\n",kind,u32(request+8),c->r[1]);
        }
    }
    original(c,MAIN+0x4a1c84);
}
static bool mixed_land_point(float x,float y,float z) {
    return isfinite(tainted_ground(x,y,z).land);
}
static bool mixed_land_charge_safe(void) {
    /* Only a decision-time corridor test. Keep78B88/78C34 root movement
     * and native scene collision; do not relocate either combatant. Use
     * the real moving wall sphere420, not the1800 spawn footprint. */
    float x=f32(mx.record+64),y=f32(mx.record+68),z=f32(mx.record+72);
    float dx=f32(mx.record+0x1d0)-x,dz=f32(mx.record+0x1d8)-z;
    float length=sqrtf(dx*dx+dz*dz);
    if(length<1.f)return false;
    float radius=420.f*f32(mx.record+428)*f32(mx.record+432);
    float sx=-dz/length*radius,sz=dx/length*radius;
    unsigned steps=(unsigned)ceilf(length/128.f);
    for(unsigned i=0;i<=steps;i++) {
        float t=(float)i/(float)steps,px=x+dx*t,pz=z+dz*t;
        if(!mixed_land_point(px,y,pz) || !mixed_land_point(px+sx,y,pz+sz) ||
           !mixed_land_point(px-sx,y,pz-sz))return false;
    }
    return true;
}
static void mixed_shore_contact(void) {
    uint32_t rec=mx.record;
    float x=f32(rec+64),y=f32(rec+68),z=f32(rec+72);
    if(mixed_land_point(x,y,z))memcpy(mx.safe,(void*)(GB+rec+64),12);
    else {
        /* Phase-owned coast contact. Retain native wall/ground solving;
         * reject only this update's land-to-bed crossing, never warp to spawn. */
        memcpy((void*)(GB+rec+64),mx.safe,12);
    }
}
static bool mixed_complete(void) {
    uint32_t r=0;return invoke(0xb0a84,mx.actor,0,0,0,&r) && r;
}
static bool mixed_entry_play(unsigned clip,unsigned flags,float blend) {
    /* Native playback must use the same existing actor/record as the source
     * transition. The water adapter's play_at also increments diagnostics. */
    return play(clip,flags,blend);
}
static void mixed_target(void) {
    float target[4]={0,0,mx.route_step?2450.f:4000.f,0};
    TaintedGround ground=tainted_ground(target[0],0,target[2]);target[1]=ground.land;
    /* Last turn faces the checked land/water boundary, without walking into
     * it. Keep the actual X so the original jump travels toward -Z. */
    if(mx.route_step==2){target[0]=f32(mx.record+64);target[1]=f32(mx.record+68);target[2]=2000.f;}
    memcpy((void*)(GB+mx.record+464),target,16);
    memcpy((void*)(GB+mx.record+480),target,16);
}
static bool mixed_ground_tick(Cpu *c) {
    mx.ground_done=false;mx.driving_ground=true;c->r[0]=mx.actor;
    original(c,MAIN+0xeabc48);mx.driving_ground=false;
    return mx.ground_done;
}
static bool mixed_near_land_edge(void) {
    /* Reuse the checked model spawn footprint and actual dry-land classes.
     * This is the private quest's positioning policy, not3U source AI. */
    float x=f32(mx.record+64),y=f32(mx.record+68),z=f32(mx.record+72);
    return !mixed_land_point(x+1800,y,z) || !mixed_land_point(x-1800,y,z) ||
           !mixed_land_point(x,y,z+1800) || !mixed_land_point(x,y,z-1800);
}
static void mixed_recenter_release(void) {
    /* The waypoint temporarily replaces native target slots0 and1. Restore
     * their combat snapshots, then refresh their existing native identities;
     * never resume a selected attack with the centre waypoint as its aim. */
    memcpy((void*)(GB+mx.record+0x1d0),mx.combat_targets,sizeof mx.combat_targets);
    mx.recentering=false;
    uint32_t r=0;
    invoke(0xc46c8,mx.actor,0,0,0,&r);
    invoke(0xc46c8,mx.actor,0,1,0,&r);
    if(log_line)log_line("[MixedLandTarget] recenter released target0=(%.1f,%.1f,%.1f) target1=(%.1f,%.1f,%.1f)\n",
        f32(mx.record+0x1d0),f32(mx.record+0x1d4),f32(mx.record+0x1d8),
        f32(mx.record+0x1e0),f32(mx.record+0x1e4),f32(mx.record+0x1e8));
}
static void mixed_recenter_dispatch(Cpu *c) {
    unsigned category=u8(mx.actor+0x73e0),action=u8(mx.actor+0x73e1);
    /* Land reactions and native state changes may interrupt this route.
     * Their controllers do not produce the turn/walk completion event.
     * Release only the positioning policy, retaining the native reaction. */
    if(category!=2 || (action!=0 && action!=1)) {
        mixed_recenter_release();mixed_log("land recenter interrupted; native controller resumes");
        original(c,MAIN+0xeabc48);return;
    }
    mx.route_step=0;mixed_target();
    if(mixed_ground_tick(c)) {
        if(action==1)mixed_request(2,0);
        else {mixed_recenter_release();mixed_request(0,4);mixed_log("land recenter complete; native AI resumes");}
    }
}
static void mixed_splash(void) {
    /* cEffect requests use a PEL-bank handle, not the rProofEffectList
     * resource pointer. Register through the same native service as70D80. */
    uint32_t bank=0,r=0;
    /*53B500 receives the bank registered on the actor by the native PEL
     * binder. The dedicated three-entry bank is registered once below. */
    uint32_t manager=read32(MAIN+0x188a0d4);
    if(!manager || !invoke(0x3268d8,manager,mx.splash,0,0,&bank) || !bank) {
        mixed_log("splash bank registration unavailable");return;
    }
    float pos[3]={f32(mx.record+64),TAINTED_SURFACE_Y,f32(mx.record+72)};
    for(unsigned i=0;i<3;i++) {
        uint32_t request=effect_scratch;
        if(!invoke(0x40b10,request,0,0,0,&r))continue;
        invoke(0x6be88,mx.actor,0,0,0,&r);put32(request+208,r);
        put32(request+28,u32(request+28)|3u);memcpy((void*)(GB+request+192),pos,12);
        put32(request+20,u32(request+20)|0x40000000u);
        float scale=i?1.f:1.5f; /* Actual source1003C304/1003C318. */
        for(unsigned j=0;j<3;j++)memcpy((void*)(GB+request+64+4*j),&scale,4);
        uint32_t args[]={mx.actor,bank,2,i,request,read32(mx.actor+0xb628)};
        call(0x53b500,args,6,NULL,0,&r);invoke(0x40b50,request,0,0,0,&r);
        if(i==1)pos[1]-=75.f; /* Actual source1003C3E8; earlier notes said400. */
    }
    invoke(0x326c78,manager,bank,0,0,&r);
}
static void mixed_transition(Cpu *c) {
    uint32_t a=mx.actor,rec=mx.record,r=0;float dt=f32(a+28)*.5f;
    if(!(dt>0)){c->r[0]=0;return;}
    if(mx.phase==MX_PENDING) {
        mx.recentering=false;
        /* Complete the running action/reaction; new hits cannot restart it. */
        if(u8(a+0x73e0)>2 && !mixed_complete()) {
            /* Allow the existing reaction's own recovery requests. Incoming
             * damage remains blocked, so no new reaction can replace it. */
            mx.finishing_existing=true;original(c,MAIN+0xeabc48);mx.finishing_existing=false;return;
        }
        mx.phase=MX_APPROACH;mx.route_step=0;clear_attack();mixed_target();
        mixed_request(2,1);mixed_log("protected route: turn toward interior");
    }
    if(mx.phase==MX_APPROACH) {
        mixed_target();unsigned action=u8(a+0x73e1);
        bool done=mixed_ground_tick(c);clear_attack();
        if(done) {
            if(action!=1) {
                mx.route_step++;mixed_target();mixed_request(2,1);
                mixed_log(mx.route_step==1?"interior reached; turn toward shore":"shore reached; turn toward water");
            } else if(mx.route_step<2) {
                /* Keep source2/0: GU EA4164(actor,0) uses zero stop
                 * offset.2/22 selects the combat spacing variant. */
                mixed_request(2,0);mixed_log("turn controller complete; waypoint walk begins");
            } else {
                mx.phase=MX_PREPARE;
                if(!mixed_rebind()){mixed_failed("native resource handoff failed; protection released");return;}
                mixed_request(5,16);invoke(0xbc8b0,a,0,0,0,&r);
                if(!mixed_entry_play(62,1,10)){mixed_failed("entry62 failed; protection released");return;}
                mixed_log("3U normal entry62 starts");return;
            }
        }
        return;
    }
    if(mx.phase==MX_PREPARE && mixed_complete()) {
        invoke(0xbc8b0,a,1,0,0,&r);
        float y=f32(rec+68)+290.f*f32(rec+428)*f32(rec+432);
        memcpy((void*)(GB+rec+68),&y,4);
        /* Existing clock-correspondence execution proves source2AC -> GU50C.
         * The installed65 rate, including native status multipliers, owns it. */
        invoke(0x7bdd4,a,0,0,0,&r);mixed_entry_play(65,0,0);
        float rate=f32(a+0x50c);
        mx.velocity[0]=0;mx.velocity[1]=35.f*(2.f*rate);mx.velocity[2]=-40.f*(2.f*rate);
        /* Source2422B94 already integrates its first airborne interval in
         * the takeoff update, before the next phase2 dispatch. */
        mx.phase=MX_AIR;mixed_log("takeoff65; source gravity-5.5");
    }
    if(mx.phase==MX_AIR) {
        float p[3];memcpy(p,(void*)(GB+rec+64),12);
        for(unsigned i=0;i<3;i++)p[i]+=mx.velocity[i]*dt;
        mx.velocity[1]-=5.5f*dt;
        memcpy((void*)(GB+rec+64),p,12);
        TaintedGround q=tainted_ground(p[0],p[1],p[2]);
        if(isfinite(q.water) && !isfinite(q.land) && p[1]<=q.water) {
            p[1]=q.water;memcpy((void*)(GB+rec+64),p,12);
            invoke(0x7bdd4,a,0,0,0,&r);mixed_request(5,26);
            mixed_entry_play(63,1,4);mx.phase=MX_IMPACT;mixed_splash();mixed_log("surface contact; impact63");
        }
    } else if(mx.phase==MX_IMPACT && mixed_complete()) {
        invoke(0xbc8b0,a,2,0,0,&r);mixed_entry_play(66,0,0);
        float depth=TAINTED_SURFACE_Y-500.f*f32(rec+428)*f32(rec+432);
        if(f32(rec+68)>depth)memcpy((void*)(GB+rec+68),&depth,4);
        mx.phase=MX_FOLLOW;mixed_log("mode2; protected follow-through66");
    } else if(mx.phase==MX_FOLLOW && mixed_complete()) {
        mx.phase=MX_HANDOFF;
        mx.owned_request=true;bool ready=initialize(a);mx.owned_request=false;
        if(ready) {mx.phase=MX_WATER;mixed_log("source root0/14 ready; protection fully released");}
        else mixed_failed("water executor handoff failed; protection released");
    }
    c->r[0]=0;
}
static void mixed_dispatch_hook(Cpu *c) {
    if(mixed_is_a033()){dispatch_hook(c);return;}
    if(!private_actor(c->r[0]) || mixed_water()){dispatch_hook(c);return;}
    Cpu *old=active_cpu;active_cpu=c;mixed_setup(c->r[0]);mixed_latch(c->r[0]);
    if(mx.phase==MX_FAILED)c->r[0]=0;
    else if(mx.phase>=MX_PENDING)mixed_transition(c);
    else if(mx.recentering)mixed_recenter_dispatch(c);
    else original(c,MAIN+0xeabc48);
    active_cpu=old;
}
static void mixed_frame_hook(Cpu *c) {
    if(mixed_is_a033()){frame_hook(c);return;}
    if(!private_actor(c->r[0]) || mixed_water()){frame_hook(c);return;}
    uint32_t a=c->r[0];
    if(mx.phase<=MX_APPROACH)original(c,MAIN+0xeabde4);
    Cpu *old=active_cpu;active_cpu=c;
    if(a==mx.actor && mx.initialized) {
        electrical_material_tick(f32(a+28),true);
        persistent_electric_tick(f32(a+28)*.5f,(int32_t)u32(mx.record+0x370)>0);
        mixed_apply_parts(a);
    }
    active_cpu=old;c->r[0]=0;
}
static void mixed_floor_hook(Cpu *c) {
    if(mixed_is_a033()){floor_hook(c);return;}
    if(!private_actor(c->r[0])){floor_hook(c);return;}
    if(mixed_water() || mx.phase==MX_FOLLOW) {
        uint32_t rec=mx.record;
        if(u8(rec+442)==2 && !u8(rec+1468)) {
            TaintedGround q=tainted_ground(f32(rec+64),f32(rec+68),f32(rec+72));
            /* BDF1C's GU land query can return the water polygon. Reuse
             * r45's source collision classes for the actual seabed; keep
             * native wall solving and the source360*scale floor response. */
            if(isfinite(q.bed)) {
                put32(rec+1456,1);
                memcpy((void*)(GB+rec+1460),&q.bed,4);
            }
            /* Source25AD95C calls the surface bound before the seabed
             * bound. M001's requested deeper-combat policy increases only
             * the combat clearance150->400; entry66 retains source150.
             * The source360 seabed response below still takes precedence
             * where the water is too shallow for the requested depth. */
            float surface=isfinite(q.water)?q.water:TAINTED_SURFACE_Y;
            float clearance=mixed_water()?400.f:150.f;
            float upper=surface-clearance*f32(rec+428)*f32(rec+432);
            if(f32(rec+68)>upper)memcpy((void*)(GB+rec+68),&upper,4);
        }
        floor_hook(c);return;
    }
    if(mx.phase<=MX_APPROACH){original(c,MAIN+0xbf340);if(mx.initialized)mixed_shore_contact();}
    else c->r[0]=0;
}
static void mixed_damage(Cpu *c) {
    if(!mixed_is_f001()){ if(mixed_damage_previous && !mg001_is_interp_stub(mixed_damage_previous, MAIN+0x97ddcu)){c->pc=mixed_damage_previous;mixed_runtime_dispatch(c);} else original(c,MAIN+0x97ddcu); return; }
    uint32_t a=c->r[0];mixed_latch(a);
    if(mixed_protected(a)){mx.blocked_hits++;c->r[0]=0;return;}
    if(mixed_damage_previous && !mg001_is_interp_stub(mixed_damage_previous, MAIN+0x97ddcu)){c->pc=mixed_damage_previous;mixed_runtime_dispatch(c);}
    else original(c,MAIN+0x97ddc);
    mixed_latch(a);
}
static void mixed_cut_hook(Cpu *c) {
    if(!mixed_is_f001()){original(c,MAIN+0xc2330u);return;}
    uint32_t a=c->r[0],kind=c->r[1];
    /* C2330 accepts cut types1/2/3; type1 produces sever mask1. Unlike
     * record3B4, this accepted request is not reused for rage/death state. */
    bool tail=a==mx.actor && private_actor(a) && kind<2 &&
        read32(a+RECORD) && u8(a+0x8b94+kind*0x14f0)==1;
    original(c,MAIN+0xc2330);
    if(tail){mx.cut=true;mixed_apply_parts(a);mixed_log("native tail cut accepted; lifetime latch");}
}
static void mixed_damage_end(Cpu *c) {
    if(!mixed_is_f001()){original(c,MAIN+0x9a828u);return;}
    mixed_latch(c->r[0]);
    if(mixed_protected(c->r[0])){c->r[0]=0;return;}
    original(c,MAIN+0x9a828);
}
static void mixed_hp_set(Cpu *c) {
    if(!mixed_is_f001()){original(c,MAIN+0x9a764u);return;}
    uint32_t a=c->r[0];mixed_latch(a);
    if(mixed_protected(a) && (int32_t)c->r[1]<(int32_t)u32(mx.record+0x370)){mx.blocked_hp++;c->r[0]=0;return;}
    original(c,MAIN+0x9a764);mixed_latch(a);
}
static void mixed_hp_add(Cpu *c) {
    if(!mixed_is_f001()){original(c,MAIN+0x9a7b8u);return;}
    uint32_t a=c->r[0];mixed_latch(a);
    if(mixed_protected(a) && (int32_t)c->r[1]<0){mx.blocked_hp++;c->r[0]=0;return;}
    original(c,MAIN+0x9a7b8);mixed_latch(a);
}
static void mixed_hp_periodic(Cpu *c) {
    if(!mixed_is_f001()){original(c,MAIN+0x9ce9cu);return;}
    uint32_t a=c->r[0];mixed_latch(a);
    /*9CE9C adds signed r1 directly to record370; retain its timer update
     * and clamp logic, neutralise only the negative HP increment. */
    if(mixed_protected(a) && (int32_t)c->r[1]<0){mx.blocked_hp++;c->r[1]=0;}
    original(c,MAIN+0x9ce9c);mixed_latch(a);
}
static unsigned mixed_land_combo_slot(unsigned group,unsigned slot) {
    if(group!=1)return 0;
    if(slot>=141 && slot<=146)return slot-140;
    switch(slot) {
        case 43:return 1;case 73:return 2;case 21:return 3;
        case 20:return 4;case 72:return 5;case 71:case 91:return 6;
        default:return 0;
    }
}
static unsigned mixed_land_combo_family(uint32_t a) {
    unsigned family=mixed_land_combo_slot(u8(a+0x72fc),u8(a+0x72fd));
    if(family)return family;
    /* Native helper62 can turn within a combination. The EMC call stack
     * retains the caller's group/slot followed by its return cursor. */
    for(unsigned i=0;i<u8(a+0x734c);i++) {
        uint32_t frame=a+0x7350+i*8;
        family=mixed_land_combo_slot(u8(frame),u8(frame+1));
        if(family)return family;
    }
    return 0;
}
static void mixed_action_request(Cpu *c) {
    if(!mixed_is_f001()){original(c,MAIN+0x76154u);return;}
    uint32_t a=c->r[0];mixed_latch(a);
    if(mixed_protected(a) && !mx.owned_request && !mx.finishing_existing &&
       (c->r[1]==10 || c->r[1]==11 || mx.phase>=MX_APPROACH)) {
        mx.blocked_reactions++;c->r[0]=0;return;
    }
    if(a==mx.actor && mx.phase==MX_LAND && c->r[1]==7 && log_line) {
        unsigned family=mixed_land_combo_family(a);
        if(family)log_line("[MixedLandCombo] family=%c action=7/%u script=%u/%u fixed=1 hp=%d/%d xyz=(%.1f,%.1f,%.1f)\n",
            'A'+family-1,c->r[2],u8(a+0x72fc),u8(a+0x72fd),
            (int32_t)u32(mx.record+0x370),mx.max_hp,
            f32(mx.record+64),f32(mx.record+68),f32(mx.record+72));
    }
    original(c,MAIN+0x76154);
}
static void mixed_mode(Cpu *c) {
    if(!mixed_is_f001()){original(c,MAIN+0xbc8b0u);return;}
    if(private_actor(c->r[0]) && ((mx.phase<=MX_APPROACH && c->r[1]==2) ||
        (mx.phase>=MX_PREPARE && mx.phase<MX_WATER && !in_call))) {c->r[0]=0;return;}
    original(c,MAIN+0xbc8b0);
}
static void mixed_start_area_hook(Cpu *c) {
    uint32_t q=c->r[1];uint32_t qid=span(q,18)&&u8(q+16)==1?u32(q+8):0;
    original(c,MAIN+0x3ad988);
    if(qid==11582u)c->r[0]=3; else if(qid==11503u)c->r[0]=1;
}
static void mixed_destroy_hook(Cpu *c) {
    uint32_t a=c->r[0];
    if(a==mx.actor) {
        Cpu *old=active_cpu;active_cpu=c;uint32_t r=0;
        for(unsigned i=0;i<MIXED_RESOURCE_COUNT;i++)if(mx.resources[i])invoke(0x887660,mx.resources[i],0,0,0,&r);
        if(mx.splash)invoke(0x887660,mx.splash,0,0,0,&r);
        active_cpu=old;
    }
    destroy_hook(c);if(a==mx.actor)memset(&mx,0,sizeof mx);
}
/* Every shared hook has one owner. Land keeps GU scheduling and resource init;
 * model callbacks during the source entry use CA22C, exactly as water does. */
#define MX_ROUTE(fn,rva) static void mixed_##fn(Cpu *c){if(mixed_water())fn(c);else original(c,MAIN+rva);}
MX_ROUTE(init_hook,0xea253c)
MX_ROUTE(bootstrap_motion_hook,0xafda4)
MX_ROUTE(factory_hook,0x5d628)
MX_ROUTE(spawn_hook,0xea26e8)
MX_ROUTE(species_hook,0xea35b0)
static void mixed_reaction_completion_hook(Cpu *c) {
    /* EA4870 turn and walk both call virtual+3DC (75224) when their
     * controller completes. Consume that event after original dispatch
     * returns; do not confuse a turn clip boundary with completed turning,
     * or let protected action filtering swallow the route's completion. */
    if(c->r[0]==mx.actor && mx.driving_ground && u8(mx.actor+0x73e0)==2 &&
       (u8(mx.actor+0x73e1)==1 || u8(mx.actor+0x73e1)==0)) {
        mx.ground_done=true;c->r[0]=0;return;
    }
    if(mixed_water())reaction_completion_hook(c);else original(c,MAIN+0x75224);
}
MX_ROUTE(water_attack_query_hook,0xea2f84)
MX_ROUTE(shell_source_motion_hook,0x3fa560)
MX_ROUTE(area208_tick_hook,0x3fbcb4)
MX_ROUTE(natural_distance_hook,0x71164)
MX_ROUTE(natural_origin_hook,0x71190)
static void mixed_natural_query_hook(Cpu *c) {
    if(c->r[0]==mx.actor && mx.initialized && mx.phase==MX_LAND && c->r[1]==240) {
        c->r[0]=mixed_land_charge_safe();return;
    }
    if(mixed_water())natural_query_hook(c);else original(c,MAIN+0xeac840);
}
MX_ROUTE(natural_state24_hook,0x816f0)
MX_ROUTE(natural_state1c_hook,0x81744)
MX_ROUTE(shell_mouth_contact_hook,0xead998)
MX_ROUTE(shell_mouth_update_hook,0x3fa3a4)
MX_ROUTE(sound_command_hook,0x4d74f8)
MX_ROUTE(native_presentation_hook,0xeacc98)
static void mixed_parts_hook(Cpu *c){parts_hook(c);}
static void mixed_rate_pre_hook(Cpu *c) {
    if(mixed_water() || mx.phase>=MX_PREPARE)rate_pre_hook(c);else original(c,MAIN+0xeacdf8);
}
static void mixed_rate_post_hook(Cpu *c) {
    if(mixed_water() || mx.phase>=MX_PREPARE)rate_post_hook(c);else original(c,MAIN+0xead1d0);
}
static void mixed_motion_changed_hook(Cpu *c) {
    if(mixed_water() || mx.phase>=MX_PREPARE)motion_changed_hook(c);else original(c,MAIN+0xeacb84);
}
static void mixed_slope_hook(Cpu *c) {
    if(mixed_water()){slope_hook(c);return;}
    if(mx.phase>=MX_PREPARE && private_actor(c->r[0])){c->r[0]=0;return;}
    original(c,MAIN+0xbe010);
}
static void mixed_ai_hook(Cpu *c) {
    if(mixed_water()){ai_hook(c);return;}
    if(mixed_protected(c->r[0])){c->r[0]=0;return;}
    if(c->r[0]==mx.actor && mx.initialized && mx.phase==MX_LAND &&
       (int32_t)u32(mx.record+0x370)>0) {
        if(mx.recentering){c->r[0]=0;return;}
        float x=f32(mx.record+64),z=f32(mx.record+72)-4000.f;
        /*82DDC is the existing decision opportunity after an action; do not
         * interrupt attacks, reactions, death or the protected shore entry. */
        if(!in_call && !mixed_land_combo_family(mx.actor) &&
           x*x+z*z>1800.f*1800.f && mixed_near_land_edge()) {
            Cpu *old=active_cpu;active_cpu=c;
            memcpy(mx.combat_targets,(void*)(GB+mx.record+0x1d0),sizeof mx.combat_targets);
            mx.recentering=true;mx.route_step=0;mixed_target();clear_attack();
            mixed_request(2,1);mixed_log("land edge decision; native turn/walk toward interior");
            active_cpu=old;c->r[0]=0;return;
        }
    }
    original(c,MAIN+0x82ddc);
}
