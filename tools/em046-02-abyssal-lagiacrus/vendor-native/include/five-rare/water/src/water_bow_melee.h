/* Source28612C0 player contact construction through the existing GU service.
 * The borrowed scratch row exists only during synchronous2B7240. */
#include "../build/weapon-bow/melee/water_bow_melee_data.h"
static uint32_t bow_melee_geometry;
static void water_bow_melee_clear(void) {
    if(bow.contact_owned && u16(s.actor+0x3054)==bow.contact_serial)
        *(uint8_t*)(GB+s.actor+0x3025)=0;
    bow.contact_owned=false;bow.contact_feedback=false;
}
static bool water_bow_melee_ready(void) {
    if(bow_melee_geometry)return true;
    uint32_t type=0,manager=read32(MAIN+0x2126a64),r=0;
    uint32_t fn=manager?read32(read32(manager)+0x30):0;
    if(!active_cpu || in_call || !fn || !invoke(0x16a4b8,0,0,0,0,&type) || !type)return false;
    uint32_t sp=active_cpu->r[13],out=(sp-64)&~15u;
    if(!span(out,64))return false;
    uint8_t saved[64];memcpy(saved,(void*)(GB+out),64);
    static const char path[]="player\\hit\\water\\bow_melee";
    memcpy((void*)(GB+out),path,sizeof path);active_cpu->r[13]=out;
    uint32_t args[]={manager,type,out,1};
    bool ok=call(fn,args,4,NULL,0,&r);
    memcpy((void*)(GB+out),saved,64);active_cpu->r[13]=sp;
    if(!ok || !r)return false;
    if((read32(r+0x50)&0x51)!=1){invoke(0x887660,r,0,0,0,&type);return false;}
    bow_melee_geometry=r;return true;
}
static bool water_bow_melee_submit(unsigned row,unsigned flags) {
    uint32_t native=0,r=0;
    if(row<2 || row>3 || flags!=7 || !water_bow_melee_ready() ||
       !invoke(0x2a8a88,s.actor,0,0,0,&native) || !span(native,56))return false;
    water_bow_melee_clear();
    uint8_t saved[56];memcpy(saved,(void*)(GB+scratch+448),56);
    for(unsigned i=0;i<56;i++)*(uint8_t*)(GB+scratch+448+i)=
        water_bow_melee_mask[i]?water_bow_melee_rows[row-2][i]:u8(native+i);
    bow.row_override=true;
    uint32_t geometry=u32(s.actor+0x319c);put32(s.actor+0x319c,bow_melee_geometry);
    bool ok=invoke(0x2b7240,s.actor,0,0,0,&r);
    put32(s.actor+0x319c,geometry);bow.row_override=false;
    memcpy((void*)(GB+scratch+448),saved,56);
    if(ok) {
        bow.contact_owned=true;bow.contact_serial=u16(s.actor+0x3054);
        *(uint8_t*)(GB+s.actor+0x3026)=255;
    }
    return ok;
}
