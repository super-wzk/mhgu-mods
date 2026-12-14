/* Classified source-floor sampling reuses the M001/tainted-sea adapter.
 * Do not substitute their species clearances or deeper-combat policy. */
#include <math.h>
#include "ceadeus_water_data.h"
typedef struct {float bed,water;} CeWaterGround;
static void water_wall_query_hook(Cpu *c) {
    uint32_t a=c->r[0];
    /* The real A71AC constructor calls49A84 atA7468 with actor inr0.
     * Only that query and our source mode2 actor use this radius policy.
     * Keep its previous owner, query options, endpoints and native solver. */
    if(c->r[14]==MAIN+0xa746c && private_actor(a) && ce.ready && ce.actor==a &&
       read8(ce.record+442)==2) {
        float multiplier=readf(ce.record+432),radius=CE_WATER_WALL_RADIUS;
        /* Source2135184..51E8: inclusive[.6,2] does not scale radius.
         * GU's upper bound differs. Size2 is not always radius*2. */
        if(multiplier<.6f || multiplier>2.f)radius*=multiplier;
        memcpy(c->simd,&radius,4);
    }
    /* Source group2 EMG departure still uses25AD454/25A3A3C. GU's
     * physical sphere shares C47EF4 with rays, but is outside route_query.
     * Bind the exclusion translation to the real synchronous query and
     * CPU thread; leave other actors, modes and queries with their owner. */
    void *previous=ce.departure_wall_thread;
    ce.departure_wall_thread=NULL;
    if(c->r[14]==MAIN+0xa746c && private_actor(a) && ce.ready && ce.actor==a &&
       read8(ce.record+442)==2 && ce.move_node && read8(a+0x72fc)==2 && read8(a+0x73e0)==5 &&
       read8(a+0x1054)>=1 && read8(a+0x1054)<=2)
        ce.departure_wall_thread=c->thread;
    forward_shared(c,CE_HOST_WALL_QUERY,wall_query_previous);
    ce.departure_wall_thread=previous;
}
static bool ce_water_triangle_height(unsigned i,float x,float z,float *y) {
    const float (*p)[3]=ce_water_triangles[i];
    float d=(p[1][2]-p[2][2])*(p[0][0]-p[2][0])+(p[2][0]-p[1][0])*(p[0][2]-p[2][2]);
    if(fabsf(d)<.00001f)return false;
    float a=((p[1][2]-p[2][2])*(x-p[2][0])+(p[2][0]-p[1][0])*(z-p[2][2]))/d;
    float b=((p[2][2]-p[0][2])*(x-p[2][0])+(p[0][0]-p[2][0])*(z-p[2][2]))/d;
    if(a<-.00001f || b<-.00001f || a+b>1.00001f)return false;
    *y=a*p[0][1]+b*p[1][1]+(1-a-b)*p[2][1];return true;
}
static bool ce_water_replace_bed(float previous,float candidate,float query_y) {
    /* Source213593C..2135974: prefer the highest hit at/below ownY+50.
     * If all hits are above that reference, retain the first hit. Source
     * BVH hit order is a separate boundary of this static mesh adapter. */
    return !isfinite(previous) || (candidate<=query_y &&
        (previous>query_y || candidate>previous));
}
static CeWaterGround ce_water_ground(unsigned area,unsigned state,float x,float y,float z) {
    int cx=(int)floorf(x/1000),cz=(int)floorf(z/1000);
    CeWaterGround q={-INFINITY,-INFINITY};
    for(unsigned c=0;c<sizeof ce_water_cells/sizeof ce_water_cells[0];c++) {
        if(ce_water_cells[c].area!=(int)area || ce_water_cells[c].x!=cx || ce_water_cells[c].z!=cz)continue;
        for(unsigned j=0;j<ce_water_cells[c].count;j++) {
            unsigned i=ce_water_indices[ce_water_cells[c].start+j];float h;
            /* Original20CF0E8 rejects a group when area-state & gate !=0. */
            if((state&ce_water_gates[i]) || !ce_water_triangle_height(i,x,z,&h))continue;
            if((ce_water_kinds[i]&4) && h>q.water)q.water=h;
            if((ce_water_kinds[i]&1) && ce_water_replace_bed(q.bed,h,y+50.f))q.bed=h;
        }
        break;
    }
    return q;
}
static void water_height_hook(Cpu *c) {
    uint32_t a=c->r[0];
    if(!private_actor(a) || ce.actor!=a || !ce.ready || read8(ce.record+442)!=2) {
        forward_shared(c,CE_HOST_WATER_HEIGHT,height_previous);return;
    }
    /* Source25AD95C mode2. The supported handlers have no producer for
     * source2C6 or an earlier2C4 surface clamp; these flags are not donor
     * bytes. A62D4's movement/wall solve and BDF1C have already executed. */
    uint32_t rec=ce.record,area=read8(a+0x1054);
    if(!read8(rec+1468) && !ce.gu.failed && area>=1 && area<=3) {
        CeWaterGround q=ce_water_ground(area,ce.wall_bits[area],readf(rec+64),readf(rec+68),readf(rec+72));
        float y=readf(rec+68),scale=readf(rec+428)*readf(rec+432);
        if(isfinite(q.water) && !ce.demo.surface_hold) {
            float upper=fmaf(-CE_WATER_SURFACE_CLEARANCE,scale,q.water);
            if(y>=upper)y=upper;
        }
        /* Never let the land query's water polygon become the seabed.
         * No fabricated floor is supplied where the pinned mesh has none. */
        put32(rec+1456,isfinite(q.bed)?1:0);
        if(isfinite(q.bed)) {
            float lower=fmaf(CE_WATER_BED_CLEARANCE,scale,q.bed);
            memcpy((void *)(GB+rec+1460),&q.bed,4);
            if(y<=lower)y=lower;
        }
        memcpy((void *)(GB+rec+68),&y,4);
    }
    c->r[0]=0;
}
