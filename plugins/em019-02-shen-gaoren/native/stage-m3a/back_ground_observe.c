/* Diagnostic only: preserve the actual hunter ray call and its result.
 * No player/ground/animation writes, no replacement collision answer.
 * This is compiled only for the explicit back_ground_observe lab build.
 */
#include "back_surface.h"
#define MAIN 0x200000u
#define AT(t,p,o) (*(t volatile *)((unsigned)(p)+(o)))
extern ShenBackSurface shen_back_surface;
typedef struct {
    unsigned sequence,player,owner,result,area,air_state,category,action;
    float dt,position[3],previous[3],ground_before,ground_after,query_y;
    unsigned state_flags[2],hit_before[4],hit_after[16];
} GroundRow;
typedef struct {unsigned head,count,sequence,dropped;GroundRow rows[64];} GroundLog;
volatile GroundLog shen_back_ground_log;
_Static_assert(sizeof(GroundRow)==160,"ground diagnostic ABI");

#ifdef SHEN_BACK_DYNAMIC
extern unsigned shen_back_sequence[];
typedef struct {
    unsigned sequence,player,owner,phase,updates,result,contact_before,air,category,action,slot,platform_updates;
    float position[3],delta[3],gu_tick,dt;
} CarryRow;
typedef struct {unsigned head,count,sequence,dropped;CarryRow rows[64];} CarryLog;
volatile CarryLog shen_back_carry_log;
_Static_assert(sizeof(CarryRow)==80,"carry diagnostic ABI");
int shen_back_carry_observe(void *contact) {
    unsigned player=(unsigned)contact-0x2f00u;
    unsigned owner=shen_back_surface.owner;
    unsigned active=owner && shen_back_surface.area==AT(unsigned char,player,0x1054);
    unsigned before=AT(unsigned char,contact,0x100);
    int result=((int(*)(void *))(MAIN+0x4f594c))(contact);
    if(active) {
        CarryRow row;
        row.sequence=shen_back_carry_log.sequence+1;row.player=player;row.owner=owner;
        row.phase=shen_back_sequence[0];row.updates=shen_back_sequence[1];
        row.result=(unsigned)result;row.contact_before=before;
        row.air=AT(unsigned char,player,0x2505);row.category=AT(unsigned short,player,0x2506);
        row.action=AT(unsigned short,player,0x250a);row.slot=AT(unsigned short,owner,0x4b4);
        row.platform_updates=shen_back_surface.updates;
        for(unsigned i=0;i<3;i++) {
            row.position[i]=AT(float,player,0x40+4*i);
            row.delta[i]=AT(float,contact,0xe0+4*i);
        }
        row.gu_tick=AT(float,owner,0x500);row.dt=AT(float,player,0x1c);
        volatile unsigned char *dst=(volatile unsigned char *)&shen_back_carry_log.rows[shen_back_carry_log.head];
        const unsigned char *src=(const unsigned char *)&row;
        for(unsigned i=0;i<sizeof(row);i++)dst[i]=src[i];
        shen_back_carry_log.head=(shen_back_carry_log.head+1)&63;
        if(shen_back_carry_log.count<64)shen_back_carry_log.count++;else shen_back_carry_log.dropped++;
        shen_back_carry_log.sequence=row.sequence;
    }
    return result;
}
#endif

int shen_back_ground_observe(unsigned sc,void *pl,const float *pos,const float *prev,
        unsigned area,float *y,void *hit,void *attr,unsigned a8,unsigned a9) {
    typedef int (*Ray)(unsigned,void *,const float *,const float *,unsigned,float *,void *,void *,unsigned,unsigned);
    unsigned active=shen_back_surface.status==1 && shen_back_surface.owner &&
        shen_back_surface.area==area && area==2 && pl && pos && prev && y && hit;
    GroundRow row;
    if(active) {
        row.player=(unsigned)pl;row.owner=shen_back_surface.owner;row.area=area;
        row.air_state=AT(unsigned char,pl,0x2505);
        row.category=AT(unsigned short,pl,0x2506);row.action=AT(unsigned short,pl,0x250a);
        row.dt=AT(float,pl,0x1c);row.ground_before=AT(float,pl,0x10f0);
        for(unsigned i=0;i<3;i++){row.position[i]=pos[i];row.previous[i]=prev[i];}
        for(unsigned i=0;i<2;i++)row.state_flags[i]=AT(unsigned,pl,0x2510+4*i);
        for(unsigned i=0;i<4;i++)row.hit_before[i]=AT(unsigned,hit,4*i);
    }
    int result=((Ray)(MAIN+0x18192c))(sc,pl,pos,prev,area,y,hit,attr,a8,a9);
#ifdef SHEN_BACK_FU_CARRY
    /* Native and selected answers are separately retained in floor_log. */
    extern int shen_back_source_ground(unsigned,float *,void *,void *,int);
    if(pl && y && hit)result=shen_back_source_ground((unsigned)pl,y,hit,attr,result);
#endif
    if(active) {
        row.result=(unsigned)result;row.query_y=*y;row.ground_after=AT(float,pl,0x10f0);
        for(unsigned i=0;i<16;i++)row.hit_after[i]=AT(unsigned,hit,4*i);
        unsigned head=shen_back_ground_log.head;
        row.sequence=shen_back_ground_log.sequence+1;
        /* Character access preserves C aliasing rules for float fields. */
        const unsigned char *src=(const unsigned char *)&row;
        volatile unsigned char *dst=(volatile unsigned char *)&shen_back_ground_log.rows[head];
        for(unsigned i=0;i<sizeof(row);i++)dst[i]=src[i];
        shen_back_ground_log.head=(head+1)&63;
        if(shen_back_ground_log.count<64)shen_back_ground_log.count++;
        else shen_back_ground_log.dropped++;
        shen_back_ground_log.sequence=row.sequence;
    }
    return result;
}
