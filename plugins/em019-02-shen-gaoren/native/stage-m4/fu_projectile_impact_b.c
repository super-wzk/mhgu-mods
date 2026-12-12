/* Source09C7F520 types4/9. Original update09C814C0, draw09C82AF0.
 * Camera orientation influences world placement in these two source effects;
 * it never moves the projectile collision or monster. RNG stream is supplied
 * in source order (5 per particle for4,1 per particle for9), not fixed here.
 */
#include "build/projectile-effect-source/fu_impact_b_curves.h"
#define IB(t,p,o) (*(t *)((unsigned char *)(p)+(o)))
typedef struct {
    unsigned phase,flags;int age;unsigned submitted;
    float position[4],scale;unsigned kind,count,random[15];
    unsigned char child[3][64];float world[3][4];
} ShenImpactB;
typedef struct {float position[4],scale;unsigned kind,random[15];} ShenImpactBSeed;
static void ib_clear(void*p,unsigned n){volatile unsigned char*d=p;while(n--)*d++=0;}
static void ib_rotate(const float*camera,const float*v,float*out){
    for(unsigned j=0;j<3;j++){
        volatile float a=camera[j]*v[0],b=camera[4+j]*v[1],c=camera[8+j]*v[2];
        a=a+b;out[j]=a+c;
    }
}
void shen_impact_b_init(ShenImpactB*s,const ShenImpactBSeed*seed){
    ib_clear(s,sizeof(*s));if(seed->kind!=4 && seed->kind!=9)return;
    s->phase=1;s->flags=1;s->kind=seed->kind;s->count=s->kind==4?3:2;
    s->scale=seed->scale;for(unsigned j=0;j<4;j++)s->position[j]=seed->position[j];
    for(unsigned j=0;j<15;j++)s->random[j]=seed->random[j];
}
unsigned shen_impact_b_step(ShenImpactB*s,const float*camera){
    s->submitted=0;if(!s->phase)return 0;
    if(s->phase==3){s->flags&=~1u;s->phase=0;return 0;}
    if(s->phase==1){
        for(unsigned i=0;i<s->count;i++){
            unsigned char*c=s->child[i];IB(short,c,4)=(short)i;
            if(s->kind==4){
                const unsigned*r=s->random+5*i;
                IB(short,c,0x34)=(short)(-5-2*(int)i);IB(unsigned short,c,0x3a)=(unsigned short)r[0];
                volatile float a=(float)((int)(r[1]&1023u)-512);
                a=0x1.0624dep-10f*a;a=65536.f*a;a=a/360.f;a=.5f+a;
                IB(short,c,0x36)=(short)(int)a;
                a=(float)(r[2]&1023u);a=0x1.0624dep-10f*a;a=.5f*a;a=1.f+a;
                IB(float,c,0x3c)=s->scale*a;
                IB(float,c,0x20)=s->scale*(float)((int)(r[3]&31u)-16);
                IB(float,c,0x24)=s->scale*(float)((int)(r[4]&31u)-16);
                IB(float,c,0x28)=(float)(-10*(int)i);
            }else{
                IB(short,c,0x34)=-(short)i;IB(unsigned short,c,0x3a)=(unsigned short)s->random[i];
            }
        }
        s->phase=2;
    }
    s->flags|=16u;s->age=(short)(s->age+1);
    if(s->age>=(s->kind==4?47:21)){s->flags&=~16u;s->phase=3;return 0;}
    for(unsigned i=0;i<s->count;i++){
        unsigned char*c=s->child[i];short age=(short)(IB(short,c,0x34)+1);IB(short,c,0x34)=age;
        unsigned life=s->kind==4?38:(i?20:15);if(age<=0 || (unsigned)age>=life)continue;
        const unsigned*r=s->kind==4?shen_impact4_curve[age-1]:(i?shen_impact9_1_curve[age-1]:shen_impact9_0_curve[age-1]);
        for(unsigned j=0;j<4;j++)if(r[4]&(1u<<j))IB(unsigned,c,j==3?0x30:0x10+4*j)=r[j];
        float offset[3],world[3];
        if(s->kind==4){
            for(unsigned j=0;j<3;j++)offset[j]=IB(float,c,0x20+4*j);
            IB(unsigned short,c,0x3a)+=IB(unsigned short,c,0x36);
        }else{offset[0]=offset[1]=0;offset[2]=20.f+(float)(3*i);}
        ib_rotate(camera,offset,world);
        for(unsigned j=0;j<3;j++){
            s->world[i][j]=s->position[j]+world[j];
            if(s->kind==9)IB(float,c,0x20+4*j)=s->world[i][j];
        }
        s->submitted|=1u<<i;
    }
    return s->submitted;
}
