/* Source visual children: init09B93344..9355C, update09B95F08..96D68.
 * Three children for3/5: sphere,sphere,sprite. Subtype8 adds fixed landing ring.
 * Input landing is the resolved SOURCE map anchor (+20Y), not projectile XYZ.
 * Child allocation/render parent lifetime are external; no entity movement.
 */
#include "build/projectile-timeline/fu_projectile_curves.h"
typedef unsigned char VC8;
typedef unsigned short VC16;
#define VC(t,p,o) (*(t *)((unsigned char *)(p)+(o)))
typedef struct {unsigned subtype;float owner_scale,landing[3];unsigned random[3];} ShenVisualSeed;
typedef struct {float position[4];unsigned pitch,yaw;} ShenVisualStep;
unsigned shen_projectile_children_init(void *children,const ShenVisualSeed *in) {
    if(!children || !in || (in->subtype!=3 && in->subtype!=5 && in->subtype!=8))return 0;
    unsigned count=in->subtype==8?4:3;
    for(unsigned i=0;i<count;i++) {
        unsigned char *c=(unsigned char *)children+96*i;
        VC(short,c,0x4c)=0;VC(VC8,c,0)=i;VC(VC8,c,0x5b)=0;
        VC(float,c,0x40)=in->owner_scale*5.f;
        VC(VC8,c,1)=VC(VC8,c,0x5a)=1;
        for(unsigned j=0;j<6;j++)VC(VC16,c,0x4e + 2*j)=0;
        if(i==0) {
            VC(VC8,c,0)=1;VC(VC8,c,0x5b)=1;VC(VC16,c,0x54)=0x1222;VC(VC16,c,0x56)=0x234;
        } else if(i==1) {
            VC(float,c,0x40)*=.9f;VC(VC16,c,0x54)=(VC16)-0xace;VC(VC16,c,0x56)=(VC16)-0x40d;
        } else if(i==2)VC(VC8,c,0)=0;
        else {
            VC(VC8,c,0)=2;VC(VC16,c,0x4e)=0x4000;
            for(unsigned j=0;j<3;j++)VC(float,c,0x10+4*j)=in->landing[j];
        }
        if(i<2) {
            unsigned random=in->random[i];
            for(unsigned j=0;j<3;j++)VC(VC16,c,0x4e + 2*j)=(random<<(4*j))&0xf000;
            VC(VC8,c,1)=0;
        } else if(i==2)VC(VC16,c,0x52)=in->random[2];
        VC(unsigned,c,0x44)=0; /* allocation is a separate GU responsibility */
    }
    return count;
}
/* Returns mask of children submitted this source update. Expired children
 * keep their previous values and are no longer submitted, as in FU. */
unsigned shen_projectile_children_step(void *children,unsigned count,const ShenVisualStep *in) {
    if(!children || !in || (count!=3 && count!=4))return 0;
    unsigned active=0;
    for(unsigned i=0;i<count;i++) {
        unsigned char *c=(unsigned char *)children+96*i;unsigned kind=VC(VC8,c,0);
        if(kind>2)return 0;
        short tick=(short)(VC(short,c,0x4c)+1);VC(short,c,0x4c)=tick;
        if(tick<=0 || tick>200)continue;
        active|=1u<<i;
        const unsigned *curve=shen_visual_curve[kind][tick-1];
        for(unsigned j=0;j<3;j++)if(curve[4]&(1u<<j))VC(unsigned,c,0x30+4*j)=curve[j];
        if(curve[4]&8u)VC(unsigned,c,0x20)=curve[3];
        if(kind!=2) {
            for(unsigned j=0;j<4;j++)VC(float,c,0x10+4*j)=in->position[j];
            VC(VC16,c,0x4e)=in->pitch;VC(VC16,c,0x50)=in->yaw;
        }
        for(unsigned j=0;j<3;j++)VC(VC16,c,0x4e + 2*j)+=VC(VC16,c,0x54+2*j);
    }
    return active;
}
