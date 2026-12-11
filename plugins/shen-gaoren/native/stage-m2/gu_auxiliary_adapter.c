/* Developer-only dynamic-point interface. Not linked into the player module.
 * Caller supplies an independently mapped GU item table and interaction type;
 * no FU descriptor/item number is accepted as a GU resource identifier.
 * Anchor is already in GU world space (including bone transform/scale).
 * This bridge never writes a monster position, HP or animation state. */
typedef unsigned int U32;
typedef unsigned short U16;
typedef unsigned char U8;
#define AT(T,p,o) (*(T *)((U32)(p)+(o)))
#define FN(T,b,o) ((T)((b)+(o)))
typedef struct {
    U32 base,table,type,count,area;
    float anchor[3];
} ShenPointRequest;
typedef struct {
    U32 manager,point,table;
    int handle,remaining;
    float anchor[3];
} ShenPoint;

/* Source09D1ACA8: bone14 with local (0,-50,-150), distinct from projectile
 * bone14 offset (0,-85,-250). Call AFTER native world-bone hierarchy update.
 * The GU matrix already contains owner scale, rotation and world translation;
 * model_units converts exported model units only, never quest size again.
 * No cache refresh or entity/pose writes are performed here. */
int shen_point_sample_anchor(U32 base,U32 owner,float model_units,float *out) {
    union {float f;U32 u;} v;
    if(!owner || !out || AT(U32,owner,0x490)!=41 || !AT(U32,owner,0x494) ||
       !AT(U32,owner,0x498))return 0;
    if(AT(U8,AT(U32,owner,0x498),143)!=39)return 0;
    v.f=model_units;
    if(model_units<=0.f || (v.u&0x7f800000u)==0x7f800000u)return 0;
    float matrix[16],p[3];
    FN(void(*)(U32,U32,float *),base,0xc1660)(owner,143,matrix);
    for(int i=0;i<16;i++) {
        v.f=matrix[i];if((v.u&0x7f800000u)==0x7f800000u)return 0;
    }
    for(int i=0;i<3;i++) {
        p[i]=(-50.f*model_units*matrix[4+i]-150.f*model_units*matrix[8+i])+matrix[12+i];
        v.f=p[i];if((v.u&0x7f800000u)==0x7f800000u)return 0;
    }
    for(int i=0;i<3;i++)out[i]=p[i];
    return 1;
}

void shen_point_init(ShenPoint *s) {
    s->manager=s->point=s->table=0;s->handle=-1;s->remaining=0;
    for(int i=0;i<3;i++)s->anchor[i]=0.f;
}
static U32 manager(U32 base) {return AT(U32,base,0x1889ec0);}
static U32 owned(ShenPoint *s,U32 base) {
    U32 m=manager(base);
    if(!s->point || s->handle<0 || !m || m!=s->manager || !AT(U32,m,0x24))return 0;
    U32 p=FN(U32(*)(U32,int),base,0x31b16c)(m,s->handle);
    return p==s->point && AT(U32,p,0x38)==s->table?p:0;
}
static void anchor(U32 p,ShenPoint *s,const float *a) {
    for(int i=0;i<3;i++) {
        s->anchor[i]=a[i];
        AT(float,p,4+4*i)=a[i]-(i==1?50.f:0.f);
    }
    /* FU [anchorY-200,anchorY+100) -> GU symmetric window at anchorY-50.
     * This is a query-centre adaptation, not a bone or entity translation. */
}
int shen_point_create(ShenPoint *s,const ShenPointRequest *r) {
    if(s->point || !r->table || (r->type!=1 && r->type!=2) ||
       r->count>65535 || r->area>12)return 0;
    U32 m=manager(r->base);
    if(!m || !AT(U32,m,0x24))return 0;
    U32 p=FN(U32(*)(U32,U32),r->base,0x31b6e0)(m,0);
    if(!p)return 0;
    FN(void(*)(U32,U32),r->base,0x3191a0)(p,r->area);
    s->manager=m;s->point=p;s->table=r->table;
    s->handle=AT(short,p,0x4c);s->remaining=(int)(signed char)r->count;
    anchor(p,s,r->anchor);
    AT(float,p,0x44)=460.f;AT(float,p,0x48)=300.f;
    AT(U32,p,0x64)=r->type;AT(U8,p,0x56)|=1;
    AT(U16,p,0x4e)=(U16)r->count;AT(U16,p,0x50)=(U16)r->count;
    FN(void(*)(U32,U32,U32),r->base,0x319358)(p,r->table,0);
    AT(float,p,0x40)=0.f;
    /* icon=0 from original initializer: no unverified icon/effect mapping. */
    FN(void(*)(U32,U32,U32),r->base,0x31abac)(m,p,0);
    return 1;
}
int shen_point_release(ShenPoint *s,U32 base) {
    U32 p=owned(s,base);
    if(p)FN(void(*)(U32,U32),base,0x31aaf4)(s->manager,p);
    shen_point_init(s);return p!=0;
}
/* Read through the live manager/handle identity before retaining a count over
 * an area transfer. A stale pointer must not become a fresh three-use point. */
int shen_point_remaining(ShenPoint *s,U32 base) {
    U32 p=owned(s,base);
    return p?(int)AT(U16,p,0x4e):-1;
}
/* Synchronize a still-live record. GU exhaustion/state or loss never respawns
 * it. Native count consumption itself is NOT implemented by this bridge. */
int shen_point_update(ShenPoint *s,U32 base,U32 area,const float *a) {
    if(area>12)return -1;
    U32 p=owned(s,base);
    if(!p) {shen_point_init(s);return 0;}
    s->remaining=(int)(signed char)AT(U16,p,0x4e);
    if(s->remaining<=0 || AT(U32,p,0x5c)!=0) {
        shen_point_release(s,base);return 0;
    }
    /* Original setter repairs both old/new area list heads and links. */
    FN(void(*)(U32,U32),base,0x3191a0)(p,area);
    anchor(p,s,a);return 1;
}
