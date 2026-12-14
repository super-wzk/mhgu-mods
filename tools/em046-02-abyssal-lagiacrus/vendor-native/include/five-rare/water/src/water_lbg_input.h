/* JP96 type6 token producer285AD8C. Common chooser and aim-owner predicates
 * are inputs from their respective consumers, not guessed from GU buttons. */
#ifndef WATER_LBG_INPUT_H
#define WATER_LBG_INPUT_H
#include <stdint.h>
#include <stdbool.h>
#include <math.h>
typedef struct {bool active;float current,previous;} WaterLbgRInput;
/* JP2868E48 index2. R is exempt from2154428's activation restriction.
 * The release update retains BOTH clocks; saturation sets BOTH to100. */
static inline void water_lbg_r_step(WaterLbgRInput *r,bool held,float source_tick) {
 if(!r->active) {
  r->current=r->previous=0;
  if(held){r->active=true;r->current=r->previous=1;}
 } else if(held) {
  r->previous=r->current;r->current+=source_tick;
  if(r->current>=100)r->current=r->previous=100;
 } else r->active=false;
}
/* GU27F3AC..498 raw direction producer -> JP held direction bits.
 * Keep this local: the shared attack mapper has no direction semantics. */
static inline uint16_t water_lbg_direction_from_gu(uint16_t raw) {
 return ((raw&1)?0x2000:0)|((raw&2)?0x1000:0)|
        ((raw&4)?0x800:0)|((raw&8)?0x400:0);
}
/* JP202C4E0 aliases the second stick to digital aim directions before
 *286B7D4 copies normalized input to REC+1AC. GU27D5C4's raw domain is
 * up/down/left/right at bits20/21/22/23; JP raw bits use another order. */
static inline uint16_t water_lbg_aim_directions(uint16_t dpad,uint32_t second) {
 return water_lbg_direction_from_gu((uint16_t)(dpad|((second>>20)&15)));
}
static inline bool water_lbg_r_aim(const WaterLbgRInput *r,bool held,bool drawn) {
 return held && drawn && (int8_t)(int)r->current>8;
}
typedef struct {uint16_t yaw;int8_t tilt;} WaterLbgAim;
/* JP28A4638 mode0, not GL mode4: diagonal input reduces BOTH speeds.
 * 28D1DB0 narrows to signed8 before clamping, including delta0. */
static inline WaterLbgAim water_lbg_aim_step(WaterLbgAim in,uint32_t tokens,
 unsigned option,float tick) {
 bool up=tokens&1,down=!up && (tokens&2);
 bool left=tokens&4,right=!left && (tokens&8);
 if(option==1 || option==3){bool tmp=up;up=down;down=tmp;}
 if(option==2 || option==3){bool tmp=left;left=right;right=tmp;}
 int yaw=384,tilt=5;
 if((up || down) && (left || right)) {
  yaw=(int)((float)yaw*.7072135806083679f);
  tilt=(int)((float)tilt*.7072135806083679f);
  if(tilt<=0)tilt=1;
 }
 if(left || right)in.yaw=(uint16_t)(int)fmaf(left?(float)yaw:-(float)yaw,tick*.5f,(float)in.yaw);
 int delta=up?tilt:down?-tilt:0;
 int next=(int8_t)(int)fmaf((float)delta,tick*.5f,(float)in.tilt);
 in.tilt=(int8_t)(next>100?100:next < -100?-100:next);
 return in;
}
/* Run the original integer stores at30Hz. Fractional host frames must not
 * each truncate the vertical increment to zero. This clock is ONLY for
 * mode0 angles; R duration, body-pitch delay and animation keep their clocks. */
static inline WaterLbgAim water_lbg_aim_advance(WaterLbgAim in,uint32_t tokens,
 unsigned option,float source_tick,float *remaining) {
 *remaining+=source_tick;
 while(*remaining>=1.f) {
  in=water_lbg_aim_step(in,tokens,option,1.f);
  *remaining-=1.f;
 }
 return in;
}
typedef struct {
 uint16_t held,fresh,angle;
 uint8_t latch;
 bool aim,aim_stick,common4,common8,ammo_switch_locked,common11;
 bool melee_allowed,melee_locked,directional_evade;
} WaterLbgInput;
static inline uint32_t water_lbg_tokens(WaterLbgInput i) {
 uint32_t t=0;
 if(i.aim) {
  if(i.held&0x2000)t|=(1u<<0)|(1u<<12);
  else if(i.held&0x1000)t|=(1u<<1)|(1u<<13);
  if(i.held&0x800)t|=(1u<<2)|(1u<<14);
  else if(i.held&0x400)t|=(1u<<3)|(1u<<15);
 }
 if(i.aim_stick) {
  if(i.angle>=0x2000 && i.angle<=0x6000)t|=1u;
  else if(i.angle>=0xa000 && i.angle<=0xe000)t|=2u;
  if(i.angle>=0x6000 && i.angle<=0xa000)t|=4u;
  else if(i.angle>=0xe000 || i.angle<=0x2000)t|=8u;
 }
 if(i.held&0x2000)t|=1u<<12;else if(i.held&0x1000)t|=1u<<13;
 if(i.held&0x800)t|=1u<<14;else if(i.held&0x400)t|=1u<<15;
 if((i.latch&1) && !i.ammo_switch_locked && !i.common11)t|=1u<<5;
 if(i.latch&2)t|=1u<<4;
 if(!i.melee_locked && (i.common8 || ((i.fresh&0x8000) && i.melee_allowed)))t|=1u<<6;
 if(i.common4){t|=1u<<10;if(i.directional_evade)t|=1u<<17;}
 if(i.held&0x20)t|=1u<<11;
 /* In285B2E8 the source clears common11, not weapon11. */
 return t;
}
static inline uint32_t water_lbg_common_chord(WaterLbgInput i) {
 return (i.held&0x80) && (i.latch&8)?(1u<<12)|(1u<<10)|(1u<<24):0;
}
#endif
