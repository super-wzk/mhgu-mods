/* Loaded GU scene -> raw3U query inputs. 1819B8 owns construction of its
 * filter/ray/collector. Scoped hooks alter only query values, never vtables.
 * Source upper segment is carried by an upward ray with the same closed
 * interval; selection considers every callback, not the first16 hits. */
#ifndef DIRE_ENGINE_QUERY_NATIVE_H
#define DIRE_ENGINE_QUERY_NATIVE_H
#include "dire_engine_query.h"

/* BEGIN GENERATED INSTALLED COLLISION ATTRIBUTES */
/* tools/prepare_installed_collision.py; geometry and GU hunter attributes stay unchanged. */
static const struct {unsigned index,installed[5],source[5];} dire_collision_groups[]={
{0,{0x3u,0x0u,0x0u,0x0u,0x0u},{0x40000000u,0x4u,0x0u,0x0u,0x0u}},
{1,{0x2000000u,0x1000001u,0x1u,0x0u,0x0u},{0x40000000u,0x0u,0x8000u,0x0u,0x0u}},
{2,{0x2000000u,0x1000001u,0x1u,0x0u,0x0u},{0x40000000u,0x1u,0x8000u,0x0u,0x0u}},
{3,{0x3u,0x0u,0x0u,0x0u,0x0u},{0x40000000u,0x4u,0x9u,0x0u,0x0u}},
{4,{0x2000000u,0x1000001u,0x1u,0x0u,0x0u},{0x40000000u,0x20u,0x30u,0x0u,0x0u}},
{5,{0x2000000u,0x1000001u,0x1u,0x0u,0x0u},{0x40000000u,0x1u,0x106u,0x0u,0x0u}},
{6,{0x2000000u,0x1000001u,0x1u,0x0u,0x0u},{0x40000000u,0x2u,0x9u,0x0u,0x0u}},
{7,{0x2000000u,0x1000001u,0x1u,0x0u,0x0u},{0x40000000u,0x2u,0xau,0x0u,0x0u}},
{8,{0x2000000u,0x1000001u,0x1u,0x0u,0x0u},{0x40000000u,0x0u,0x7u,0x0u,0x0u}},
{9,{0x2000000u,0x1000001u,0x1u,0x0u,0x0u},{0x40000000u,0x1u,0x8100u,0x0u,0x0u}},
{10,{0x2000000u,0x1000001u,0x1u,0x0u,0x0u},{0x40000000u,0x2u,0x8000u,0x0u,0x0u}},
{0,{0x2000411u,0x0u,0x1u,0x0u,0x0u},{0x40000411u,0x0u,0x9u,0x0u,0x0u}},
{1,{0x2000433u,0x0u,0x1u,0x0u,0x0u},{0x40000433u,0x0u,0x0u,0x0u,0x0u}},
{2,{0x2000005u,0x0u,0x1u,0x0u,0x0u},{0x40000005u,0x0u,0x0u,0x0u,0x0u}},
{3,{0x2000002u,0x0u,0x1u,0x0u,0x0u},{0x40000002u,0x0u,0x0u,0x0u,0x0u}},
{4,{0x2000415u,0x0u,0x1u,0x0u,0x0u},{0x40000415u,0x0u,0x9u,0x0u,0x0u}},
{5,{0x2000451u,0x0u,0x1u,0x0u,0x0u},{0x40000451u,0x0u,0x0u,0x0u,0x0u}},
{6,{0x2000491u,0x0u,0x1u,0x0u,0x0u},{0x40000491u,0x0u,0x0u,0x0u,0x0u}},
{7,{0x2000010u,0x0u,0x1u,0x0u,0x0u},{0x40000010u,0x0u,0x9u,0x0u,0x0u}},
};
static inline bool dire_engine_query_source_words(DireEngineRead read,void *context,
        unsigned hit,unsigned words[5]) {
    unsigned triangle;uint16_t index;
    if(!read(context,hit+0x38,&triangle,4) || !triangle ||
       !read(context,triangle+18,&index,2))return dmcap_false(__FILE__,__func__,__LINE__);
    for(unsigned i=0;i<sizeof dire_collision_groups/sizeof *dire_collision_groups;i++) {
        if(index==dire_collision_groups[i].index &&
           !memcmp(words,dire_collision_groups[i].installed,20)) {
            memcpy(words,dire_collision_groups[i].source,20);break;
        }
    }
    return true;
}
/* END GENERATED INSTALLED COLLISION ATTRIBUTES */

typedef struct DireQueryNative DireQueryNative;
typedef bool (*DireQueryExecute)(void *,DireQueryNative *,uint8_t);
struct DireQueryNative {
    DireCombatNative *native;
    DireEngineRead read;
    void *read_context,*execute_context;
    DireQueryExecute execute;
    unsigned manager,count,seen;
    float start[3],end[3];
    DireQueryHit hits[DIRE_QUERY_HITS];
    bool active,upper,prepared,failed;
};

/* C3FC44..CCC selects32 native area trees. CA0670 reads each live root's
 * minY+14/maxY+24. These are registered WORLD bounds, not resource-local
 * A0/B0 bounds and not an actor-relative guessed ray length. */
static inline bool dire_engine_query_native_top(DireQueryNative *q,float *top) {
    bool found=false;
    for(unsigned i=0;i<32;i++) {
        unsigned root;
        if(!q->read(q->read_context,q->manager+0xdc+0x40*i,&root,4))return dmcap_false(__FILE__,__func__,__LINE__);
        if(root) {
            float y;
            if(!q->read(q->read_context,root+0x24,&y,4))return dmcap_false(__FILE__,__func__,__LINE__);
            if(!found || y>*top)*top=y;
            found=true;
        }
    }
    return found;
}

