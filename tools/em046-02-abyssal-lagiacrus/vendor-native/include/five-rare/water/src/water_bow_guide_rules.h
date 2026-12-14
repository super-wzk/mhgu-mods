/* JP96 2361774. Fifteen world bone matrices, not a land reticle. */
#ifndef WATER_BOW_GUIDE_RULES_H
#define WATER_BOW_GUIDE_RULES_H
#include "water_bow_flight.h"
#include "../build/weapon-bow/guide/water_bow_guide_data.h"
typedef struct {float clock;unsigned phase;} WaterBowGuide;
static inline unsigned water_bow_guide_index(float radians) {
    float f=fmaf(radians,651.89862060546875f,12582912.f);
    uint32_t b;memcpy(&b,&f,4);return b&4095u;
}
static inline bool water_bow_guide_gate(unsigned request,unsigned motion,float frame,bool blending,bool held_r,bool drawn) {
    if(!drawn || motion==1054)return false;
    /* JP2855CC8 rejects285D980(kind2,30,0), which is frame<30.
     * The ordinary guide appears once the draw-entry reaches frame30. */
    if((request>=2 && request<=7) || (request>=20 && request<=25))return held_r && (motion==1105 || motion==1154) && frame>=30.f;
    if(request==11 || request==12 || request==29 || request==30)return held_r && !blending;
    return (request==13 || request==31) && motion==1053;
}
static inline uint32_t water_bow_guide_step(WaterBowGuide *s,unsigned type,unsigned level,
        const float bone[16],float tick,float matrices[15][16]) {
    s->clock+=tick;if(s->clock>=48.f){s->clock=0;s->phase=(s->phase+1)&1;}
    float horizontal=water_bow_source_sqrt(fmaf(bone[0],bone[0],bone[2]*bone[2]));
    uint16_t pitch=(uint16_t)(int32_t)(((atan2f(-bone[1],horizontal)*65536.f)/6.2831854820251465f)+.5f);
    uint16_t yaw=(uint16_t)(int32_t)(((atan2f(bone[0],bone[2])*65536.f)/6.2831854820251465f)+.5f);
    unsigned p=water_bow_guide_index(((float)pitch*6.2831854820251465f)*.0000152587890625f);
    unsigned y=water_bow_guide_index(((float)yaw*6.2831854820251465f)*.0000152587890625f);
    float sp=water_bow_guide_sine[p],cp=water_bow_guide_sine[(p+1024)&4095];
    float sy=water_bow_guide_sine[y],cy=water_bow_guide_sine[(y+1024)&4095];
    const WaterBowArrowParam *a=&water_bow_arrow_params[type];const float *c=water_bow_charge_params[level];
    float speed=(a->p4+c[0])*.8f,gravity=a->pc+c[2];
    float dx=(sy*cp)*speed,dy=-sp*speed,dz=(cy*cp)*speed;
    float position[3]={bone[12],bone[13],bone[14]};int delay=a->p1c;unsigned node=0;
    float vertical=(int16_t)pitch<0?1.25f:.7f;
    for(unsigned i=0;i<32;i++) {
        if(!(i&1)) {
            float *m=matrices[node++];memset(m,0,64);m[0]=m[5]=2;m[10]=m[15]=1;
            memcpy(m+12,position,12);if(node==15)break;
        }
        position[0]+=dx;position[1]=fmaf(dy,vertical,position[1]);position[2]+=dz;
        if(delay<0)dy-=gravity;else delay--;
    }
    unsigned t=water_bow_guide_index(s->clock*.2617993950843811f);
    int pulse=(int)(water_bow_guide_sine[t]*63.f);
    if(s->phase)return 0xc0404000u|(uint8_t)(pulse+0xb0);
    unsigned v=(uint8_t)(pulse+0xa0);return 0xc0400000u|(v<<8)|v;
}
#endif
