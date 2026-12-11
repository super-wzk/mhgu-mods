/* Explicit player convenience fixture, compiled only into the bomb-only lab.
 * Once the real consumed back collision and idle local hunter are ready,
 * grant the native item and put the hunter inside that real support polygon.
 * Never bind a rider, alter floor flags or hold the player in place.
 */
#include "../stage-m3a/back_surface.h"
#define MAIN 0x200000u
#define AT(t,p,o) (*(t volatile *)((unsigned)(p)+(o)))
#define FN(t,o) ((t)(MAIN+(o)))
extern ShenBackSurface shen_back_surface;
extern unsigned shen_back_contact_matches(const void *);
typedef struct {
    unsigned version,owner,player,placed,attempts,grant_result,before,after;
    float position[3];
} BombLab;
BombLab shen_bomb_lab={.version=1};
void shen_bomb_lab_reset(void) {
    for(unsigned i=0;i<sizeof(shen_bomb_lab)/4;i++)((unsigned *)&shen_bomb_lab)[i]=0;
    shen_bomb_lab.version=1;
}
void shen_bomb_lab_place(void) {
    ShenBackSurface *s=&shen_back_surface;BombLab *d=&shen_bomb_lab;
    if(d->placed || s->status!=1 || s->area!=2 || s->updates<4 || !s->entry ||
       !AT(unsigned char,s->entry,5) || AT(unsigned,s->entry,0x1c)!=s->owner ||
       AT(unsigned,s->entry,0x54)!=s->resource)return;
    unsigned manager=AT(unsigned,MAIN,0x1885b58);
    unsigned pl=manager?FN(unsigned(*)(unsigned),0x276278)(manager):0;
    d->owner=s->owner;d->player=pl;
    if(!pl || AT(unsigned char,pl,0x1054)!=2 || !(AT(float,pl,0x1c)>0) ||
       AT(unsigned short,pl,0x2506)!=1 || AT(unsigned short,pl,0x250a)!=0)return;
    /* A queued skeleton matrix is insufficient: require collision's current
     * consumed transform, matching the fixed pose, before the one-time spawn. */
    const float *m=(const float *)AT(unsigned,s->entry,0x38);
    if(!m)return;
    for(unsigned j=0;j<16;j++)if(!__builtin_isfinite(m[j]) ||
       __builtin_fabsf(m[j]-s->matrix[j])>.002f)return;
    /* Centroid of FU bone14 triangle0: (185,6,-90),(-185,6,-90),
     * (117,-190,-478). Genuine back geometry; no added platform. */
    const float local[3]={39.f,-178.f/3.f,-658.f/3.f};
    float p[3];
    for(unsigned j=0;j<3;j++) {
        p[j]=local[0]*m[j]+local[1]*m[4+j]+local[2]*m[8+j]+m[12+j];
        if(!__builtin_isfinite(p[j]))return;
    }
    unsigned char filter[208] __attribute__((aligned(16))),hit[208] __attribute__((aligned(16)));
    float bottom[4]={p[0],p[1]-30.f,p[2],0},top[4]={p[0],p[1]+30.f,p[2],0},up[4]={0,1,0,0};
    FN(void(*)(void *,unsigned,unsigned,unsigned,unsigned,unsigned,unsigned,unsigned,unsigned,unsigned,unsigned,unsigned),0xc178c0)
        (filter,0x7fffffffu,0x3fffffffu,0,0,0,10,0,1,1,0,1);
    FN(void(*)(void *,unsigned,unsigned,unsigned,unsigned),0xc17aa0)(filter,1,2,1u<<s->area,1);
    filter[0xc9]=0;FN(void(*)(void *),0xc1c3b8)(hit);
    if(!FN(unsigned(*)(unsigned,const float *,const float *,const float *,void *,void *),0xc31ca8)
       (s->manager,bottom,top,up,hit,filter) || !shen_back_contact_matches(hit))return;
    p[1]=AT(float,hit,0x74);
    d->attempts++;
    d->before=FN(unsigned(*)(unsigned,unsigned),0x28813c)(pl,1732);
    if(!d->before)d->grant_result=FN(unsigned(*)(unsigned,unsigned,int,unsigned),0x28806c)(pl,1732,1,0);
    d->after=FN(unsigned(*)(unsigned,unsigned),0x28813c)(pl,1732);
    if(!d->after)return;
    /* A two-unit drop lets the original solver acquire contact/attributes.
     * Synchronize the sweep history, not quaternion or player action flags. */
    p[1]+=2.f;
    for(unsigned j=0;j<3;j++) {
        AT(float,pl,0x40+4*j)=p[j];AT(float,pl,0x1000+4*j)=p[j];
        d->position[j]=p[j];
    }
    AT(unsigned char,pl,0x2ed0)=0;
    d->placed=1;
}
