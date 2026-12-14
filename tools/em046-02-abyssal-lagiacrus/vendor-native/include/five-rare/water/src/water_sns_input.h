#ifndef WATER_SNS_INPUT_H
#define WATER_SNS_INPUT_H
/* JP286A8B4: type1's own weapon bank. Direction is REC180 relative. */
static inline uint32_t water_sns_tokens(unsigned latch,uint16_t fresh,uint16_t held,
                                      unsigned magnitude,uint16_t direction) {
    uint32_t t=0;
    if((held&0x80) && (fresh&0x200))t|=1u<<21;
    if(fresh&0x8000)t|=(1u<<3)|(1u<<15)|(1u<<19)|(1u<<8)|(1u<<20);
    if(latch&11)t|=1u<<9;
    if(latch&8)t|=(1u<<7)|(1u<<25);
    if(latch&1)t|=(1u<<0)|(1u<<6)|(1u<<13)|(1u<<14)|(1u<<5);
    if(latch&3)t|=(1u<<17)|(1u<<18);
    if(latch&2) {
        t|=(1u<<12)|(1u<<11)|(1u<<24);
        if(held&0x80)t|=1u<<10;
        t|=magnitude>=12000?1u<<1:1u<<2;
    }
    if((latch&3) && magnitude>=50 && direction>=0xaaab && direction<=0xd555)t|=1u<<15;
    if((held&0x80) && (latch&1))t|=1u<<16;
    return t;
}
#endif
