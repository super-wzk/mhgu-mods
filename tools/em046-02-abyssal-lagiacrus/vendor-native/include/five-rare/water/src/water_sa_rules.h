#ifndef WATER_SA_RULES_H
#define WATER_SA_RULES_H
#include <stdint.h>
#include <stdbool.h>
static inline unsigned water_sa_counter_after(unsigned before,unsigned after) {
 return after==(uint8_t)(before+1) && after>30?0:after;
}
/* JP96 286AEA4..B084. The direction predicate is 286A564(10000000),
 * not a shoulder test. Token32 comes from fresh8000/the source shortcut. */
static inline uint64_t water_sa_tokens(unsigned latch,uint16_t fresh,bool direction,bool shortcut) {
 uint64_t t=0;
 if(fresh&0x80)t|=(1ull<<0)|(1ull<<5);
 if(fresh&0x40)t|=1ull<<9;
 if(latch&11)t|=(1ull<<13)|(1ull<<31);
 if(latch&8)t|=(1ull<<3)|(1ull<<25)|(1ull<<4)|(1ull<<1)|(1ull<<10)|(1ull<<19)|(1ull<<6);
 if(latch&1) {
  t|=(1ull<<14)|(1ull<<15)|(1ull<<27)|(1ull<<28)|(1ull<<21)|(1ull<<1)|(1ull<<10)|(1ull<<19)|(1ull<<16)|(1ull<<23)|(1ull<<20)|(1ull<<7);
  if(direction)t|=1ull<<8;
 }
 if(latch&2)t|=(1ull<<2)|(1ull<<11)|(1ull<<24)|(1ull<<12)|(1ull<<18)|(1ull<<22)|(1ull<<17);
 if((fresh&0x8000) || shortcut) {
  t|=(1ull<<4)|(1ull<<3)|(1ull<<19)|(1ull<<32)|(1ull<<21);
  if(direction)t|=1ull<<8;
 }
 return t;
}
/* JP285DE70: skills193 and194 change positive increments only. Their
 * effective source identities are supplied by the equipment adapter. */
static inline int water_sa_gauge_add(int gauge,int delta,bool skill193,bool skill194) {
 float gain=(float)delta;
 if(delta>0)gain*=skill193?1.2f:skill194?.8f:1.f;
 int value=(int16_t)(gauge+(int16_t)(int)gain);
 return value<0?0:value>100?100:value;
}
static inline unsigned water_sa_gauge_class(int gauge,bool can_restore) {
 return gauge>=44?0:gauge>=42?1:gauge>0?2:can_restore?4:3;
}
static inline bool water_sa_restore_allowed(unsigned group,int health,unsigned type,bool drawn,bool sword) {
 return group!=8 && health>0 && type==8 && (!drawn || !sword);
}
/* JP2849154. Sharpness colour AFB is shared with 285EF4C. */
static inline unsigned water_sa_feedback_action(unsigned request,bool sword,unsigned sharp,unsigned grade) {
 bool fixed=(request>=77 && request<=82) || request==89 || (sword && sharp>=2);
 if(fixed)return 0;
 if(grade==0 || grade==5)return 1;
 return grade==1?2:0;
}
#endif
