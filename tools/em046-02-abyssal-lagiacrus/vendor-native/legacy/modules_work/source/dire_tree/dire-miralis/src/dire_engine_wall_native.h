/* Source wall kinds0/1/2: native182374/C25C48 scene transport.
 * Reuse the water project's actual182374 interface with source filter bits,
 * but exclude GU actor callbacks and all its mode/radius/position policies.
 * Full source2132E0C geometry/movement equivalence is not certified.
 * Land policies are scoped to the actual predicate/response callbacks.
 * Kind5 retains source800 contact replacement/removal on native contacts.
 */
#ifndef DIRE_ENGINE_WALL_NATIVE_H
#define DIRE_ENGINE_WALL_NATIVE_H
#include "dire_engine_wall.h"
#include "dire_engine_query_native.h"
typedef struct DireWallNative DireWallNative;
typedef bool (*DireWallExecute)(void *,DireWallNative *,const DireWallRequest *,DireWallResult *);
struct DireWallNative {
    DireCombatNative *native;
    DireEngineRead read;
    void *read_context,*execute_context;
    DireWallExecute execute;
    DireWallResult *result;
    const DireWallRequest *request;
    bool active,failed,prepared;
    unsigned manager,seen;
    struct {unsigned triangle;float vertices[3][3];} geometry[DIRE_WALL_CONTACTS];
};
/*2132C60: remove an old800 contact if any of its vertices is behind the
 * incoming triangle plane. Keep float32 products and source FMA order. */
static inline bool dire_engine_wall_native_behind(const float a[3][3],const float b[3][3]) {
    float u[3],v[3],n[3];
    for(unsigned i=0;i<3;i++){u[i]=a[1][i]-a[0][i];v[i]=a[2][i]-a[0][i];}
    n[0]=fmaf(u[1],v[2],-(u[2]*v[1]));
    n[1]=fmaf(u[2],v[0],-(u[0]*v[2]));
    n[2]=fmaf(u[0],v[1],-(u[1]*v[0]));
    float length=sqrtf(fmaf(n[2],n[2],fmaf(n[0],n[0],n[1]*n[1])));
    float inv=1.f/length;
    for(unsigned i=0;i<3;i++)n[i]=n[i]*inv;
    for(unsigned i=0;i<3;i++) {
        float d=(b[i][1]-a[0][1])*n[1];
        d=fmaf(b[i][0]-a[0][0],n[0],d);
        d=fmaf(b[i][2]-a[0][2],n[2],d);
        if(d < -0.001953125f)return true;
    }
    return dmcap_false(__FILE__,__func__,__LINE__);
}
/*21333DC/213AD38: the reference is source previous record Y, without
 * the shape offset. Reject only when it is >= ALL three actual vertices.
 * Imported T002 triangles use the identity-custom38/3C representation. */
static inline bool dire_engine_wall_native_accept(DireWallNative *h,unsigned raw,
        unsigned *accepted) {
    uint8_t transformed;unsigned custom,triangle,vertices;uint16_t ids[3];
    if(!h->request || !h->read(h->read_context,raw+0x48,&transformed,1) || transformed ||
       !h->read(h->read_context,raw+0x34,&custom,4) || !custom ||
       !h->read(h->read_context,raw+0x38,&triangle,4) || !triangle ||
       !h->read(h->read_context,raw+0x3c,&vertices,4) || !vertices ||
       !h->read(h->read_context,triangle+12,ids,sizeof ids))return dmcap_false(__FILE__,__func__,__LINE__);
    float reference=h->request->previous[1]-h->request->offset[1];
    *accepted=0;
    for(unsigned i=0;i<3;i++) {
        float y;
        if(!h->read(h->read_context,vertices+16u*ids[i]+4,&y,4))return dmcap_false(__FILE__,__func__,__LINE__);
        if(reference<y)*accepted=1;
    }
    return true;
}
/*2134220..4284 restores source targetY after EACH near-horizontal
 * response. Native C28A98 owns base and remaining movement separately;
 * C26F54 consumes their sum on its next iteration. Never clamp final XYZ. */
static inline bool dire_engine_wall_native_response(DireWallNative *h,unsigned base,
        unsigned movement,unsigned normal) {
    float y,ny;
    if(!h->request || !h->read(h->read_context,normal+4,&ny,4))return dmcap_false(__FILE__,__func__,__LINE__);
    if(fabsf(ny)>=0.001953125f)return true;
    if(!h->read(h->read_context,base+4,&y,4))return dmcap_false(__FILE__,__func__,__LINE__);
    y=h->request->current[1]-y;
    return h->native->write(h->native->context,movement+4,&y,4);
}
/* Source2C8FC54 calls the REAL2C8F290 constructor with strategy0,
 * iterations10,C3=1,C6=0. GU182374's options20000 instead sets strategy2.
 * GU also overwrites iterations54 to4. Change these two verified fields after the native
 * constructor, before any geometry. Keep its native callback descriptors. */
