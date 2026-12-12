/* FU09C753D0/type1. Init09C76A90, update09C772A8.
 * Atlas advance follows the original executed scan at ages1..18; first
 * initialization dispatch does NOT age particles, unlike factoryB effects.
 * RNG is supplied in order: unused parent yaw, then 4 per child.
 */
#include "build/projectile-effect-source/fu_impact1_curves.h"
#define IA(t,p,o) (*(t *)((unsigned char *)(p)+(o)))
typedef struct {
    unsigned phase,flags;int age;unsigned submitted;
    float position[4],scale;unsigned random[13],parent_yaw,reserved;
    unsigned char child[3][64];float world[3][4];
} ShenImpact1;
typedef struct {float position[4],scale;unsigned random[13];} ShenImpact1Seed;
static void ia_clear(void*p,unsigned n){volatile unsigned char*d=p;while(n--)*d++=0;}
void shen_impact1_init(ShenImpact1*s,const ShenImpact1Seed*seed){
    ia_clear(s,sizeof(*s));s->phase=1;s->flags=1;s->scale=seed->scale;
    for(unsigned j=0;j<4;j++)s->position[j]=seed->position[j];
    for(unsigned j=0;j<13;j++)s->random[j]=seed->random[j];s->parent_yaw=seed->random[0]&65535u;
}
unsigned shen_impact1_step(ShenImpact1*s,const float*camera){
    s->submitted=0;if(!s->phase)return 0;
    if(s->phase==3){s->flags&=~1u;s->phase=0;return 0;}
    if(s->phase==1){
        for(unsigned i=0;i<3;i++){
            unsigned char*c=s->child[i];const unsigned*r=s->random+1+4*i;
            IA(short,c,0x34)=(short)i;IA(short,c,0x32)=(short)(-3-2*(int)i);
            IA(float,c,0x10)=s->scale*(float)((int)(r[0]&31u)-16);
            IA(float,c,0x14)=s->scale*(float)((int)(r[1]&31u)-16);
            IA(float,c,0x18)=20.f+(float)(20*i);
            volatile float a=(float)(r[2]&1023u);a=0x1.0624dep-10f*a;a=.5f*a;a=1.f+a;
            IA(float,c,0x28)=s->scale*a;IA(unsigned short,c,0x36)=(unsigned short)r[3];
        }
        s->phase=2;return 0;
    }
    s->flags|=16u;s->age=(short)(s->age+1);
    if(s->age>25){s->flags&=~16u;s->phase=3;return 0;}
    for(unsigned i=0;i<3;i++){
        unsigned char*c=s->child[i];short age=(short)(IA(short,c,0x32)+1);IA(short,c,0x32)=age;
        if(age<=0 || age>18)continue;const unsigned*r=shen_impact1_curve[age-1];
        for(unsigned j=0;j<4;j++)if(r[4]&(1u<<j))IA(unsigned,c,j==3?0x24:4*j)=r[j];
        IA(short,c,0x30)=(short)(IA(short,c,0x30)+(short)r[5]);
        if(IA(short,c,0x30)>=16)continue;
        for(unsigned j=0;j<3;j++){
            volatile float a=camera[j]*IA(float,c,0x10),b=camera[4+j]*IA(float,c,0x14),d=camera[8+j]*IA(float,c,0x18);
            a=a+b;a=a+d;s->world[i][j]=s->position[j]+a;
        }
        s->submitted|=1u<<i;
    }
    return s->submitted;
}
