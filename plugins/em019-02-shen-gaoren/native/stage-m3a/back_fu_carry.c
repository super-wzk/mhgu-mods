/* FU 09AD6558..6640 transports each supported
 * hunter through inverse(old bone) then current bone BEFORE ground checking.
 * GU 2E846C wrapper supplies that order, including its cache shortcut.
 * GU still decides actual floor, attributes, landing, jump and body push.
 */
#include "back_surface.h"
#include "back_fu_contact.h"
extern unsigned shen_game_base;
#define MAIN shen_game_base
#define AT(t,p,o) (*(t volatile *)((unsigned)(p)+(o)))
#define FN(t,o) ((t)(MAIN+(o)))
extern ShenBackSurface shen_back_surface;
extern unsigned shen_back_original_ground(unsigned);
typedef struct {
    unsigned player,owner,entry,update,bound;float matrix[16];
    unsigned selected,attributes_valid;
    unsigned char primary[48];
} Ride;
static Ride rides[4];

/* Bind the callback's live hunter to the same GU registry used for targeting.
 * A replacement hunter in the slot starts with a fresh contact history. */
static Ride *ride_for(unsigned player) {
    if (!player || !shen_back_surface.owner)
        return 0;
    unsigned registry = AT(unsigned, MAIN, 0x1885b58);
    if (!registry)
        return 0;
    for (unsigned slot = 0; slot < sizeof(rides) / sizeof(rides[0]); ++slot) {
        if (AT(unsigned, registry, 0x1c + 4 * slot) != player)
            continue;
        Ride *ride = &rides[slot];
        if (ride->player != player)
            *ride = (Ride){.player = player};
        return ride;
    }
    return 0;
}
typedef struct {
    unsigned sequence,player,owner,update,reason,bound,air,category,action,native_result;
    float before[3],after[3],delta[3],ground_y;
} RideRow;
typedef struct {unsigned head,count,sequence,dropped;RideRow rows[64];} RideLog;
volatile RideLog shen_back_ride_log;
typedef struct {
    unsigned sequence,player,owner,update,reason,native_hit,source_hit,selected_hit;
    float native_y,source_y,selected_y,position[3];
    unsigned native_floor,selected_floor;
} FloorRow;
typedef struct {unsigned head,count,sequence,dropped;FloorRow rows[64];} FloorLog;
volatile FloorLog shen_back_floor_log;
_Static_assert(sizeof(FloorRow)==64,"floor selection log ABI");
_Static_assert(sizeof(RideRow)==80,"ride log ABI");
/* reasons: 1 acquire, 2 transported, 3 same matrix/update, 4 no support,
 * 5 player action/air, 6 owner/area/life, 7 invalid matrix, 8 paused, 9 release.
 * Grounded category1 is a GU lab adapter, not an asserted full FU mapping. */
static void logrow(const Ride *ride,unsigned pl,unsigned reason,const float *before,const float *delta,unsigned hit) {
    RideRow r;
    for(unsigned j=0;j<sizeof(r);j++)((volatile unsigned char *)&r)[j]=0;
    r.sequence=shen_back_ride_log.sequence+1;r.player=ride->player;
    r.owner=shen_back_surface.owner;r.update=shen_back_surface.updates;r.reason=reason;
    r.bound=ride->bound;r.native_result=hit;
    if(pl) {
        r.air=AT(unsigned char,pl,0x2505);r.category=AT(unsigned short,pl,0x2506);
        r.action=AT(unsigned short,pl,0x250a);r.ground_y=AT(float,pl,0x10f0);
        for(unsigned j=0;j<3;j++) {
            r.after[j]=AT(float,pl,0x40+j*4);
            r.before[j]=before?before[j]:r.after[j];r.delta[j]=delta?delta[j]:0;
        }
    }
    volatile unsigned char *d=(volatile unsigned char *)&shen_back_ride_log.rows[shen_back_ride_log.head];
    const unsigned char *s=(const unsigned char *)&r;
    for(unsigned j=0;j<sizeof(r);j++)d[j]=s[j];
    shen_back_ride_log.head=(shen_back_ride_log.head+1)&63;
    if(shen_back_ride_log.count<64)shen_back_ride_log.count++;else shen_back_ride_log.dropped++;
    shen_back_ride_log.sequence=r.sequence;
}
void shen_back_ride_reset(void) {
    /* Do not dereference a hunter during owner destruction. */
    for (unsigned slot = 0; slot < sizeof(rides) / sizeof(rides[0]); ++slot) {
        Ride *ride = &rides[slot];
        if (ride->bound)
            logrow(ride, 0, 9, 0, 0, 0);
        *ride = (Ride){0};
    }
}
/* General affine inverse, not transpose: retains nonuniform bone scale.
 * Compared directly with original FU inversion/transport in the check. */
