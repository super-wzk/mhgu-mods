#ifndef WATER_LANCE_RULES_H
#define WATER_LANCE_RULES_H
/* JP286AB1C..AC90. Movement query28696A4 uses magnitude, not angle. */
static uint32_t water_lance_tokens(unsigned latch,uint16_t fresh,uint16_t held,unsigned magnitude) {
 uint32_t t=0;
 if(fresh&0x40)t|=1u<<3;
 if(fresh&0x8000)t|=1u<<2;
 if(latch&11)t|=1u<<8;
 if(latch&8)t|=(1u<<12)|(1u<<13);
 if(latch&1) {
  t|=(1u<<0)|(1u<<1)|(1u<<4)|(1u<<15)|(1u<<18);
  if(held&0x80)t|=1u<<(magnitude>=12000?14:7);
 }
 if(latch&2)t|=(1u<<4)|(1u<<5)|(1u<<6);
 if(held&0x80){if(latch&2)t|=(1u<<10)|(1u<<16);}
 else t|=1u<<11;
 if((held&0x80) && (latch&8))t|=1u<<19;
 return t;
}
/* JP288544C..5598 ->286A564/28698F0. These are held stick sectors;
 * the movement gate is12000 and the sector gate is50. Left wins at
 * inclusive boundaries, as in the original branch order. */
static uint16_t water_lance_rush_yaw(uint16_t yaw,uint16_t direction,unsigned magnitude,float tick) {
 if(magnitude<12000)return yaw;
 unsigned step=(unsigned)(int)(128.f*tick*.5f);
 if(water_gl_angle_in(direction,0x6000,0xa000))return (uint16_t)(yaw+step);
 if(water_gl_angle_in(direction,0xe000,0x2000))return (uint16_t)(yaw-step);
 return yaw;
}
#endif
