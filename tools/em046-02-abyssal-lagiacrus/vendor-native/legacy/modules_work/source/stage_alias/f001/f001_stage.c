// Narrow DE stage-alias adapter for the independent water profile.
// No hunter-update hook, polling log, save patch or content registration core.
#include <windows.h>
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <math.h>
#include "engine_module_api.h"
#include "stage_signature.h"
#include "water_map_source.h"

#ifndef MHGU_GUEST_NRO
typedef struct __attribute__((aligned(16))) Cpu {
    uint32_t r[16],pc,nf,zf,cf,vf,qf,ge,fpscr,tpidruro,tpidrurw,excl_addr,pad0;
    uint64_t excl_val; void *thread; uint8_t pad[128],simd[256];
} Cpu;
_Static_assert(sizeof(Cpu)==512 && offsetof(Cpu,simd)==256,"pinned CPU ABI");
typedef void (*GuestFn)(Cpu*);
#endif

enum { MAIN=0x200000u, PATH_RVA=0x15339cu, AREA_MAP_RVA=0x61caccu,
       WHOLE_MAP_RVA=0x61bde8u, WHOLE_UPDATE_RVA=0x61baa0u,
       GUI_VISIBLE_RVA=0x56e530u, QUEST=11503u, HOST_STAGE=1u, FOLDER=62u };
static uint32_t (*reg_hle)(const char*,GuestFn);
static bool (*set_hook)(uint32_t,uint32_t);
static uint32_t (*get_hook)(uint32_t);
static GuestFn (*lookup)(uint32_t);
static void (*original)(Cpu*,uint32_t);
static bool (*room)(uint32_t,bool);
static void (*host_log)(const char*,...);
static void path_alias(Cpu*),area_map(Cpu*),whole_map(Cpu*),whole_update(Cpu*);
static void tainted_sun_draw(Cpu*);
static void tainted_material_tick(Cpu*);
static void tainted_model_draw(Cpu*),tainted_draw_flush(Cpu*);
#ifdef WATER_FOG_R72
static void water_fog_update(Cpu*);
#endif
#ifdef WATER_FOG_TRACE_R56
static void water_fog_trace(Cpu*);
#endif
#ifdef WATER_BLOOM_R47
static void water_bloom_draw(Cpu*);
static void water_bloom_pass(Cpu*);
static void tainted_corrector_draw(Cpu*);
#endif
#ifdef WATER_ENVIRONMENT_R20
static void environment_light(Cpu*),environment_light_delete(Cpu*),environment_actor_light_update(Cpu*);
#endif
static struct {uint32_t rva,detour;const char *name;GuestFn fn;} hooks[]={
    {PATH_RVA,0,"water_stage_alias_path",path_alias},
    {AREA_MAP_RVA,0,"water_stage_area_icons",area_map},
    {WHOLE_MAP_RVA,0,"water_stage_whole_icons",whole_map},
    {WHOLE_UPDATE_RVA,0,"water_survey_full_chart",whole_update},
#ifdef WATER_ENVIRONMENT_R20
    {0x923650,0,"water_scene_camera_light_observer",environment_light},
    {0x923420,0,"water_scene_camera_light_release_observer",environment_light_delete},
    {0x53d554,0,"tainted_source_actor_light_update",environment_actor_light_update},
#endif
#ifdef WATER_BLOOM_R47
    {0x8c9c98,0,"water_source_bloom_draw",water_bloom_draw},
    {0x8afc90,0,"water_source_bloom_pass",water_bloom_pass},
#endif
#ifdef WATER_FOG_TRACE_R56
    {0x8ee1e8,0,"water_fog_constants_observer",water_fog_trace},
#endif
#ifdef WATER_FOG_R72
    {0x8eded4,0,"water_source_fog_update",water_fog_update},
#endif
    {0x8b5178,0,"tainted_source_sun_draw",tainted_sun_draw},
    {0xb0ffc4,0,"tainted_source_water_texture",tainted_material_tick},
    {0x8934fc,0,"tainted_water_model_sort",tainted_model_draw},
    {0x8826fc,0,"tainted_water_queue_sort",tainted_draw_flush},
    {0x8c7058,0,"tainted_source_colour_corrector",tainted_corrector_draw},
};
#define COUNT (sizeof hooks/sizeof hooks[0])
static HANDLE stop_event,worker;
static volatile LONG redirected;
static volatile LONG chart_samples[2][4];
static volatile LONG chart_reveals;

