/* FU09C7F520/type11, update09C814C0. One step = one manager dispatch.
 * Particle start ages/lives:09CECE98/09CECE90. Parent lifetime17.
 * Curves are source consumers evaluated at reachable integer ages; position
 * and source request scale remain runtime inputs. No game-Hz assertion.
 */
#include "build/projectile-effect-source/fu_impact11_curves.h"
#define IM(t,p,o) (*(t *)((unsigned char *)(p)+(o)))
typedef struct {
    unsigned phase,flags;int age;unsigned submitted;
    float position[4],scale;unsigned reserved[3];
    unsigned char child[2][64];
} ShenImpact11;
typedef struct {float position[4],scale;} ShenImpact11Seed;
static void im_zero(void *p,unsigned n){volatile unsigned char*d=p;while(n--)*d++=0;}
void shen_impact11_init(ShenImpact11*s,const ShenImpact11Seed*seed){
    im_zero(s,sizeof(*s));s->phase=1;s->flags=1;
    for(unsigned j=0;j<4;j++)s->position[j]=seed->position[j];s->scale=seed->scale;
}
unsigned shen_impact11_step(ShenImpact11*s){
    s->submitted=0;if(!s->phase)return 0;
    if(s->phase==3){s->flags&=~1u;s->phase=0;return 0;}
    if(s->phase==1){
        for(unsigned i=0;i<2;i++){
            unsigned char*c=s->child[i];IM(short,c,4)=(short)i;
            IM(short,c,0x34)=-(short)i;IM(float,c,0x3c)=1.2f*s->scale;
        }
        s->phase=2; /* source init calls update in the same manager dispatch */
    }
    s->flags|=16u;s->age=(short)(s->age+1);
    if(s->age>=17){s->flags&=~16u;s->phase=3;return 0;}
    for(unsigned i=0;i<2;i++){
        unsigned char*c=s->child[i];short age=(short)(IM(short,c,0x34)+1);
        IM(short,c,0x34)=age;if(age<=0 || age>=16)continue;
        const unsigned *r=shen_impact11_curve[i][age-1];
        for(unsigned j=0;j<7;j++)if(r[7]&(1u<<j))
            IM(unsigned,c,j<3?0x10+j*4:j<6?0x20+(j-3)*4:0x30)=r[j];
        for(unsigned j=0;j<3;j++){
            volatile float offset=IM(float,c,0x20+4*j)*s->scale;
            IM(float,c,0x20+4*j)=offset+s->position[j];
        }
        s->submitted|=1u<<i;
    }
    return s->submitted;
}