static inline bool dire_engine_wall_native_prepare(DireWallNative *h,unsigned filter) {
    const unsigned policy[2]={0,10};
    unsigned exclude;
    if(!h->active || h->prepared)return dmcap_false(__FILE__,__func__,__LINE__);
    /* Installed r49 groups use02000000 instead of source40000000.
     * C47EF4 interprets40000000 as inversion, before any hit callback.
     * Move that inversion to this private query's mask; keep low exclusion
     * bits (A08), geometry and the hunter's original scene untouched. */
    if(!h->read(h->read_context,filter+0xc,&exclude,4))return dmcap_false(__FILE__,__func__,__LINE__);
    exclude^=0x40000000u;
    h->prepared=h->native->write(h->native->context,filter+0xc,&exclude,4) &&
        h->native->write(h->native->context,filter+0x50,policy,sizeof policy);
    if(!h->prepared)((void)dmcap_false(__FILE__,__func__,__LINE__),h->failed=true);
    return h->prepared;
}
static inline void dire_engine_wall_native_hit(DireWallNative *h,unsigned contact,unsigned raw) {
    h->seen++;
    bool special=h->request->kind==5;
    if(!special && h->result->count==DIRE_WALL_CONTACTS)return;
    uint8_t transformed;unsigned custom,triangle;
    /*C210C4/C2119C use contact180/190 only when raw48 is zero. Never
     * reinterpret transformed or dynamic hits using that identity layout. */
    if(!h->read(h->read_context,raw+0x48,&transformed,1) || transformed ||
       !h->read(h->read_context,raw+0x34,&custom,4) || !custom ||
       !h->read(h->read_context,raw+0x38,&triangle,4) || !triangle) {
        ((void)dmcap_false(__FILE__,__func__,__LINE__),h->failed=true);return;
    }
    DireQueryNative decoder={.read=h->read,.read_context=h->read_context};
    DireQueryHit hit;
    if(!dire_engine_query_native_decode(&decoder,h->native,raw,contact+0x180,&hit)) {
        ((void)dmcap_false(__FILE__,__func__,__LINE__),h->failed=true);return;
    }
    DireWallContact c={.category=(uint16_t)hit.attribute[0],
        .flags=(uint8_t)(hit.attribute[1]>>8)};
    /* Source2134518 gets the TRIANGLE normal through2130A40. Native190
     * is the sphere response normal and differs on an edge/vertex contact.
     * 183240's identity-custom path reads this actual triangle38 normal. */
    if(!h->read(h->read_context,triangle,c.normal,12)){((void)dmcap_false(__FILE__,__func__,__LINE__),h->failed=true);return;}
    if(!h->read(h->read_context,contact+0x180,c.point,12)){((void)dmcap_false(__FILE__,__func__,__LINE__),h->failed=true);return;}
    if(!special) {h->result->contacts[h->result->count++]=c;return;}
    unsigned vertices;uint16_t ids[3];float points[3][3];
    if(!h->read(h->read_context,raw+0x3c,&vertices,4) || !vertices ||
       !h->read(h->read_context,triangle+12,ids,sizeof ids)){((void)dmcap_false(__FILE__,__func__,__LINE__),h->failed=true);return;}
    for(unsigned i=0;i<3;i++)
        if(!h->read(h->read_context,vertices+16u*ids[i],points[i],12)){((void)dmcap_false(__FILE__,__func__,__LINE__),h->failed=true);return;}
    DireWallResult *r=h->result;bool replaced=false;
    if(c.category&0x800) {
        const float zero[3]={0};
        uint16_t yaw=dire_engine_wall_direction(zero,c.normal);
        /*21342EC: compare every contact, including non800 contacts. At
         * capacity replacements still run; do not early-return at ten. */
        for(unsigned i=0;i<r->count;i++)
            if(yaw==dire_engine_wall_direction(zero,r->contacts[i].normal)) {
                r->contacts[i]=c;h->geometry[i].triangle=triangle;
                memcpy(h->geometry[i].vertices,points,sizeof points);replaced=true;
            }
    }
    if(!replaced && r->count<DIRE_WALL_CONTACTS) {
        unsigned i=r->count++;r->contacts[i]=c;h->geometry[i].triangle=triangle;
        memcpy(h->geometry[i].vertices,points,sizeof points);
    }
    if(c.category&0x800) {
        /*21345C0: source advances the index even after left-shifting the
         * list. Preserve that order rather than applying a new deduper. */
        for(unsigned i=0;i<r->count;i++)
            if((r->contacts[i].category&0x800) && h->geometry[i].triangle!=triangle &&
               dire_engine_wall_native_behind(points,h->geometry[i].vertices)) {
                for(unsigned j=i+1;j<r->count;j++) {
                    r->contacts[j-1]=r->contacts[j];h->geometry[j-1]=h->geometry[j];
                }
                r->count--;r->swept=true;
            }
    }
}
static inline bool dire_engine_wall_native_solve(void *context,const DireWallRequest *q,DireWallResult *r) {
    DireWallNative *h=context;
    if((q->kind>2 && q->kind!=5) || q->mask!=0xffff || q->area>=32 || !h->execute || h->active)return dmcap_false(__FILE__,__func__,__LINE__);
    *r=(DireWallResult){0};h->result=r;h->request=q;
    h->seen=0;h->failed=h->prepared=false;h->active=true;
    bool ok=h->execute(h->execute_context,h,q,r);
    h->active=false;h->result=NULL;h->request=NULL;return ok && h->prepared && !h->failed;
}
static inline void dire_engine_wall_native_attach(DireWallScene *scene,DireWallNative *h,
        DireCombatNative *native,DireEngineRead read,void *read_context,
        DireWallExecute execute,void *execute_context) {
    *h=(DireWallNative){.native=native,.read=read,.read_context=read_context,
        .execute=execute,.execute_context=execute_context};
    *scene=(DireWallScene){h,dire_engine_wall_native_solve};
}
#endif
