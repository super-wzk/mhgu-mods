/* GU owns contact. Default builds also use native carry; the explicit
 * SHEN_BACK_FU_CARRY lab instead uses source cached-bone transport.
 * Caller owns a resource reference and calls after A8138's final hierarchy.
 * This adapter does not choose FU ride eligibility or invent a quest scale.
 */
#include "back_surface.h"
#define AT(t,p,o) (*(t volatile *)((unsigned)(p)+(o)))
#define FN(t,b,o) ((t)((b)+(o)))
static unsigned manager(unsigned b) {return AT(unsigned,b,0x21270e0);}
static unsigned entry(ShenBackSurface *s,unsigned b) {
    unsigned m=manager(b);
    if(!m || m!=s->manager || s->handle<0 ||
       (unsigned)s->handle>=AT(unsigned,m,0xbc))return 0;
    unsigned table=AT(unsigned,m,0xc8);
    unsigned e=table?AT(unsigned,table,4u*(unsigned)s->handle):0;
    return e && e==s->entry && AT(unsigned,e,0x54)==s->resource &&
        AT(unsigned,e,0x1c)==s->owner?e:0;
}
void shen_back_surface_init(ShenBackSurface *s) {
    for(unsigned i=0;i<sizeof(*s)/4;i++)((unsigned *)s)[i]=0;
    s->handle=-1;
}
void shen_back_surface_release(ShenBackSurface *s,unsigned b) {
#ifdef SHEN_BACK_FU_CARRY
    extern void shen_back_ride_reset(void);
    shen_back_ride_reset();
#endif
    if(entry(s,b)) {
        /* Native disables immediately and queues removal. No direct deletion
         * while collision readers may retain a contact to this entry. */
        FN(void(*)(unsigned,int),b,0xc482a0)(s->manager,s->handle);
        s->releases++;
    }
    s->owner=s->manager=s->resource=s->entry=s->area=s->positioned=0;
    s->handle=-1;s->status=0;
}
int shen_back_surface_update(ShenBackSurface *s,unsigned b,unsigned o,unsigned res) {
    if(!o || !res || !manager(b)) {shen_back_surface_release(s,b);return 0;}
    unsigned area=AT(unsigned char,o,0x1054);
    if(area>12 || AT(unsigned,o,0x490)!=41 || !AT(unsigned,o,0x494) ||
       !AT(unsigned,o,0x498) || AT(unsigned char,AT(unsigned,o,0x498),143)!=39) {
        shen_back_surface_release(s,b);s->status=2;return 0;
    }
    float m[16] __attribute__((aligned(16)));
    FN(void(*)(unsigned,unsigned,float *),b,0xc1660)(o,143,m);
    for(unsigned i=0;i<16;i++)if(!__builtin_isfinite(m[i])) {
        shen_back_surface_release(s,b);s->status=3;return 0;
    }
    if(s->handle>=0 && (s->owner!=o || s->area!=area || s->resource!=res || !entry(s,b)))
        shen_back_surface_release(s,b);
    if(s->handle<0) {
        unsigned sc=manager(b);
        int h=FN(int(*)(unsigned,unsigned,unsigned,unsigned,unsigned,unsigned),b,0xc47f68)(sc,res,1,area,1,0);
        if(h<0) {s->status=4;return 0;}
        s->owner=o;s->manager=sc;s->resource=res;s->area=area;s->handle=h;
        FN(void(*)(unsigned,unsigned,int),b,0xc47dc8)(sc,o,h);
        unsigned table=AT(unsigned,sc,0xc8);
        s->entry=table?AT(unsigned,table,4u*(unsigned)h):0;
        s->registrations++;
    }
    if(!entry(s,b)) {shen_back_surface_release(s,b);s->status=5;return 0;}
    FN(void(*)(unsigned,unsigned,int),b,0xc47dec)(s->manager,1,s->handle);
    /* Full scaled matrix; SBC vertices stay in model units. Only first
     * placement is discontinuous. Subsequent moves retain GU carry (flag0). */
    unsigned discontinuous=s->positioned?0:1;
#ifdef SHEN_BACK_FU_CARRY
    /* Static/discrete SBC each update, as the Dalamadur adapter: no native
     * moving-tree carry. FU transport below is the sole platform delta. */
    discontinuous=1;
#endif
    int ok=FN(int(*)(unsigned,int,const float *,unsigned),b,0xc473c0)
        (s->manager,s->handle,m,discontinuous);
    if(ok!=1) {shen_back_surface_release(s,b);s->status=6;return 0;}
    for(unsigned i=0;i<16;i++)s->matrix[i]=m[i];
    s->positioned=1;s->updates++;s->status=1;return 1;
}