static uint32_t word(uint32_t addr) {
    uint32_t value=0; SIZE_T got=0;
    if(addr<0x1000 || (uint64_t)addr+4>0x100000000ULL)return 0;
    if(!ReadProcessMemory(GetCurrentProcess(),(void*)(0x10000000000ULL+addr),&value,4,&got) || got!=4)return 0;
    return value;
}
static uint32_t quest_id(void) {
    uint32_t q=word(MAIN+0x188ae38), id=q?word(q+0xd68):0;
    q=word(MAIN+0x188ad90); return id?id:(q?word(q+0xe0):0);
}
#ifdef WATER_ENVIRONMENT_R20
#include "water_stage_environment.h"
#include "tainted_sun.h"
#include "tainted_water_sequence.h"
#include "tainted_water_render.h"
#endif
#ifdef WATER_BLOOM_R47
#include "water_bloom_r47.h"
#endif
#ifdef WATER_FOG_TRACE_R56
#include "water_fog_trace_r56.h"
#endif
#ifdef WATER_FOG_R72
#include "water_fog_source_r72.h"
#endif
#include "water_capture_r34.h"
#include "land_resource_scope.h"
static void path_alias(Cpu *c) {
    c->r[3]=land_resource_path_arg(quest_id(),c->r[2],c->r[3]);
    uint32_t k=c->r[2];
    if(c->r[3]==HOST_STAGE && (k==49 || k==54 || k==55 || k==56 || k==58) && (quest_id()==11503u || quest_id()==11584u)) {
        c->r[3]=(quest_id()==11584u?65u:63u);
        if(InterlockedIncrement(&redirected)<=24 && host_log)
            host_log("[WaterStageAlias] quest 299 kind %u host 1 -> folder 62\n",k);
    }
    original(c,MAIN+PATH_RVA);
}
static bool map_inputs(Cpu *c,bool whole,float xyz[3],uint32_t *area) {
    uint32_t ui=c->r[0];SIZE_T got=0;
    *area=whole?c->r[3]:word(ui+0x98);
    return ui>=0x1000 && c->r[1]>=0x1000 && c->r[2]>=0x1000 &&
        *area<2 && word(ui+0x94)==HOST_STAGE && (quest_id()==11503u || quest_id()==11584u) &&
        ReadProcessMemory(GetCurrentProcess(),(void*)(0x10000000000ULL+c->r[1]),xyz,12,&got) &&
        got==12 && isfinite(xyz[0]) && isfinite(xyz[2]);
}
static void map_icons(Cpu *c,bool whole) {
    float xyz[3],xy[2];uint32_t area=0,out=c->r[2];
    bool adapt=map_inputs(c,whole,xyz,&area);
    original(c,MAIN+(whole?WHOLE_MAP_RVA:AREA_MAP_RVA));
    if(!adapt)return;
#ifdef WATER_ENVIRONMENT_R20
    /* Whole-map icon requests also include entities in other areas. Only
     * the UI's current area represents a hunter transition. */
    if(!whole){environment_player_area();environment_summary();}
#endif
    const float *a=water_map_areas[area];
    if(whole) {
        xy[0]=(xyz[0]+a[0]-water_map_bounds[2])*256/water_map_bounds[0]-128;
        xy[1]=(xyz[2]+a[1]-water_map_bounds[3])*256/water_map_bounds[1]-128;
    } else {
        xy[0]=(xyz[0]+a[0]-a[2])*256/a[4]-128;
        xy[1]=(xyz[2]+a[1]-a[3])*256/a[5]-128;
    }
    /* Native callback validated/wrote this output. Keep its remaining outputs
     * and caller CPU; no global record/table mutation or per-icon logging. */
    memcpy((void*)(0x10000000000ULL+out),xy,sizeof xy);
    /* Two samples per map mode/area, no periodic or per-icon disk logging. */
    if(host_log && InterlockedIncrement(&chart_samples[whole?1:0][area])<=2)
        host_log("[WaterStageAlias] chart mode=%s area=%u world=(%.1f,%.1f,%.1f) xy=(%.2f,%.2f)\n",
                 whole?"whole":"area",area,xyz[0],xyz[1],xyz[2],xy[0],xy[1]);
}
static void area_map(Cpu *c){map_icons(c,false);}
static void whole_map(Cpu *c){map_icons(c,true);}
static void whole_update(Cpu *c) {
    uint32_t ui=c->r[0];
    bool ours=ui>=0x1000 && word(ui+0x94)==HOST_STAGE && (quest_id()==11503u || quest_id()==11584u);
    original(c,MAIN+WHOLE_UPDATE_RVA);
    if(!ours)return;
#ifdef WATER_ENVIRONMENT_R20
    environment_player_area();environment_summary();
#endif
    GuestFn visible=lookup(MAIN+GUI_VISIBLE_RVA);
    if(!visible)return;
    /* Native 61BAD4..61BAF8: hide the no-map crop and show the complete chart.
     * The exploration quest grants chart visibility, without changing items,
     * save data, world coordinates, arrow orientation or another quest's UI. */
    uint32_t group=word(ui+0x9c),crop=word(ui+0xa4),full=word(ui+0xa8);
    if(group==UINT32_MAX || crop==UINT32_MAX || full==UINT32_MAX)return;
    Cpu temp=*c;
    temp.r[0]=ui;temp.r[1]=group;temp.r[2]=crop;temp.r[3]=0;
    visible(&temp);
    temp=*c;
    temp.r[0]=ui;temp.r[1]=group;temp.r[2]=full;temp.r[3]=1;
    visible(&temp);
    if(host_log && InterlockedIncrement(&chart_reveals)==1)
        host_log("[WaterStageAlias] survey full chart enabled through native GUI visibility; no inventory edit\n");
}