int shen_back_transport(const float *old,const float *now,const float *p,float *out) {
    float a=old[0],b=old[1],c=old[2],d=old[4],e=old[5],f=old[6],g=old[8],h=old[9],i=old[10];
    float det=a*(e*i-f*h)-b*(d*i-f*g)+c*(d*h-e*g);
    if(!__builtin_isfinite(det) || det==0)return 0;
    float x=p[0]-old[12],y=p[1]-old[13],z=p[2]-old[14];
    float local[3]={ (x*(e*i-f*h)+y*(f*g-d*i)+z*(d*h-e*g))/det,
        (x*(c*h-b*i)+y*(a*i-c*g)+z*(b*g-a*h))/det,
        (x*(b*f-c*e)+y*(c*d-a*f)+z*(a*e-b*d))/det};
    for(unsigned j=0;j<3;j++) {
        out[j]=local[0]*now[j]+local[1]*now[4+j]+local[2]*now[8+j]+now[12+j];
        if(!__builtin_isfinite(out[j]))return 0;
    }
    return 1;
}
static unsigned eligible(unsigned pl) {
    ShenBackSurface *s=&shen_back_surface;
    if(!s->owner || s->status!=1 || !s->entry || !AT(unsigned char,s->entry,5) ||
       AT(unsigned,s->entry,0x1c)!=s->owner || AT(unsigned,s->entry,0x54)!=s->resource ||
       s->area!=AT(unsigned char,pl,0x1054))return 6;
    unsigned rec=AT(unsigned,s->owner,0x1428);
    if(!rec || AT(int,rec,0x370)<=0 || AT(unsigned short,s->owner,0x73e0)!=0)return 6;
    /* GU jump/ledge category4 and damage/death categories are left native.
     * This narrow lab does not assert complete FU hunter-state equivalence. */
    if(AT(unsigned char,pl,0x2505)!=0 || AT(unsigned short,pl,0x2506)!=1)return 5;
    return 0;
}
static void ride_before(Ride *r, unsigned pl) {
    ShenBackSurface *s=&shen_back_surface;
    if(!r->bound)return;
    r->selected=0;
    unsigned reason=eligible(pl);
    if(reason || r->owner!=s->owner || r->entry!=s->entry) {
        r->bound=0;logrow(r,pl,reason?reason:6,0,0,0);return;
    }
    if(!(AT(float,pl,0x1c)>0)) {logrow(r,pl,8,0,0,0);return;}
    /* Source edge retention must run even when the native shortcut could
     * otherwise reuse the previous height without a fresh query. */
    AT(unsigned char,pl,0x2ed0)=0;
    /* Read the matrix already consumed by C0F618, never the latest queued
     * skeleton pose. B13638/B13B9C store the current matrix at entry+38. */
    const float *current=(const float *)AT(unsigned,s->entry,0x38);
    if(!current){r->bound=0;logrow(r,pl,7,0,0,0);return;}
    unsigned changed=0;
    for(unsigned j=0;j<16;j++)if(current[j]!=r->matrix[j])changed=1;
    if(!changed) {logrow(r,pl,3,0,0,0);return;}
    float before[3],after[3],delta[3];
    for(unsigned j=0;j<3;j++)before[j]=AT(float,pl,0x40+j*4);
    if(!shen_back_transport(r->matrix,current,before,after)) {
        r->bound=0;logrow(r,pl,7,0,0,0);return;
    }
    for(unsigned j=0;j<3;j++) {
        delta[j]=after[j]-before[j];AT(float,pl,0x40+j*4)=after[j];
        /* GU ground sweep history moves in the same frame as the rider.
         * +50 is quaternion and is deliberately untouched. */
        AT(float,pl,0x1000+j*4)+=delta[j];
    }
    for(unsigned j=0;j<16;j++)r->matrix[j]=current[j];
    r->update=s->updates;
    AT(unsigned char,pl,0x2ed0)=0; /* invalidate old floor-height shortcut */
    logrow(r,pl,2,before,delta,0);
}
unsigned shen_back_contact_matches(const void *hit) {
    ShenBackSurface *s=&shen_back_surface;
    unsigned h=AT(unsigned,hit,8),part=AT(unsigned,hit,12);
    if(!AT(unsigned,hit,0x34) || h!=(unsigned)s->handle || h>=AT(unsigned,s->manager,0xbc))return 0;
    unsigned table=AT(unsigned,s->manager,0xc8),e=table?AT(unsigned,table,h*4):0;
    if(!e || e!=s->entry || AT(unsigned,e,0x54)!=s->resource ||
       AT(unsigned,e,0x1c)!=s->owner || !AT(unsigned char,e,5) || part>=AT(unsigned,e,0x5c))return 0;
    unsigned pieces=AT(unsigned,e,0x58),descriptors=AT(unsigned,s->resource,0xcc);
    return pieces && descriptors && AT(unsigned char,pieces+part*0x40,12) &&
        !AT(unsigned char,pieces+part*0x40,0x1f) &&
        AT(unsigned,hit,0x34)==descriptors+part*0x50;
}
/* Full native contact, not the truncated 0x40-byte player ground result. */
static int support(unsigned pl,float *y) {
    ShenBackSurface *s=&shen_back_surface;
    unsigned char filter[208] __attribute__((aligned(16))),hit[208] __attribute__((aligned(16)));
    float bottom[4],top[4],up[4]={0,1,0,0};
    FN(void(*)(void *,unsigned,unsigned,unsigned,unsigned,unsigned,unsigned,unsigned,unsigned,unsigned,unsigned,unsigned),0xc178c0)
        (filter,0x7fffffffu,0x3fffffffu,0,0,0,10,0,1,1,0,1);
    FN(void(*)(void *,unsigned,unsigned,unsigned,unsigned),0xc17aa0)(filter,1,2,1u<<s->area,1);
    filter[0xc9]=0;FN(void(*)(void *),0xc1c3b8)(hit);
    for(unsigned j=0;j<3;j++)bottom[j]=top[j]=AT(float,pl,0x40+j*4);
    bottom[1]-=30;top[1]+=30;bottom[3]=top[3]=0;
    unsigned found=FN(unsigned(*)(unsigned,const float *,const float *,const float *,void *,void *),0xc31ca8)
        (s->manager,bottom,top,up,hit,filter);
    if(!found)return 0;
    /* The full native identifier is decoded via its entry lookup below. */
    if(!shen_back_contact_matches(hit))return 0;
    *y=AT(float,hit,0x74);return 1;
}
/* Geometry remains exactly FU55 bone14, four vertices / two triangles. */
static int source_support(unsigned pl,float *y,float *normal) {
    static const float vertices[4][3]={{185,6,-90},{-185,6,-90},{117,-190,-478},{-117,-190,-478}};
    static const unsigned index[2][3]={{0,1,2},{1,2,3}};
    const float *m=(const float *)AT(unsigned,shen_back_surface.entry,0x38);
    if(!m)return 0;
    float world[4][3],p[3],out[3],tri[3][3];
    for(unsigned j=0;j<3;j++) {
        p[j]=AT(float,pl,0x40+4*j);
        for(unsigned k=0;k<4;k++)world[k][j]=vertices[k][0]*m[j]+vertices[k][1]*m[4+j]+vertices[k][2]*m[8+j]+m[12+j];
    }
    for(unsigned k=0;k<2;k++) {
        for(unsigned i=0;i<3;i++)for(unsigned j=0;j<3;j++)tri[i][j]=world[index[k][i]][j];
        if(!shen_back_fu_triangle(tri,p,-30,30,out))continue;
        *y=out[1];
        float a[3],b[3];
        for(unsigned j=0;j<3;j++){a[j]=tri[1][j]-tri[0][j];b[j]=tri[2][j]-tri[0][j];}
        normal[0]=a[1]*b[2]-a[2]*b[1];normal[1]=a[2]*b[0]-a[0]*b[2];normal[2]=a[0]*b[1]-a[1]*b[0];
        float length=__builtin_sqrtf(normal[0]*normal[0]+normal[1]*normal[1]+normal[2]*normal[2]);
        if(!(length>0))return 0;
        if(normal[1]<0)length=-length;
        for(unsigned j=0;j<3;j++)normal[j]/=length;
        return 1;
    }
    return 0;
}
/* Adapt only retention of an already acquired back contact. Native landing
 * and initial boarding are unchanged. The original collector has run first.
 * Keep any higher native ground; lower native primary becomes secondary.
 * GU hit layout from 181C54..181D54: 28 property bytes + normal at20.
 * Secondary layout from 181CC0..181D04: present+4, properties+10,
 * normal+30, height+40. Never copy a full contact over these smaller blocks. */
