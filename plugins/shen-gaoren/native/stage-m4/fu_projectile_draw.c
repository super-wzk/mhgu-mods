/* ULUS 09B98D54 / 09B99294: presentation of event21 subtypes3,5,8.
 * Child state is produced by the source update, not invented here. Reads only;
 * never moves the event, owner, collision volume or animation clock.
 * Trig input is sin/cos of VFPU's normalized rotation angle, supplied by the
 * platform adapter. PSP lookup-table bit equality is not claimed.
 */
#ifndef SHEN_PROJECTILE_DRAW_IMPL
#define SHEN_PROJECTILE_DRAW_IMPL
typedef unsigned int PD32;
typedef unsigned char PD8;
typedef struct {
    unsigned supported,mesh,rotation,billboard,draw_mode,color,depth_write;
    float scale[3],angles[3],uv[2];
} ShenProjectileDraw;
#define PD_AT(t,p,o) (*(const t *)((const unsigned char *)(p)+(o)))
static void pd_zero(void *p,unsigned bytes) {
    for(unsigned i=0;i<bytes;i++)((volatile unsigned char *)p)[i]=0;
}
static float pd_angle(unsigned value) {
    volatile float a=(float)value;
    a=360.f*a;a=a/65536.f;a=a/360.f;a=0x1.921fb6p+2f*a;
    return a;
}
void shen_projectile_draw_parameters(const void *child,unsigned subtype,ShenProjectileDraw *out) {
    pd_zero(out,sizeof(*out));
    if(!child || (subtype!=3 && subtype!=5 && subtype!=8))return;
    unsigned index=PD_AT(PD8,child,0);if(index>2)return;
    out->supported=1;out->mesh=index==2?59:index;
    out->rotation=index==0?3:index==1?6:1;
    out->billboard=index==0;out->draw_mode=index==0?2:1;
    out->color=PD_AT(PD32,child,0x20);
    /* 5A selects 8861D7C with an explicit depth-write-disable GE command. */
    out->depth_write=PD_AT(PD8,child,0x5a)==0;
    for(unsigned i=0;i<3;i++) {
        out->scale[i]=PD_AT(float,child,0x30+4*i)*PD_AT(float,child,0x40);
        out->angles[i]=pd_angle(PD_AT(unsigned short,child,0x4e + 2*i));
    }
    if(index==0) {
        int timer=PD_AT(short,child,0x4c);
        out->uv[0]=(float)(timer%4)*.125f;
        out->uv[1]=(float)(((unsigned)timer&7u)>>2)*.125f;
    }
}
/* Column-major matrices, matching original VFPU stores. No camera translation
 * participates in a billboard. Position is already in the target world space.
 * Input trigs: sinX,cosX,sinY,cosY,sinZ,cosZ. */
typedef struct {float position[3],camera[16],trig[6];} ShenProjectileTransform;
static void pd_multiply(float *a,const float *b) {
    float result[16];pd_zero(result,sizeof(result));result[15]=1;
    for(unsigned j=0;j<3;j++)for(unsigned i=0;i<3;i++)
        for(unsigned k=0;k<3;k++)result[j*4+i]+=b[k*4+i]*a[j*4+k];
    for(unsigned i=0;i<12;i++)a[i]=result[i];
}
void shen_projectile_draw_matrix(const ShenProjectileDraw *p,const ShenProjectileTransform *in,float *out) {
    for(unsigned i=0;i<16;i++)out[i]=0;out[15]=1;
    for(unsigned i=0;i<3;i++)out[i*5]=p->scale[i];
    for(unsigned axis=0;axis<3;axis++) {
        if((p->rotation==1 && axis!=0) || (p->rotation==3 && axis!=2))continue;
        float r[16];pd_zero(r,sizeof(r));for(unsigned i=0;i<4;i++)r[i*5]=1;
        unsigned u=(axis+1)%3,v=(axis+2)%3;
        float s=in->trig[axis*2],c=in->trig[axis*2+1];
        r[u*4+u]=r[v*4+v]=c;r[u*4+v]=s;r[v*4+u]=-s;
        pd_multiply(out,r);
    }
    if(p->billboard)pd_multiply(out,in->camera);
    for(unsigned i=0;i<3;i++)out[12+i]=in->position[i];
}
#endif
