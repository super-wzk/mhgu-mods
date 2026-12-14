#include "water_db_element.h"
/* JP28EB740 replaces GU11BAD38 only during our native contact constructor.
 * Generic equipment, sharpness and skill processing still precede this call. */
static void water_db_damage_hook(Cpu *c) {
    uint32_t a=c->r[0],contact=c->r[1];unsigned flags=c->r[3];
    if(!water_db_type(a) || !db.row_override || a!=s.actor ||
       (contact!=a+0x3020 && contact!=a+0x30d8)) {
        original(c,MAIN+0x11bad38);return;
    }
    Cpu *old=active_cpu;bool nested=in_call;active_cpu=c;in_call=false;
    if((flags&2) && (water_db_modes(a)&1)) {
        *(int16_t*)(GB+contact+0x38)=(int16_t)((int16_t)u16(contact+0x38)*1.15f);
        putf(contact+0x64,0);putf(contact+0x68,18);
    }
    uint32_t element=u32(contact+0x48);float strength=u16(contact+0x50);
    if(element&0x202f7) {strength*=.7f;if(flags&0x200)strength*=.7f;}
    /* Native property18 is the secondary-element predicate, not a mode bit.
     * JP selects primary on joint12 and secondary on joint8. The generic
     * constructor's strength is truncated before JP285F280's second pass. */
    uint32_t property=read32(read32(a)+0x15c),secondary=0,args[]={a,18};
    if(property && call(property,args,2,NULL,0,&secondary) && secondary) {
        uint32_t selected=0,selection[]={a,db.contact_slot==0?18u:17u};
        if(call(property,selection,2,NULL,0,&selected) && selected>=1 && selected<=5) {
            uint32_t query[]={a,scratch+688,scratch+696,db.contact_slot==0?1u:0u,0,0,0},result=0;
            if(call(MAIN+0x2acfb8,query,7,NULL,0,&result)) {
                element=u32(scratch+688);put32(contact+0x48,element);put32(contact+0x4c,u32(scratch+692));
                strength=water_db_element_second(a,element,(int16_t)strength);
            }
        }
        if(element&0x202f7){strength=(int16_t)(strength*.7f);if(flags&0x200)strength=(int16_t)(strength*.7f);}
    }
    *(uint16_t*)(GB+contact+0x50)=(uint16_t)strength;
    put32(a+0x3364+4*db.contact_slot,(water_db_modes(a)>>1)&1);
    active_cpu=old;in_call=nested;c->r[0]=0;
}