static inline bool dire_engine_query_native_prepare(DireQueryNative *q,
        unsigned shape,unsigned filter) {
    if(!q->active || q->prepared)return dmcap_false(__FILE__,__func__,__LINE__);
    float ray[4]={q->start[0],q->start[1],q->start[2],q->upper?1.f:-1.f};
    const unsigned mask=0x3fffffff;
    /* C47EF4's bit40000000 is a predicate inversion bit. FFFFFFFF rejects
     * the imported resource40000000 groups. Source categories are separate. */
    q->prepared=q->native->write(q->native->context,shape+0x10,ray,sizeof ray) &&
        q->native->write(q->native->context,filter+0xc,&mask,4);
    if(!q->prepared)q->failed=true;
    return q->prepared;
}

/* Same precedence as actual181F40: kind, custom, dynamic, static. Imported
 * T002 SBC hits are CUSTOM (34/40), not the static2C layout used by D029's
 * isolated getter check. Native payload xyz/normal are already world-space
 * (C3DE4C..C3DF34), including transformed scene entries. */
static inline bool dire_engine_query_native_decode(DireQueryNative *q,
        const DireCombatNative *decode,unsigned hit,unsigned payload,DireQueryHit *out) {
    unsigned kind,custom,dynamic,group;
    float geometry[7];
    if(!q->read(q->read_context,hit+0x1c,&kind,4) ||
       !q->read(q->read_context,hit+0x34,&custom,4) ||
       !q->read(q->read_context,hit+0x18,&dynamic,4) ||
       !q->read(q->read_context,payload,geometry,sizeof geometry) || kind!=~0u)return dmcap_false(__FILE__,__func__,__LINE__);
    if(custom) {
        /*181F90 reads attribute1 from this exact original group pointer. */
        unsigned words[5];
        if(!q->read(q->read_context,hit+0x40,&group,4) || !group ||
           !q->read(q->read_context,group,words,sizeof words))return dmcap_false(__FILE__,__func__,__LINE__);
        if(!dire_engine_query_source_words(q->read,q->read_context,hit,words))return dmcap_false(__FILE__,__func__,__LINE__);
        *out=(DireQueryHit){.resource=words[0],.y=geometry[1],.valid=true};
        memcpy(out->attribute,words+1,16);memcpy(out->normal,geometry+4,12);
        return true;
    }
    if(dynamic)return dmcap_false(__FILE__,__func__,__LINE__); /* verified dynamic decoder remains a separate gap */
    return dire_engine_query_static_hit(decode,q->read,q->read_context,hit,
        geometry[1],geometry+4,out);
}
static inline void dire_engine_query_native_hit(DireQueryNative *q,
        const DireCombatNative *decode,unsigned hit,unsigned payload) {
    q->seen++;
    if(!q->upper && q->count==DIRE_QUERY_HITS)return;
    DireQueryHit h;
    if(!dire_engine_query_native_decode(q,decode,hit,payload,&h)) {
        q->failed=true;return;
    }
    if(q->upper) {
        if(!(h.attribute[0]&0x10) || h.y<q->start[1] || h.y>q->end[1])return;
        if(!q->count || h.y<q->hits[0].y)q->hits[0]=h;
        q->count=1;
    } else q->hits[q->count++]=h;
}
static inline bool dire_engine_query_native_run(DireQueryNative *q,uint8_t area) {
    q->count=q->seen=0;q->prepared=q->failed=false;
    memset(q->hits,0,sizeof q->hits);
    if(q->active || !q->execute || area>=32)return dmcap_false(__FILE__,__func__,__LINE__);
    q->active=true;
    bool ok=q->execute(q->execute_context,q,area);
    q->active=false;
    return ok && q->prepared && !q->failed;
}
static inline bool dire_engine_query_native_collect(void *context,const float *xyz,
        uint8_t area,unsigned mask,unsigned exclude,DireQueryHit *out) {
    DireQueryNative *q=context;
    if(mask!=0xffff || exclude!=4)return dmcap_false(__FILE__,__func__,__LINE__);
    memcpy(q->start,xyz,12);q->upper=false;
    if(!dire_engine_query_native_run(q,area))return dmcap_false(__FILE__,__func__,__LINE__);
    memcpy(out,q->hits,sizeof q->hits);return true;
}
static inline bool dire_engine_query_native_upper(void *context,const float *start,
        const float *end,uint8_t area,unsigned mask,DireQueryHit *out) {
    DireQueryNative *q=context;
    if(mask!=0x10)return dmcap_false(__FILE__,__func__,__LINE__);
    memcpy(q->start,start,12);memcpy(q->end,end,12);q->upper=true;
    if(!dire_engine_query_native_run(q,area))return dmcap_false(__FILE__,__func__,__LINE__);
    *out=q->hits[0];return true;
}
static inline void dire_engine_query_native_attach(DireQueryScene *scene,
        DireQueryNative *q,DireCombatNative *native,DireEngineRead read,void *read_context,
        DireQueryExecute execute,void *execute_context) {
    *q=(DireQueryNative){.native=native,.read=read,.read_context=read_context,
        .execute=execute,.execute_context=execute_context};
    *scene=(DireQueryScene){q,dire_engine_query_native_collect,dire_engine_query_native_upper};
}
#endif
