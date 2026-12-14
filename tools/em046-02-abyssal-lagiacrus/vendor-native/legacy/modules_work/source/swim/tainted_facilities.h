/* JP96 m14 facilities, carried by the native GU st003/st004 factories.
 * Private quest298/map1 only. No global IPS or mutable map-flag table. */
#include "tainted_facility_source.h"
static struct {
    uint32_t manager,object[4];
    float elapsed[2],cooldown[2];
    unsigned ready,attacks[2],shots[2],sounds[2],model_lookup;
    bool initialized,fired[2],lever,ballista_loading,prompt;
} facility;
#include "tainted_facility_camera.h"
#include "tainted_facility_fx.h"
typedef struct {Cpu *cpu;bool calling;} FacilityContext;
static FacilityContext facility_context(Cpu *c){
    FacilityContext old={active_cpu,in_call};active_cpu=c;in_call=false;return old;
}
static void facility_context_end(FacilityContext old){active_cpu=old.cpu;in_call=old.calling;}
static unsigned facility_index(uint32_t o){
    for(unsigned i=0;i<4;i++)if(facility.object[i]==o)return i;
    return 4;
}
static float facility_sample(const float *curve,unsigned count,float t){
    float at=fminf(fmaxf(t*2,0),(float)(count-1));unsigned i=(unsigned)at;
    return i+1<count?curve[i]+(curve[i+1]-curve[i])*(at-i):curve[i];
}
/* Source205DBA8: rotate UNIT_Z by Z, X, then Y. Roll does not change Z. */
static void facility_direction(unsigned i,float dir[3]){
    float x=tainted_boat_angles[i][0]*(2*PI/65536),y=tainted_boat_angles[i][1]*(2*PI/65536);
    dir[0]=sinf(y)*cosf(x);dir[1]=-sinf(x);dir[2]=cosf(y)*cosf(x);
}
static int facility_near(void){
    if(!s.actor_valid || u8(s.actor+0x1054)!=1)return -1;
    const float point[2][5]={{3400,390,3750,180,800},{-4430,-900,-8230,250,400}};
    for(unsigned i=0;i<2;i++){
        float dx=f32(s.actor+0x40)-point[i][0],dz=f32(s.actor+0x48)-point[i][2];
        if(dx*dx+dz*dz<=point[i][3]*point[i][3] &&
           (i==0 || fabsf(f32(s.actor+0x44)-point[i][1])<=point[i][4]*.5f))return (int)i;
    }
    return -1;
}
static bool facility_ready(unsigned i){
    return i<2 && facility.initialized && (facility.ready&(5u<<i))==(5u<<i) && facility.cooldown[i]<=0;
}
static bool facility_can_use(void){
    return s.actor_valid && s.swimming && !(u8(s.actor+0x2749)&1) && !water_gs_active() && !water_gl_active() && !water_ls_active() && !water_sns_active() && !water_db_active() && !water_lance_active() && !water_hm_active() && !water_hh_active() && !water_sa_active() && !water_bow_active() && !water_lbg_active() &&
        !s.evading && !s.native_item && !s.native_carve && !facility.lever &&
        private_action(s.actor) && !forced(s.actor) && facility_near()==1 && facility_ready(1);
}
static bool facility_activate(unsigned i){
    if(!facility_ready(i))return false;
    facility.fired[i]=true;facility.elapsed[i]=0;facility.cooldown[i]=600*30;
    facility.attacks[i]=0;facility.sounds[i]=0;facility.shots[i]++;
    if(i==1){facility_wave_stop();facility_fx.emitted=false;}
    facility_camera_begin(i);
    if(log_line)log_line("[TaintedFacility] fire gun=%u shot=%u source_shell=017 type=7 row=7 hits=49,52.5 cooldown=600s\n",i,facility.shots[i]);
    return true;
}
static bool facility_lever_tick(void){
    if(facility.lever){
        stop_water_velocity();
        if(complete()){facility.lever=false;s.clip=~0u;play(0,4);}
        return true;
    }
    if(!(u16(s.actor+0x13f8)&0x100) || !facility_can_use() || !release_running())return false;
    stop_water_velocity();s.pitch=0;s.target_pitch=0;
    float dx=-4430-f32(s.actor+0x40),dz=-8230-f32(s.actor+0x48);
    if(dx*dx+dz*dz>1)s.target_yaw=(uint16_t)(int32_t)(atan2f(dx,dz)*65536/(2*PI));
    put32(s.actor+0xfec,s.target_yaw);orientation(s.actor,0);s.clip=~0u;
    if(!play(52,4))return false; /* original water lever352 fires on entry */
    facility.lever=true;return facility_activate(1);
}
static void facility_sound(unsigned gun,unsigned phase){
    /* JP96 20C1318: kind2/3 ->59/60; m14 emitters belowY-100 use
     * the underwater pair69/70. These original requests are in r44's bank. */
    if(!s.actor_valid || u8(s.actor+0x1054)!=1)return;
    uint32_t manager=read32(MAIN+0x1896f5c),r=0;
    if(!manager)return;
    float dir[3],pos[3];facility_direction(gun,dir);
    float distance=facility_sample(tainted_boat_pose[gun],1001,facility.elapsed[gun]);
    for(unsigned j=0;j<3;j++)pos[j]=tainted_boat_anchor[gun][j]+dir[j]*distance;
    /* Both source phases use a yaw-only localZ350 offset, not shaft pitch. */
    float yaw=tainted_boat_angles[gun][1]*(2*PI/65536);
    pos[0]+=350*sinf(yaw);pos[2]+=350*cosf(yaw);
    memcpy((void*)(GB+tainted_facility_sound_scratch),pos,12);
    unsigned id=(phase?60u:59u)+(pos[1]<-100?10u:0u);
    uint32_t args[]={manager,id,s.actor,tainted_facility_sound_scratch,1,0};
    bool ok=call(MAIN+0x4efb98,args,6,NULL,0,&r);
    if(log_line)log_line("[TaintedFacility] sound gun=%u phase=%u request=%u submitted=%u\n",gun,phase,id,ok);
}
static void facility_clock(float dt){
    if(!isfinite(dt) || dt<=0)return;
    facility_camera_tick(dt);
    for(unsigned i=0;i<2;i++){
        if(facility.fired[i]){
            facility.elapsed[i]+=dt*.5f;
            const float times[]={45,139.5f};
            for(unsigned j=0;j<2;j++)if(facility.elapsed[i]>=times[j] && !(facility.sounds[i]&(1u<<j))){
                facility_sound(i,j);facility.sounds[i]|=1u<<j;
            }
        }
        if(facility.cooldown[i]>0){
            float before=facility.cooldown[i];facility.cooldown[i]=fmaxf(0,before-dt*.5f);
            if(before>0 && facility.cooldown[i]==0 && log_line)log_line("[TaintedFacility] gun=%u ready cooldown=600s\n",i);
        }
    }
    if(facility.lever && (forced(s.actor) || !s.swimming || !private_action(s.actor)))facility.lever=false;
    facility_fx_tick();
}
static void facility_register_hook(Cpu *c){
    uint32_t manager=c->r[0];original(c,MAIN+0x4feb40);
    if(!quest_active())return;
    FacilityContext old=facility_context(c);uint32_t r=0,sm=read32(MAIN+0x1892550),owner=read32(manager+0x314);
    if(sm && owner){
        const unsigned classes[]={0x194,0x195,0x1c,0x1d};
        for(unsigned i=0;i<4;i++)invoke(0x48c388,sm,owner,classes[i],0,&r);
    }
    facility_context_end(old);
}
static void facility_flags_hook(Cpu *c){
    if(quest_active()){c->r[0]=0x0c;return;}
    original(c,MAIN+0x502484);
}
static void facility_model_get_hook(Cpu *c){
    /* Native49406C has two map-specific lookups. Replace only those zero IDs,
     * keeping its child construction, attachment, transforms and refcounts. */
    if(facility.ballista_loading && c->r[1]==0 && facility.model_lookup<2)
        c->r[1]=facility.model_lookup++?0xd420:0xd41f;
    original(c,MAIN+0x152960);
}
static void facility_ballista_model_hook(Cpu *c){
    if(!quest_active()){original(c,MAIN+0x49406c);return;}
    uint32_t object=c->r[0];
    bool previous=facility.ballista_loading;unsigned count=facility.model_lookup;
    facility.ballista_loading=true;facility.model_lookup=0;
    original(c,MAIN+0x49406c);
    /* JP96 model2354698 uses initialized103BA130=(0,0,0), whereas
     * GU4942E4 adds (0,120,75) for its own two-part ballistas. */
    uint32_t child=read32(object+0x15ac);
    if(child){putf(child+0x40,0);putf(child+0x44,0);putf(child+0x48,0);}
    if(log_line)log_line("[TaintedFacility] ballista model=%08x source_parts=1,2 native_lookups=%u\n",c->r[0],facility.model_lookup);
    facility.ballista_loading=previous;facility.model_lookup=count;
}
static bool facility_request(uint32_t q){
    return quest_active() && span(q,24) && u32(q+4)==0x194 && u32(q+16)<4 &&
        u8(q+20)==1 && facility.manager && u32(q+12)==read32(facility.manager+0x314);
}
static void facility_spear_init_hook(Cpu *c){
    uint32_t o=c->r[0],q=c->r[1];
    if(!facility_request(q)){original(c,MAIN+0x492a6c);return;}
    FacilityContext old=facility_context(c);uint32_t r=0;unsigned index=u32(q+16),gun=index%2;
    bool ok=invoke(0x49a41c,o,q,0,0,&r) && r==1;
    uint32_t setter=read32(read32(o)+0xa4);
    if(ok)ok=setter && call(setter,(uint32_t[]){o,1},2,NULL,0,&r);
    if(ok && index<2){
        uint32_t mgr=read32(read32(MAIN+0x1838d78)),type=read32(MAIN+0x1839354),model=0;
        ok=mgr && type && invoke(0x152960,mgr,0xd41e,type,0,&model) && model;
        if(ok){
            uint32_t bind=read32(read32(o)+0x58);
            ok=bind && call(bind,(uint32_t[]){o,model},2,NULL,0,&r);
            invoke(0x887660,model,0,0,0,&r);
        }
    }
    if(ok){
        memcpy((void*)(GB+o+0x40),tainted_boat_anchor[gun],12);
        memcpy((void*)(GB+o+0x1000),tainted_boat_anchor[gun],12);
        memcpy((void*)(GB+o+0x15b0),tainted_boat_anchor[gun],12);
        for(unsigned j=0;j<3;j++)putf(o+0x15c0+4*j,tainted_boat_angles[gun][j]*(2*PI/65536));
        invoke(0x8a7dc4,o,o+0x15c0,0,0,&r);put32(o+4,0);put32(o+0x100,4);
        invoke(0x4a2a50,o,0,0,0,&r);facility.ready|=1u<<index;
    }
    if(log_line)log_line("[TaintedFacility] spear-init index=%u object=%08x model=%u ready=%u\n",index,o,index<2,ok);
    facility_context_end(old);c->r[0]=ok?1:0;
}
static void facility_map_init_hook(Cpu *c){
    original(c,MAIN+0x1f90);
    if(!quest_active())return;
    FacilityContext old=facility_context(c);facility_camera_end("scene reset");facility_fx_reset();memset(&facility,0,sizeof facility);
    facility.manager=read32(MAIN+0x18977a0);
    uint32_t manager=facility.manager,sm=read32(MAIN+0x1892550),r=0;
    if(!manager || !sm || !read32(manager+0x314))goto done;
    invoke(0x503c18,manager,0,0,0,&r);
    for(unsigned i=0;i<4;i++){
        uint32_t request=0,object=0;
        if(!invoke(0x49298c,0,0,0,0,&request) || !request)goto done;
        put32(request+8,0);put32(request+12,u32(manager+0x314));put32(request+16,i);
        *(uint8_t*)(GB+request+20)=1;
        if(!invoke(0x48c4f0,sm,request,0,0,&object) || !object)goto done;
        facility.object[i]=object;
        if(i<2)put32(manager+0x35c+4*i,object);
    }
    const float xyz[2][3]={{2500,-32,3890},{-3570,147,6310}};
    const uint16_t yaw[2]={41871,27307};
    for(unsigned i=0;i<2;i++){
        uint32_t q=0,o=0;
        if(!invoke(0x4937c8,0,0,0,0,&q) || !q)goto done;
        put32(q+12,u32(manager+0x314));memcpy((void*)(GB+q+16),xyz[i],12);
        memcpy((void*)(GB+q+0x20),yaw+i,2);putf(q+0x24,(float)(i+1));
        put32(q+0x28,i);putf(q+0x2c,200);*(uint8_t*)(GB+q+0x30)=1;
        if(!invoke(0x48c4f0,sm,q,0,0,&o) || !o)goto done;
        put32(manager+0x318+4*i,o);
        if(log_line)log_line("[TaintedFacility] ballista-init index=%u object=%08x point_id=%u\n",i,o,i+1);
    }
    facility.initialized=true;put32(manager+0x36c,5);
done:
    if(log_line)log_line("[TaintedFacility] init complete=%u ready_mask=%u two_guns=1 two_ballistas=1 scope=298/1/62\n",facility.initialized,facility.ready);
    facility_context_end(old);
}
static void facility_tail(uint32_t o,unsigned gun,float time){
    float at=fminf(fmaxf(time*2,0),214);unsigned j=(unsigned)at;
    for(unsigned i=0;i<3;i++){
        float v=tainted_gun_endpoints[gun][j][i+3];
        if(j<214)v+=(tainted_gun_endpoints[gun][j+1][i+3]-v)*(at-j);
        putf(o+0x1000+4*i,v);
    }
}
static void facility_motion_hook(Cpu *c){
    uint32_t o=c->r[0];unsigned index=facility_index(o);
    if(index==4 || !quest_active()){original(c,MAIN+0x492db4);return;}
    FacilityContext old=facility_context(c);unsigned gun=index%2;uint32_t r=0;
    float t=facility.fired[gun]?facility.elapsed[gun]:0;
    if(index<2){
        float dir[3],distance=facility_sample(tainted_boat_pose[gun],1001,t);facility_direction(gun,dir);
        for(unsigned i=0;i<3;i++)putf(o+0x40+4*i,tainted_boat_anchor[gun][i]+dir[i]*distance);
        invoke(0x8a7dc4,o,o+0x15c0,0,0,&r);
    }else{
        float at=fminf(t*2,214);unsigned j=(unsigned)at;
        for(unsigned i=0;i<3;i++){
            float v=tainted_gun_endpoints[gun][j][i];
            if(j<214)v+=(tainted_gun_endpoints[gun][j+1][i]-v)*(at-j);
            putf(o+0x40+4*i,v);
        }
        facility_tail(o,gun,t);
        for(unsigned h=0;h<2;h++)if(facility.fired[gun] && t<=105 && t>=tainted_gun_hits[h] && !(facility.attacks[gun]&(1u<<h))){
            uint32_t req=u32(o+0x136c),owner=u32(req+12);put32(req+12,s.actor);
            uint32_t args[]={o,0,0,UINT32_MAX,2,8,0xffff};float scale[]={1};
            bool ok=call(MAIN+0x4a2790,args,7,scale,1,&r);put32(req+12,owner);
            facility.attacks[gun]|=1u<<h;
            if(log_line)log_line("[TaintedFacility] attack gun=%u hit=%u time=%.2f submitted=%u serial=%u\n",gun,h,t,ok,u16(o+0x13dc));
        }
        if(t>105 && facility.attacks[gun]!=4){invoke(0x4a2a50,o,0,0,0,&r);facility.attacks[gun]=4;}
    }
    facility_context_end(old);c->r[0]=0;
}
static void facility_collision_hook(Cpu *c){
    unsigned i=facility_index(c->r[0]);
    if(i>=2 && i<4 && quest_active())facility_tail(c->r[0],i-2,facility.fired[i-2]?facility.elapsed[i-2]:0);
    original(c,MAIN+0x4a2360);
}
static void facility_ready_hook(Cpu *c){
    if(quest_active() && c->r[0]==facility.manager){int i=facility_near();c->r[0]=i>=0 && facility_ready((unsigned)i);return;}
    original(c,MAIN+0x503b88);
}
static void facility_fire_hook(Cpu *c){
    if(quest_active() && c->r[0]==facility.manager){int i=facility_near();if(i>=0)facility_activate((unsigned)i);c->r[0]=0;return;}
    original(c,MAIN+0x503bb0);
}
static void facility_manager_hook(Cpu *c){
    if(quest_active() && c->r[0]==facility.manager)return;
    original(c,MAIN+0x503c7c);
}
static bool water_carve_prompt(void) {
    uint32_t a=s.actor,info=0;
    if(!owned(a) || s.fault || s.native_carve || s.native_item || forced(a) ||
       s.hurt_active || s.evading || s.shore_clip || facility.lever || facility_camera.active ||
       (u8(a+0x2749)&1) || (int16_t)u16(a+0x13d6)<=0)return false;
    uint32_t manager=read32(MAIN+0x184d750);
    uint32_t camera=manager?read32(manager+0x54):0;
    if(camera && read32(camera+0x85c)==a && read32(camera+0x82c)>0)return false;
    return invoke(0x2fac84,a,0,0,0,&info) && info && span(info,104) && u32(info+100)==1;
}
static void facility_prompt_hook(Cpu *c){
    if(!quest_active() || !s.actor_valid){original(c,MAIN+0x60ebc0);return;}
    bool show=facility_can_use();uint32_t saved=u32(s.actor+0x32b4);
    Cpu *old_cpu=active_cpu;active_cpu=c;
    bool carve=!show && water_carve_prompt();active_cpu=old_cpu;
    if(show || carve)put32(s.actor+0x32b4,show?12:1);
    original(c,MAIN+0x60ebc0);
    if(show || carve)put32(s.actor+0x32b4,saved);
    if(show!=facility.prompt && log_line)log_line("[TaintedFacility] water lever prompt=%u\n",show);
    facility.prompt=show;
}
