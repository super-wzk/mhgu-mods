/* Shared source water plane predicate, reused from the gunlance adapter.
 * Data are the pinned source map's query-class4 triangles, never a Y clamp. */
#include "water_ls_surface_data.h"
static bool water_ls_surface(uint32_t a,float *height) {
    unsigned area=u8(a+0x1054);if(area>=4)return false;
    float x=f32(a+0x40),z=f32(a+0x48);
    for(unsigned i=water_ls_surface_ranges[area];i<water_ls_surface_ranges[area+1];i++) {
        const float *t=water_ls_surface_triangles[i];float side[3];
        for(unsigned k=0;k<3;k++) {
            unsigned n=(k+1)%3;side[k]=(t[2*n]-t[2*k])*(z-t[2*k+1])-(t[2*n+1]-t[2*k+1])*(x-t[2*k]);
        }
        if((side[0]>=0 && side[1]>=0 && side[2]>=0) || (side[0]<=0 && side[1]<=0 && side[2]<=0))
            {*height=water_ls_surface_heights[area];return true;}
    }
    return false;
}
static bool water_ls_near_surface(void) {
    float height,y=f32(s.actor+0x44);
    return water_ls_surface(s.actor,&height) && y>=height-50 && y<=height+50;
}
static bool water_ls_public_owner(void) {
    unsigned group=u16(s.actor+0x2506),slot=u16(s.actor+0x250a);
    return group==512 || group==2048 || (group==1 && (slot==186 || (slot>=18 && slot<=20))) || (group==4 && slot==19);
}
static bool water_ls_public_request(unsigned request,bool *accepted) {
    *accepted=false;uint32_t a=s.actor,r=0,q=read32(MAIN+0x188ad90);unsigned group=1,slot=18;
    if(request==248) {
        if(!invoke(0x2b98dc,a,0,0,0,&r))return false;group=2048;slot=r;
    } else if(request==246) {
        unsigned phase=u8(q+0x50);if(phase!=4 && phase!=5 && phase!=6 && phase!=7 && phase!=9)return true;
        uint32_t special=0,alternate=0,entry=read32(u32(a)+0x270);
        if(!entry || !call(entry,&a,1,NULL,0,&special))return false;
        if(special==1){group=1;slot=186;}
        else {
            entry=read32(u32(a)+0x310);
            if(!entry || !call(entry,&a,1,NULL,0,&alternate))return false;
            group=512;
            if(phase==4 || phase==9)slot=alternate==1?3:2;
            else if(phase==7)slot=alternate==1?10:9;
            else if(alternate==1){group=4;slot=19;}
            else slot=phase==5?4:5;
        }
    }
    if(!release_running())return false;
    water_ls_cancel();stop_water_velocity();s.swimming=false;s.reaction_pending=false;s.clip=~0u;s.pitch=0;
    put32(a+0xfe8,0);orientation(a,0);*(uint8_t*)(GB+a+0x2505)=0;
    if(!invoke(0x2831e0,a,group,slot,0,&r))return false;
    ls.public_active=true;*accepted=true;return true;
}
