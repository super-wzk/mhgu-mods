/* JP96 286B284..286B38C. Type11's independent weapon-token producer. */
static uint32_t water_db_tokens(unsigned latch,uint16_t fresh,unsigned magnitude,uint16_t angle) {
    uint32_t out=0;
    if(fresh&0x80)out|=1u<<5;
    if(latch&11)out|=1u<<8;
    if(latch&8)out|=(1u<<7)|(1u<<3)|(1u<<6);
    if(latch&1)out|=(1u<<0)|(1u<<9)|(1u<<4)|(1u<<6);
    else if(latch&2)out|=(1u<<10)|(1u<<(magnitude>=50 && angle>=0x638e && angle<=0x9c72?2:1));
    return out;
}