void f001_stage_bind(
    GuestFn (*p_lookup)(uint32_t),
    void (*p_original)(Cpu*,uint32_t),
    void (*p_log)(const char*,...)) {
    lookup = p_lookup;
    original = p_original;
    host_log = p_log;
}
bool f001_bloom_compiler_install(HMODULE exe){ return water_bloom_compiler_install(exe); }
void f001_bloom_compiler_stop(void){ water_bloom_compiler_stop(); }
void f001_path_alias(Cpu *c){ path_alias(c); }
void f001_area_map(Cpu *c){ area_map(c); }
void f001_whole_map(Cpu *c){ whole_map(c); }
void f001_whole_update(Cpu *c){ whole_update(c); }
void f001_env_light(Cpu *c){ environment_light(c); }
void f001_env_light_del(Cpu *c){ environment_light_delete(c); }
void f001_env_actor_light(Cpu *c){ environment_actor_light_update(c); }
void f001_bloom_draw(Cpu *c){ water_bloom_draw(c); }
void f001_bloom_pass(Cpu *c){ water_bloom_pass(c); }
void f001_fog_update(Cpu *c){ water_fog_update(c); }
void f001_sun_draw(Cpu *c){ tainted_sun_draw(c); }
void f001_material_tick(Cpu *c){ tainted_material_tick(c); }
void f001_model_draw(Cpu *c){ tainted_model_draw(c); }
void f001_draw_flush(Cpu *c){ tainted_draw_flush(c); }
void f001_corrector_draw(Cpu *c){ tainted_corrector_draw(c); }
