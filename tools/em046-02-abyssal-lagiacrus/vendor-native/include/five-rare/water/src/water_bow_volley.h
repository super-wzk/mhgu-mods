/* Ordinary source2188FE8 ->27FAFA8 ->27F7DC0 -> native factory.
 * Body input and inventory remain owners of the firing event and its one
 * coating payment. This function never charges by arrow count or cancels
 * arrows already in flight when the body action ends. */
#include "../build/weapon-bow/native-resources/water_bow_native_resources.h"
typedef struct {unsigned attempted,created,mask;uint32_t object[5];float anchor[3];} WaterBowNativeVolley;
static uint32_t bow_native_geometry_resource;
static uint32_t bow_native_arc_geometry_resource;
static inline bool water_bow_native_geometry_load(const char *path,uint32_t *resource) {
    if(*resource)return true;
    uint32_t type=0,manager=read32(MAIN+0x2126a64),r=0;
    uint32_t fn=manager?read32(read32(manager)+0x30):0;
    if(!active_cpu || in_call || !fn || !invoke(0x16a4b8,0,0,0,0,&type) || !type)return false;
    uint32_t sp=active_cpu->r[13],out=(sp-64)&~15u;
    if(!span(out,64))return false;
    uint8_t saved[64];memcpy(saved,(void*)(GB+out),64);
    memcpy((void*)(GB+out),path,strlen(path)+1);active_cpu->r[13]=out;
    uint32_t args[]={manager,type,out,1};
    bool ok=call(fn,args,4,NULL,0,&r);
    memcpy((void*)(GB+out),saved,64);active_cpu->r[13]=sp;
    if(!ok || !r)return false;
    if((read32(r+0x50)&0x51)!=1){invoke(0x887660,r,0,0,0,&type);return false;}
    *resource=r;return true;
}
static inline bool water_bow_native_ready(void) {
    return water_bow_native_geometry_load("shell\\water\\bow_hitsize",&bow_native_geometry_resource);
}
static inline bool water_bow_native_arc_ready(void) {
    return water_bow_native_geometry_load("shell\\water\\bow_arc_hitsize",&bow_native_arc_geometry_resource);
}
static inline bool water_bow_native_volley(const WaterBowNativeLaunch *resolved,
        const WaterBowOrigin *origin,unsigned mask,WaterBowNativeVolley *result) {
    *result=(WaterBowNativeVolley){0};
    unsigned shot=resolved->damage.shot_index;
    if(shot>=15 || resolved->damage.charge>=4 || resolved->damage.coating>=9)return false;
    const WaterBowVolley *volley=&water_bow_volleys[shot];
    bool ok=true;
    for(unsigned i=0;i<volley->count;i++) {
        if(!(mask&(1u<<i)))continue;
        const WaterBowArrowSpec *arrow=&volley->arrow[i];
        WaterBowNativeLaunch next=*resolved;
        next.variant=water_bow_native_variants[arrow->type];
        /* Source27FB018/30: shared actor roll * (2*slot+1), wrapped16.
         * All arrows in the volley share the actor roll; no RNG advance. */
        uint16_t serial=(uint16_t)(next.damage.random*(2u*arrow->slot+1));
        uint32_t object=0;result->attempted++;
        if(water_bow_native_submit_ordinary(&next,origin,arrow->type,next.damage.charge,
                arrow->slot,arrow->yaw,serial,next.damage.flags,&object))
            {result->object[result->created++]=object;result->mask|=1u<<i;}
        else ok=false;
    }
    return ok;
}
static inline bool water_bow_native_fire_ordinary_at(uint32_t actor,unsigned shot,unsigned charge,
        unsigned coating,uint32_t source_record_boost,uint16_t pitch,uint16_t yaw,int8_t aim,
        const float *anchor,unsigned mask,WaterBowNativeVolley *result) {
    *result=(WaterBowNativeVolley){0};
    if(shot>=15 || charge>=4 || coating>=9 || !water_bow_native_ready())return false;
    WaterBowNativeLaunch resolved={.owner=actor,.geometry=bow_native_geometry_resource,.live_equipment=true};
    const WaterBowVolley *volley=&water_bow_volleys[shot];
    unsigned family=water_bow_arrow_params[volley->arrow[0].type].kind;
    if(!water_bow_equipment_capture(actor,family,shot,charge,coating,source_record_boost,&resolved.damage))return false;
    uint32_t fn=read32(read32(actor)+0x7e8),native11=0;
    if(!fn || !call(fn,&actor,1,NULL,0,&native11))return false;
    resolved.request11=(uint8_t)native11;
    resolved.request18=resolved.damage.arrow_power;
    resolved.request1c=water_bow_native_coating(coating);
    resolved.charge=(uint8_t)(charge+1);resolved.shot=(uint8_t)(shot+1);
    WaterBowOrigin origin;
    if(anchor) {
        origin=(WaterBowOrigin){.pitch=pitch,.yaw=yaw,.aim=aim,.underwater=true};
        memcpy(origin.matrix+12,anchor,12);
    } else if(!water_bow_native_origin(actor,pitch,yaw,aim,&origin))return false;
    bool ok=water_bow_native_volley(&resolved,&origin,mask,result);
    memcpy(result->anchor,origin.matrix+12,12);return ok;
}
static inline bool water_bow_native_fire_ordinary(uint32_t actor,unsigned shot,unsigned charge,
        unsigned coating,uint32_t boost,uint16_t pitch,uint16_t yaw,int8_t aim,WaterBowNativeVolley *result) {
    return water_bow_native_fire_ordinary_at(actor,shot,charge,coating,boost,pitch,yaw,aim,NULL,31,result);
}
static inline bool water_bow_native_fire_arc_at(uint32_t actor,unsigned arc,unsigned charge,
        unsigned coating,uint32_t source_record_boost,uint16_t pitch,uint16_t yaw,int8_t aim,
        const float *anchor,WaterBowNativeVolley *result) {
    *result=(WaterBowNativeVolley){0};
    if(arc>=3 || charge>=4 || coating>=9 || !water_bow_native_arc_ready())return false;
    WaterBowNativeLaunch launch={.kind=WATER_BOW_ARC_PARENT,.owner=actor,
        .geometry=bow_native_arc_geometry_resource,.variant=water_bow_native_arc_parents[arc],
        .live_equipment=true};
    if(!water_bow_equipment_capture(actor,4,arc,charge,coating,source_record_boost,&launch.damage))return false;
    launch.damage.special_mode=true;
    uint32_t fn=read32(read32(actor)+0x7e8),native11=0;
    if(!fn || !call(fn,&actor,1,NULL,0,&native11))return false;
    launch.request11=(uint8_t)native11;launch.request18=launch.damage.arrow_power;
    launch.request1c=water_bow_native_coating(coating);
    launch.charge=(uint8_t)(charge+1);launch.shot=(uint8_t)(arc+1);
    WaterBowSpecialOrigin origin={.pitch=pitch,.yaw=yaw,.roll=(uint16_t)u32(actor+0xff0),.aim=aim};
    memcpy(origin.position,(void*)(GB+actor+0x40),12);
    water_bow_launch_special(&launch.flight,&origin,16+arc,charge,launch.damage.random,launch.damage.flags);
    if(anchor) {memcpy(launch.flight.position,anchor,12);memcpy(launch.flight.previous_position,anchor,12);}
    memcpy(result->anchor,launch.flight.position,12);result->attempted=1;
    if(!water_bow_native_submit(&launch,result->object))return false;
    result->created=1;result->mask=1;return true;
}

static inline bool water_bow_native_fire_arc(uint32_t actor,unsigned arc,unsigned charge,
        unsigned coating,uint32_t boost,uint16_t pitch,uint16_t yaw,int8_t aim,WaterBowNativeVolley *result) {
    return water_bow_native_fire_arc_at(actor,arc,charge,coating,boost,pitch,yaw,aim,NULL,result);
}
