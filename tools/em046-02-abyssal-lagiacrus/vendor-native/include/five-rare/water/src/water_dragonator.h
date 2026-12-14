/* A033-r78. Native st003 allocation/render/hit pipeline; JP96 movement,
 * interaction352, shell017 row1, source clock and event9 camera.
 * Only this profile's quest298/map1(alias62) owns these instances. */
#include "dragonator_source_curves.h"
static uint32_t dragon_scratch;
static struct {
    uint32_t manager,object[6],camera_manager;
    float clock,elapsed,cooldown,camera_time;
    unsigned attacks,shots,cleared,ready_objects,effects;
    bool initialized,fired,lever,camera,prompt;
} dragon;
static const float dragon_anchor[3][3]={
    {-10100,-25528,-460},{-10100,-25750,623},{-10100,-25790,1701}};
#include "water_dragonator_fx.h"

static void dragon_camera_end(const char *why) {
    if(!dragon.camera)return;
    uint32_t r=0;float blend[]={1};
    uint32_t manager=read32(MAIN+0x184d750);
    if(manager==dragon.camera_manager) {
        uint32_t args[]={manager,0};call(MAIN+0x1b794,args,2,blend,1,&r);
    }
    dragon.camera=false;
    if(log_line)log_line("[WaterDragonator] camera-end %s source_time=%.2f\n",why,dragon.camera_time);
}
static void dragon_reset(void) {
    dragon_camera_end("scene/quest reset");
    dragon_fx_reset();
    memset(&dragon,0,sizeof dragon);
}
static void dragon_camera_begin(void) {
    uint32_t manager=read32(MAIN+0x184d750),r=0;
    if(!manager || !dragon_scratch)return;
    const float record[16]={9102*360.f/65536.f,0,0,0,
        -7187,-24472,-3061,0,-6709,-24950,-2127,0,0,1,0,0};
    memcpy((void*)(GB+dragon_scratch),record,sizeof record);
    uint32_t args[]={manager,dragon_scratch,1};float blend[]={1};
    if(call(MAIN+0x1b08c,args,3,blend,1,&r) && r==1) {
        dragon.camera=true;dragon.camera_manager=manager;dragon.camera_time=0;
        if(log_line)log_line("[WaterDragonator] camera-begin source_event=9 eye=(-7187,-24472,-3061) target=(-6709,-24950,-2127) fov=49.9988 duration=400 source-units\n");
    }
}
static bool dragon_ready(void) {
    return dragon.initialized && dragon.ready_objects==63 && dragon.cooldown<=0 && dragon.object[0] &&
        dragon.object[1] && dragon.object[2] && dragon.object[3] &&
        dragon.object[4] && dragon.object[5];
}
static bool dragon_near(float x,float y,float z) {
    float dx=x+6289,dz=z+848;
    return dx*dx+dz*dz<=250*250 && fabsf(y+24800)<=200;
}
static bool dragon_can_use(void) {
    return s.actor_valid && s.swimming && s.area==3 && !gs.drawn &&
        !water_gs_active() && !s.evading && !s.native_item && !s.native_carve &&
        !dragon.lever && u16(s.actor+0x2506)==GROUP &&
        u16(s.actor+0x250a)==SLOT && !forced(s.actor) && dragon_ready() &&
        dragon_near(f32(s.actor+0x40),f32(s.actor+0x44),f32(s.actor+0x48));
}
static void dragon_target_log(const char *phase) {
    if(!log_line)return;
    uint32_t manager=read32(MAIN+0x1851fe0),a=0;
    if(!manager)return;
    for(unsigned i=0;i<10;i++) {
        if(!invoke(0x5ceb4,manager,i,0,0,&a) || !a || u8(a+0x1054)!=3)continue;
        uint32_t record=u32(a+0x1428);
        if(record)log_line("[WaterDragonator] target-%s shot=%u actor=%08x hp=%d xyz=(%.1f,%.1f,%.1f) source_time=%.2f\n",
            phase,dragon.shots,a,(int32_t)u32(record+0x370),f32(a+0x40),f32(a+0x44),f32(a+0x48),dragon.elapsed);
    }
}
static bool dragon_activate(void) {
    if(!dragon_ready())return false;
    dragon.fired=true;dragon.elapsed=0;dragon.cooldown=600*30;
    dragon.attacks=0;dragon.cleared=0;dragon.effects=0;dragon.shots++;
    dragon_target_log("before");
    put32(dragon.manager+0x36c,3);
    dragon_camera_begin();
    if(log_line)log_line("[WaterDragonator] fire shot=%u shafts=3 collision_objects=3 source_shell017_type1=1 hit_times=(49,52.5) cooldown_seconds=600\n",dragon.shots);
    return true;
}
static bool dragon_lever_tick(void) {
    if(dragon.lever) {
        stop_water_velocity();
        if(complete()) {
            dragon.lever=false;s.clip=~0u;play(0,4);
            if(log_line)log_line("[WaterDragonator] source352 complete; water idle restored\n");
        }
        return true;
    }
    if(!(u16(s.actor+0x13f8)&0x100) || !dragon_can_use())return false;
    if(!release_running())return false;
    stop_water_velocity();s.pitch=0;s.target_pitch=0;
    float dx=-6289-f32(s.actor+0x40),dz=-848-f32(s.actor+0x48);
    if(dx*dx+dz*dz>1)s.target_yaw=(uint16_t)(int32_t)(atan2f(dx,dz)*65536/(2*PI));
    put32(s.actor+0xfec,s.target_yaw);orientation(s.actor,0);
    s.clip=~0u;
    if(!play(52,4))return false; /* source352, blend -4; source handler fires at entry */
    dragon.lever=true;
    return dragon_activate();
}
static void dragon_clock(float dt) {
    if(!(dt>0) || !isfinite(dt))return;
    float step=dt*.5f;dragon.clock+=step;
    if(dragon.fired)dragon.elapsed+=step;
    if(dragon.cooldown>0) {
        dragon.cooldown=fmaxf(0,dragon.cooldown-step);
        if(dragon.cooldown==0 && dragon.manager) {
            put32(dragon.manager+0x36c,5);
            if(log_line)log_line("[WaterDragonator] ready source_cooldown=600 seconds\n");
        }
    }
    if(dragon.camera) {
        dragon.camera_time+=step;
        if(dragon.camera_time>=400 || u8(s.actor+0x1054)!=3 || forced(s.actor) ||
           (int16_t)u16(s.actor+0x13d6)<=0)dragon_camera_end("complete/interruption");
    }
    if(dragon.lever && (forced(s.actor) || u8(s.actor+0x1054)!=3 ||
       u16(s.actor+0x2506)!=GROUP || u16(s.actor+0x250a)!=SLOT))dragon.lever=false;
    dragon_fx_tick(step);
}
/* Native callback re-entry is intentional: shell-manager creation synchronously
 * invokes our private init. Give that callback its own saved CPU call context. */
