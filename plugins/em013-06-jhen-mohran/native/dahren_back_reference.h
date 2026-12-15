/* Generated research data. No GU writes. All item and bone IDs are MH4U source IDs. */
#ifndef DAHREN_BACK_REFERENCE_H
#define DAHREN_BACK_REFERENCE_H
#include <stdint.h>
#include <stdbool.h>
typedef struct { uint16_t bone; float xyz[3]; } DahrenSourceAnchor;
static const DahrenSourceAnchor dahren_anchors[11] = {
  {100,{0x0.0p+0f,0x0.0p+0f,0x0.0p+0f}},
  {100,{0x1.f400000000000p+7f,0x1.5e00000000000p+8f,-0x1.6800000000000p+6f}},
  {2,{-0x1.2480000000000p+9f,0x1.8600000000000p+8f,-0x1.9000000000000p+6f}},
  {4,{0x1.8400000000000p+6f,0x1.fc00000000000p+8f,0x1.3b00000000000p+9f}},
  {140,{-0x1.6400000000000p+7f,0x1.9000000000000p+8f,0x1.e000000000000p+4f}},
  {141,{0x1.9000000000000p+7f,0x1.4a00000000000p+8f,-0x1.4000000000000p+3f}},
  {143,{-0x1.2c00000000000p+7f,0x1.4a00000000000p+8f,-0x1.6800000000000p+6f}},
  {144,{0x1.cc00000000000p+7f,0x1.2c00000000000p+8f,-0x1.4000000000000p+3f}},
  {4,{-0x1.4400000000000p+7f,0x1.8400000000000p+8f,0x1.0200000000000p+7f}},
  {4,{0x0.0p+0f,-0x1.9000000000000p+5f,0x1.4500000000000p+9f}},
  {100,{0x1.4a00000000000p+8f,0x1.5e00000000000p+8f,-0x1.e000000000000p+6f}},
};
typedef struct { uint8_t weight, qty; uint16_t source; } DahrenSourceDrop;
static const DahrenSourceDrop dahren_drops[7][3][7] = {
 {
  {{52,1,650},{30,1,652},{15,1,656},{3,1,659},{255,0,0}},
  {{46,1,651},{28,1,653},{10,1,652},{12,1,657},{4,1,659},{255,0,0}},
  {{46,1,1493},{28,1,1494},{10,1,653},{12,1,1495},{4,1,1497},{255,0,0}},
 },
 {
  {{52,1,650},{30,1,652},{15,1,656},{3,1,659},{255,0,0}},
  {{46,1,651},{28,1,653},{10,1,652},{12,1,657},{4,1,659},{255,0,0}},
  {{46,1,1493},{28,1,1494},{10,1,653},{12,1,1495},{4,1,1497},{255,0,0}},
 },
 {
  {{15,1,652},{10,1,650},{54,1,210},{21,1,658},{255,0,0}},
  {{15,1,653},{10,1,651},{7,1,218},{54,1,210},{14,1,658},{255,0,0}},
  {{12,1,1494},{10,1,1493},{8,1,1636},{35,1,218},{35,1,658},{255,0,0}},
 },
 {
  {{1,1,659},{49,1,652},{15,1,317},{35,1,810},{255,0,0}},
  {{2,1,659},{40,1,653},{20,1,652},{15,1,317},{23,1,810},{255,0,0}},
  {{2,1,1497},{40,1,1494},{20,1,653},{15,1,1619},{23,1,810},{255,0,0}},
 },
 {
  {{10,1,650},{15,1,652},{25,1,210},{50,1,658},{255,0,0}},
  {{10,1,651},{15,1,653},{25,1,218},{50,1,658},{255,0,0}},
  {{10,1,1493},{10,1,1494},{15,1,1636},{65,1,658},{255,0,0}},
 },
 {
  {{100,1,177},{255,0,0}},
  {{100,1,177},{255,0,0}},
  {{12,1,1494},{10,1,1493},{8,1,1636},{15,1,218},{20,1,1817},{35,1,658},{255,0,0}},
 },
 {
  {{100,1,177},{255,0,0}},
  {{100,1,177},{255,0,0}},
  {{10,1,1493},{10,1,1494},{15,1,1636},{65,1,1817},{255,0,0}},
 },
};
/* A zero mapping is unresolved. Do not register a table on failure. */
typedef uint16_t (*DahrenItemMap)(uint16_t);
static inline unsigned dahren_pack_drops(unsigned param, unsigned rank, DahrenItemMap map, uint8_t *dst, unsigned capacity) {
 if (!map || !dst || param>=7 || rank<1 || rank>3) return 0;
 const DahrenSourceDrop *p=dahren_drops[param][rank-1];
 unsigned used=0;
 for (; capacity-used>=4; ++p) {
   uint16_t id=p->weight==255 ? 0 : map(p->source);
   if (p->weight!=255 && !id) return 0;
   dst[used++]=p->weight; dst[used++]=p->qty;
   dst[used++]=(uint8_t)id; dst[used++]=(uint8_t)(id>>8);
   if (p->weight==255) return used;
 } return 0;
}
/* Source 0x82AE88: supply the output of RNG stream 1, once per attempt.
   Commit the returned bit to the used mask only after the slot resolves. */