int shen_back_source_ground(unsigned pl,float *y,void *hit,void *attr,int native_hit) {
    Ride *r=ride_for(pl);ShenBackSurface *s=&shen_back_surface;
    if(!r || !r->bound || eligible(pl) || !(AT(float,pl,0x1c)>0) || !r->attributes_valid)return native_hit;
    float source_y=0,normal[3];int fu=source_support(pl,&source_y,normal);
    FloorRow row;
    for(unsigned j=0;j<sizeof(row);j++)((volatile unsigned char *)&row)[j]=0;
    row.sequence=shen_back_floor_log.sequence+1;row.player=pl;row.owner=s->owner;row.update=s->updates;
    row.native_hit=(unsigned)native_hit;row.source_hit=fu;row.native_y=*y;row.source_y=source_y;
    row.native_floor=AT(unsigned,hit,16);int result=native_hit;
    for(unsigned j=0;j<3;j++)row.position[j]=AT(float,pl,0x40+4*j);
    if(!fu)row.reason=3;
    else if(native_hit && *y>source_y+.02f)row.reason=2;
    else {
        /* This is the same native platform floor already observed when
         * binding: preserve its properties, recompute only its current normal.
         * Do not inherit acid/hot-floor bytes from the map underneath. */
        if(attr && (!native_hit || __builtin_fabsf(*y-source_y)>.02f)) {
            AT(unsigned char,attr,4)=native_hit!=0;
            if(native_hit) {
                for(unsigned j=0;j<28;j++)AT(unsigned char,attr,16+j)=AT(unsigned char,hit,j);
                for(unsigned j=0;j<3;j++)AT(float,attr,48+j*4)=AT(float,hit,32+j*4);
                AT(unsigned,attr,60)=0;AT(float,attr,64)=*y;
            }
        }
        for(unsigned j=0;j<48;j++)AT(unsigned char,hit,j)=r->primary[j];
        for(unsigned j=0;j<3;j++)AT(float,hit,32+4*j)=normal[j];
        *y=source_y;result=1;r->selected=1;row.reason=1;
    }
    row.selected_hit=result;row.selected_y=*y;row.selected_floor=AT(unsigned,hit,16);
    volatile unsigned char *dst=(volatile unsigned char *)&shen_back_floor_log.rows[shen_back_floor_log.head];
    const unsigned char *src=(const unsigned char *)&row;
    for(unsigned j=0;j<sizeof(row);j++)dst[j]=src[j];
    shen_back_floor_log.head=(shen_back_floor_log.head+1)&63;
    if(shen_back_floor_log.count<64)shen_back_floor_log.count++;else shen_back_floor_log.dropped++;
    shen_back_floor_log.sequence=row.sequence;
    return result;
}
static void ride_after(Ride *r, unsigned pl) {
    ShenBackSurface *s=&shen_back_surface;
    unsigned reason=eligible(pl);
    if(reason) {if(r->bound){r->bound=0;logrow(r,pl,reason,0,0,0);}return;}
    if(!(AT(float,pl,0x1c)>0))return;
    float y=0;int hit=support(pl,&y);
    if(!hit && r->bound && r->selected) {float normal[3];hit=source_support(pl,&y,normal);}
    if(!hit || __builtin_fabsf(y-AT(float,pl,0x10f0))>.02f ||
       __builtin_fabsf(y-AT(float,pl,0x44))>.02f) {
        if(r->bound){r->bound=0;logrow(r,pl,4,0,0,hit);}return;
    }
    unsigned was=r->bound;
    r->player=pl;r->owner=s->owner;r->entry=s->entry;r->update=s->updates;r->bound=1;
    const float *current=(const float *)AT(unsigned,s->entry,0x38);
    if(!current){r->bound=0;logrow(r,pl,7,0,0,0);return;}
    for(unsigned j=0;j<16;j++)r->matrix[j]=current[j];
    for(unsigned j=0;j<48;j++)r->primary[j]=AT(unsigned char,pl,0x1060+j);
    r->attributes_valid=1;
    if(!was)logrow(r,pl,1,0,0,hit);
}
extern void shen_back_ground_notify_before(unsigned);
extern void shen_back_ground_notify_after(unsigned);
unsigned shen_back_ground_entry(unsigned pl) {
    Ride *ride = ride_for(pl);
    if (ride)
        ride_before(ride, pl);
    shen_back_ground_notify_before(pl);
    unsigned result=shen_back_original_ground(pl);
    if (ride)
        ride_after(ride, pl);
    shen_back_ground_notify_after(pl);
    return result;
}