typedef struct {Cpu *cpu;bool calling;} DragonContext;
static DragonContext dragon_context(Cpu *c) {
    DragonContext old={active_cpu,in_call};active_cpu=c;in_call=false;return old;
}
static void dragon_context_end(DragonContext old){active_cpu=old.cpu;in_call=old.calling;}
static void dragon_register_hook(Cpu *c) {
    uint32_t manager=c->r[0];
    original(c,MAIN+0x4feb40);
    if(!quest_active())return;
    DragonContext old=dragon_context(c);uint32_t r=0;
    uint32_t shell_manager=read32(MAIN+0x1892550);
    if(shell_manager && read32(manager+0x314)) {
        invoke(0x48c388,shell_manager,u32(manager+0x314),0x194,0,&r);
        if(log_line)log_line("[WaterDragonator] native st003 class registered manager=%08x root_owner=%08x\n",shell_manager,u32(manager+0x314));
    }
    dragon_context_end(old);
}
static void dragon_map_init_hook(Cpu *c) {
    original(c,MAIN+0x1f90);
    if(!quest_active())return;
    DragonContext old=dragon_context(c);uint32_t r=0;
    dragon_reset();dragon.manager=read32(MAIN+0x18977a0);
    uint32_t sm=read32(MAIN+0x1892550),manager=dragon.manager;
    if(!manager || !sm || !read32(manager+0x314))goto done;
    /* Initialize native manager fields using its unchanged map1 path, then
     * create exactly three visible shafts and three source shell017 colliders.
     * Keeping separate objects preserves the source tip/shaft origin difference. */
    invoke(0x503c18,manager,0,0,0,&r);
    for(unsigned i=0;i<6;i++) {
        uint32_t request=0,object=0;
        /* Native request constructor owns the vtable and class metadata. */
        if(!invoke(0x49298c,0,0,0,0,&request) || !span(request,24))goto done;
        put32(request+8,0);put32(request+12,u32(manager+0x314));
        put32(request+16,i);*(uint8_t*)(GB+request+20)=3;
        if(!invoke(0x48c4f0,sm,request,0,0,&object) || !object)goto done;
        dragon.object[i]=object;
        if(i<3)put32(manager+0x35c+4*i,object);
    }
    dragon.initialized=true;put32(manager+0x36c,5);
    dragon_fx_prepare();
    if(log_line)log_line("[WaterDragonator] initialized quest=298 host=1 alias=62 area=3 switch=(-6289,-24800,-848) radius=250 height=400 model_count=3 source_collision_count=3\n");
done:
    if(!dragon.initialized && log_line)log_line("[WaterDragonator] initialization incomplete manager=%08x; native request readiness will be logged by init\n",manager);
    dragon_context_end(old);
}
static bool dragon_request(uint32_t request) {
    return quest_active() && span(request,24) && u32(request+4)==0x194 &&
        u32(request+16)<6 && u8(request+20)==3 && dragon.manager &&
        u32(request+12)==read32(dragon.manager+0x314);
}
static void dragon_spear_init_hook(Cpu *c) {
    uint32_t o=c->r[0],request=c->r[1];
    if(!dragon_request(request)){original(c,MAIN+0x492a6c);return;}
    DragonContext old=dragon_context(c);uint32_t r=0;
    unsigned index=u32(request+16),shaft=index%3;
    bool ok=invoke(0x49a41c,o,request,0,0,&r) && r==1;
    uint32_t setter=read32(read32(o)+0xa4);
    if(ok)ok=setter && call(setter,(uint32_t[]){o,3},2,NULL,0,&r);
    if(ok && index<3) {
        uint32_t manager=read32(read32(MAIN+0x1838d78));
        uint32_t type=read32(MAIN+0x1839354),model=0;
        ok=manager && type && invoke(0x152960,manager,0xd41e,type,0,&model) && model;
        if(ok) {
            uint32_t bind=read32(read32(o)+0x58);
            ok=bind && call(bind,(uint32_t[]){o,model},2,NULL,0,&r);
            invoke(0x887660,model,0,0,0,&r);
        }
    }
    if(ok) {
        memcpy((void*)(GB+o+0x40),dragon_anchor[shaft],12);
        memcpy((void*)(GB+o+0x1000),dragon_anchor[shaft],12);
        memcpy((void*)(GB+o+0x15b0),dragon_anchor[shaft],12);
        putf(o+0x15c0,0);putf(o+0x15c4,49153*(2*PI/65536));
        putf(o+0x15c8,shaft==1?-545*(2*PI/65536):0);
        invoke(0x8a7dc4,o,o+0x15c0,0,0,&r);
        put32(o+4,0);put32(o+0x100,4);
        invoke(0x4a2a50,o,0,0,0,&r); /* never inherit native donor collision */
        dragon.ready_objects|=1u<<index;
    }
    static unsigned attempts;
    if(log_line && attempts++<18)log_line("[WaterDragonator] native-init index=%u model=%u ready=%u object=%08x area=%u owner=%08x\n",index,index<3,ok,o,ok?u8(o+0x1054):255,request);
    dragon_context_end(old);c->r[0]=ok?1:0;
}
static unsigned dragon_index(uint32_t o) {
    for(unsigned i=0;i<6;i++)if(dragon.object[i]==o)return i;
    return 6;
}
static float dragon_sample(const float *curve,unsigned count,float t) {
    float at=fminf(fmaxf(t*2,0),(float)(count-1));unsigned i=(unsigned)at;
    return i+1<count?curve[i]+(curve[i+1]-curve[i])*(at-i):curve[i];
}
static void dragon_tail(uint32_t o,unsigned shaft,float time) {
    float distance=dragon_sample(dragon_collision_tail[shaft],215,time);
    float yaw=49153*(2*PI/65536),roll=shaft==1?-545*(2*PI/65536):0;
    const float dir[3]={sinf(yaw)*cosf(roll),-sinf(roll),cosf(yaw)*cosf(roll)};
    for(unsigned i=0;i<3;i++)putf(o+0x1000+4*i,dragon_anchor[shaft][i]+dir[i]*distance);
}
static void dragon_spear_motion_hook(Cpu *c) {
    uint32_t o=c->r[0];unsigned index=dragon_index(o);
    if(index==6 || !quest_active()){original(c,MAIN+0x492db4);return;}
    DragonContext old=dragon_context(c);unsigned shaft=index%3;uint32_t r=0;
    float time=dragon.fired?dragon.elapsed:0;
    float distance=0;
    if(index<3) {
        float at=fminf(time*2,1000);unsigned j=(unsigned)at;
        distance=dragon_pose[shaft][j][0];
        if(j<1000)distance+=(dragon_pose[shaft][j+1][0]-distance)*(at-j);
    } else distance=dragon_sample(dragon_collision[shaft],215,time);
    float yaw=49153*(2*PI/65536),roll=shaft==1?-545*(2*PI/65536):0;
    float dir[3]={sinf(yaw)*cosf(roll),-sinf(roll),cosf(yaw)*cosf(roll)};
    for(unsigned i=0;i<3;i++)putf(o+0x40+4*i,dragon_anchor[shaft][i]+dir[i]*distance);
    if(index<3)invoke(0x8a7dc4,o,o+0x15c0,0,0,&r);
    else {
        dragon_tail(o,shaft,time);
        unsigned armed=dragon.attacks>>(2*shaft)&3u;
        for(unsigned hit=0;hit<2;hit++)if(dragon.fired && time>=dragon_hit_times[hit] && !(armed&(1u<<hit))) {
            uint32_t req=u32(o+0x136c),owner=u32(req+12);
            /* Original native493488 temporarily attributes facility hits to
             * the local hunter; retain its fixed-damage type2/flags8 route. */
            put32(req+12,s.actor);
            /* 4A2790 compares the full argument with 0000FFFF. FFFFFFFF
             * overrides the generated serial with FFFF (untracked hits). */
            uint32_t args[]={o,0,0,UINT32_MAX,2,8,0xffff};float scale[]={1};
            bool ok=call(MAIN+0x4a2790,args,7,scale,1,&r);
            put32(req+12,owner);
            dragon.attacks|=1u<<(2*shaft+hit);
            if(log_line)log_line("[WaterDragonator] attack shaft=%u hit=%u source_time=%.2f submitted=%u armed=%u serial=%u tip=(%.1f,%.1f,%.1f) source_tail=(%.1f,%.1f,%.1f) shape=%08x group=%u radius=350 source_power=180\n",
                shaft,hit,time,ok,u8(o+0x13ad),u16(o+0x13dc),f32(o+0x40),f32(o+0x44),f32(o+0x48),f32(o+0x1000),f32(o+0x1004),f32(o+0x1008),u32(o+0x142c),u32(o+0x1430));
        }
        if(time>105 && !(dragon.cleared&(1u<<shaft))) {
            invoke(0x4a2a50,o,0,0,0,&r);dragon.cleared|=1u<<shaft;
            if(dragon.cleared==7)dragon_target_log("after");
        }
    }
    dragon_context_end(old);c->r[0]=0;
}
static void dragon_collision_hook(Cpu *c) {
    water_hm_wave_endpoints(c->r[0]);
    if(water_sa_shell_scope(c->r[0]))water_sa_shell_endpoints(c->r[0]);
    water_bow_native_endpoints(c->r[0]);
    uint32_t o=c->r[0];unsigned index=dragon_index(o);
    /* Native492D38 overwrites1000 after the motion callback. Restore the
     * second SOURCE endpoint at collision registration, before GU16DE70
     * consumes the pair. Native registration and damage remain unchanged. */
    if(index>=3 && index<6 && quest_active())
        dragon_tail(o,index-3,dragon.fired?dragon.elapsed:0);
    original(c,MAIN+0x4a2360);
}
static void dragon_prompt_hook(Cpu *c) {
    if(!quest_active() || !s.actor_valid){original(c,MAIN+0x60ebc0);return;}
    bool show=dragon_can_use();uint32_t a=s.actor,saved=u32(a+0x32b4),hud=c->r[0];
    if(show)put32(a+0x32b4,12); /* Native Dragonator icon/action, ready query503B88. */
    original(c,MAIN+0x60ebc0);
    if(show)put32(a+0x32b4,saved);
    if(show!=dragon.prompt && log_line)log_line("[WaterDragonator] prompt visible=%u native_action=%u glyph=%u xyz=(%.1f,%.1f,%.1f)\n",
        show,u32(hud+0x4c),u32(hud+0x50),f32(a+0x40),f32(a+0x44),f32(a+0x48));
    dragon.prompt=show;
}
static void dragon_ready_hook(Cpu *c) {
    if(quest_active() && c->r[0]==dragon.manager){c->r[0]=dragon_ready();return;}
    original(c,MAIN+0x503b88);
}
static void dragon_fire_hook(Cpu *c) {
    if(quest_active() && c->r[0]==dragon.manager) {
        DragonContext old=dragon_context(c);dragon_activate();dragon_context_end(old);c->r[0]=0;return;
    }
    original(c,MAIN+0x503bb0);
}
static void dragon_manager_tick_hook(Cpu *c) {
    /* The private source clock owns cooldown and camera. Never run the GU
     * facility state machine as a second producer of these transitions. */
    if(quest_active() && c->r[0]==dragon.manager)return;
    original(c,MAIN+0x503c7c);
}
