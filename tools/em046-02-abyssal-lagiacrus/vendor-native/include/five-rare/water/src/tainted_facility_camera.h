/* JP96 2193884/2193930 ->21229A8: map14 selects event18/19.
 * Reuse A033's native GU event-camera interface, with m14's own records. */
#include "tainted_facility_camera_source.h"
static uint32_t facility_camera_scratch;
static struct {uint32_t manager;float time;bool active;} facility_camera;
static void facility_camera_end(const char *reason){
    if(!facility_camera.active)return;
    uint32_t manager=read32(MAIN+0x184d750),r=0;
    if(manager==facility_camera.manager){
        uint32_t args[]={manager,0};float blend[]={1};
        call(MAIN+0x1b794,args,2,blend,1,&r);
    }
    facility_camera.active=false;
    if(log_line)log_line("[TaintedFacility] camera-end %s source_time=%.2f\n",reason,facility_camera.time);
}
static void facility_camera_begin(unsigned gun){
    uint32_t manager=read32(MAIN+0x184d750),r=0;
    if(!manager || !facility_camera_scratch)return;
    memcpy((void*)(GB+facility_camera_scratch),tainted_facility_camera_record[gun],64);
    uint32_t args[]={manager,facility_camera_scratch,1};float blend[]={1};
    if(call(MAIN+0x1b08c,args,3,blend,1,&r) && r==1){
        facility_camera.manager=manager;facility_camera.time=0;facility_camera.active=true;
        if(log_line)log_line("[TaintedFacility] camera-begin source_event=%u duration=400 source-units\n",18+gun);
    }
}
static void facility_camera_tick(float dt){
    if(!facility_camera.active)return;
    if(!quest_active() || !s.actor_valid || u8(s.actor+0x1054)!=1){
        facility_camera_end("quest/area change");return;
    }
    facility_camera.time+=dt*.5f;
    if(facility_camera.time>=400)facility_camera_end("source event completed");
}
