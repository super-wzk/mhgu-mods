/* JP2859A40 installs contact1 on entry. Its source shape0 is byte-identical
 * to GU type6 shape0; GU's own normal melee118DA7C uses template1/kind0.
 * The source LMT has no hit events: retain the native timed contact update. */
#include "../build/weapon-lightbowgun/motion-development/water_lbg_melee_data.h"
#include "../build/weapon-heavybowgun/motion-development/water_hbg_melee_data.h"
static void water_lbg_melee_clear(void) {
    if(lbg.melee_contact_owned && u16(s.actor+0x3054)==lbg.melee_contact_serial)
        *(uint8_t*)(GB+s.actor+0x3025)=0;
    lbg.melee_contact_owned=false;
}
static bool water_lbg_melee_submit(void) {
    uint32_t native=0,r=0;
    if(!u32(s.actor+0x319c) ||
       !invoke(0x2a8a88,s.actor,1,0,0,&native) || !span(native,56))return false;
    memcpy((void*)(GB+scratch+448),(void*)(GB+native),56);
    const unsigned char *mask=water_hbg_type(s.actor)?water_hbg_melee_mask:water_lbg_melee_mask;
    const unsigned char *row=water_hbg_type(s.actor)?water_hbg_melee_row:water_lbg_melee_row;
    for(unsigned i=0;i<56;i++)if(mask[i])
        *(uint8_t*)(GB+scratch+448+i)=row[i];
    lbg.melee_row_override=true;
    bool ok=invoke(0x2b7240,s.actor,0,1,0,&r);
    lbg.melee_row_override=false;
    if(ok) {
        lbg.melee_contact_owned=true;lbg.melee_contact_serial=u16(s.actor+0x3054);
        *(uint8_t*)(GB+s.actor+0x3026)=255;
    }
    return ok;
}
