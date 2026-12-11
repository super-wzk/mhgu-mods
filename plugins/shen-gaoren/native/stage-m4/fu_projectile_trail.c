/* FU effect factory09C9BF08 type27. Original manager callback phases retained.
 * No FU Hz claim; one step is one source manager dispatch. RNG values and
 * normalized VFPU-angle trig are adapter inputs, not a fixed production seed.
 * Private GU resource pointers are deliberately not stored in the source data.
 */
#include "build/projectile-effect-source/fu_trail27_curves.h"
#define TR(t,p,o) (*(t *)((unsigned char *)(p)+(o)))
typedef struct {unsigned phase,flags;int age;unsigned reserved;unsigned char child[96];} ShenTrail27;
typedef struct {float position[4],scale;unsigned random[3];} ShenTrail27Seed;
typedef struct {float sin_pitch,cos_pitch,sin_yaw,cos_yaw;} ShenTrail27Direction;
static void tr_clear(void *p,unsigned size) {volatile unsigned char*d=p;while(size--)*d++=0;}
void shen_trail27_init(ShenTrail27 *s,const ShenTrail27Seed *seed) {
    tr_clear(s,sizeof(*s));s->phase=1;s->flags=1;
    unsigned char*c=s->child;
    TR(unsigned char,c,0x10)=TR(unsigned char,c,0x11)=1;
    TR(unsigned short,c,8)=(unsigned short)seed->random[0];
    TR(short,c,0xe)=(short)((seed->random[1]&255u)-128);
    volatile float random=(float)((int)(seed->random[2]&1023u)-512);
    random=0x1.0624dep-9f*random;
    volatile float size=1.5f*random;size=5.f+size;
    TR(float,c,0x14)=seed->scale*size;
    for(unsigned j=0;j<4;j++)TR(float,c,0x30+4*j)=seed->position[j];
}
/* 0 means not submitted; 1 means this source update submits the child. */
unsigned shen_trail27_step(ShenTrail27 *s,const ShenTrail27Direction *d) {
    if(!s->phase)return 0;
    if(s->phase==1){s->phase=2;return 0;} /* initialize only, no first age increment */
    if(s->phase==3){s->phase=0;s->flags&=~1u;return 0;}
    s->age=(short)(s->age+1);
    if(s->age>10){s->flags&=~16u;s->phase=3;return 0;}
    s->flags|=16u;
    unsigned char*c=s->child;
    short age=(short)(TR(short,c,2)+1);TR(short,c,2)=age;
    /* For this factory type27, both parent and only child start at0 and stop
     * at10; no child restart is reached before parent retirement. */
    if(age<=0 || age>10)return 0;
    const unsigned *curve=shen_trail27_curve[age-1];
    for(unsigned j=0;j<4;j++)if(curve[4]&(1u<<j))TR(unsigned,c,j==3?0x20:0x40+4*j)=curve[j];
    /* Original pitch then yaw rotation of (0,0,-7.5), preserving operation order. */
    volatile float x=0.f,y=0.f,z=-7.5f,t;
    t=d->cos_pitch*y-d->sin_pitch*z;
    z=d->sin_pitch*y+d->cos_pitch*z;y=t;
    t=d->cos_yaw*x+d->sin_yaw*z;
    z=d->cos_yaw*z-d->sin_yaw*x;x=t;
    TR(float,c,0x30)+=x;TR(float,c,0x34)+=y;TR(float,c,0x38)+=z;
    for(unsigned j=0;j<3;j++)TR(unsigned short,c,4+2*j)+=TR(unsigned short,c,0xa+2*j);
    return 1;
}