static inline unsigned dahren_pick_anchor(unsigned pass, uint16_t random16, uint32_t used, bool alternate) {
 if (pass>=4) return 0;
 uint32_t bit=alternate ? 0x1000u : 1u; unsigned n=0,ids[7];
 for(unsigned i=1;i<=7;++i) if (!(used & (bit<<i))) ids[n++]=i;
 if (n<=1) return 0;
 uint32_t t=((uint32_t)random16-0xfffea819u)>>pass;
 return ids[(uint16_t)(13u*t)%n];
}
/* Projection window at 0x6821BC. Inputs are source time and authority result. */
typedef struct { float above, distance; } DahrenBackRay;
static inline DahrenBackRay dahren_back_ray(float factor, bool attached, bool authority, unsigned source_kind) {
 if(factor<1.f) return (DahrenBackRay){50.f,-80.f};
 float up=50.f*factor;
 float down=!attached?30.f:authority?60.f:(source_kind==0x18 || source_kind==0x53)?300.f:120.f;
 return (DahrenBackRay){up,-down-up};
}
/* Monotone source playback only. Pass the actual MH4U motion, never a GU slot. */
static inline unsigned dahren_back_input(bool deck, unsigned action_class, unsigned motion, float end_frame) {
 if(action_class==11) return 8;
 if(deck) { switch(motion) {
 case 0x0002: return 8;
 case 0x0012: return 2;
 case 0x0013: return 2;
 case 0x0202: return end_frame < 260.f ? 0 : 9;
 case 0x0205: return 8;
 case 0x0207: return end_frame < 370.f ? 0 : 8;
 case 0x0208: return end_frame < 80.f ? 0 : 8;
 case 0x020B: return 9;
 case 0x020E: return end_frame < 370.f ? 0 : 8;
 case 0x0210: return end_frame < 260.f ? 0 : 9;
 case 0x0211: return 8;
 case 0x0212: return 8;
 case 0x0213: return 8;
 case 0x0214: return 8;
 case 0x0215: return 8;
 case 0x0218: return 9;
 case 0x0219: return 9;
 case 0x021A: return end_frame < 312.f ? 0 : 9;
 case 0x021B: return end_frame < 312.f ? 0 : 9;
 case 0x021C: return end_frame < 320.f ? 0 : 9;
 case 0x021D: return end_frame < 320.f ? 0 : 9;
 default: return 0; } }
 else { switch(motion) {
 case 0x0038: return 8;
 case 0x0232: return end_frame < 130.f ? 0 : 9;
 case 0x0233: return end_frame < 210.f ? 0 : 9;
 case 0x0234: return end_frame < 280.f ? 0 : 9;
 case 0x0236: return end_frame < 130.f ? 0 : 9;
 case 0x0333: return 8;
 case 0x0334: return end_frame < 230.f ? 10 : 8;
 case 0x0335: return 8;
 case 0x0336: return 10;
 case 0x0337: return end_frame < 40.f ? 0 : 8;
 case 0x033C: return 11;
 default: return 0; } }
}
static inline unsigned dahren_back_mask(unsigned input, unsigned mask) {
 if(input!=0 && input!=2 && input!=11) return input;
 if(input) { switch(mask & 0xc0u) {
 case 0: input=0; break; case 0x40: input+=2; break; case 0x80: input+=4; break; default: break; }}
 return input+((mask>>8)&1u);
}
#endif