/* GU Plcom_003 type4 asks 2A86B4 for the native mount's owner/bone/local
 * coordinates. FU carry does not populate GU Lao's +2ED7/+3010 cache.
 * Adapt just that call in the bomb initializer; the original bomb retains
 * responsibility for the fuse, bone following, effects, hitbox and cleanup.
 */
unsigned shen_back_bomb_attachment(unsigned pl,unsigned *owner,unsigned *bone,float *local) {
    Ride *r=ride_for(pl);ShenBackSurface *s=&shen_back_surface;
    if(r && r->bound && r->owner==s->owner && r->entry==s->entry &&
       !eligible(pl) && (AT(unsigned char,pl,0x1066)&12)==12) {
        unsigned action=AT(unsigned short,pl,0x250a);
        unsigned bones=AT(unsigned,s->owner,0x494),map=AT(unsigned,s->owner,0x498);
        if((action==0x157 || action==0x159) && bones && map &&
           AT(unsigned char,map,143)==39) {
            const float *matrix=(const float *)(bones+39*160+16);
            const float identity[16]={1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
            float position[3];
            for(unsigned j=0;j<3;j++)position[j]=AT(float,pl,0x40+4*j);
            if(shen_back_transport(matrix,identity,position,local)) {
                local[3]=0;*owner=s->owner;*bone=143;return 1;
            }
        }
    }
    extern unsigned shen_back_original_bomb(unsigned, unsigned *, unsigned *, float *);
    return shen_back_original_bomb(pl,owner,bone,local);
}
