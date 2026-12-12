#include "../stage-m1/shen_scope.h"
/* Per-contact observation before GU merges four Shen legs into two host slots.
 * Developer package only. No GU damage/part/action/world writes; no inferred
 * FU classifier. All five direct 9D6F8 callers retain their native arguments.
 * Callsite identity supplies the still-live BDD pointer, before it is lost.
 */
#include "../stage-m1/event3_native.h"
extern unsigned shen_game_base;
#define PART_MAIN shen_game_base
#define PF(t,p,o) (*(t volatile *)((unsigned char *)(p)+(o)))
#define PART_RING 32u
extern unsigned char *shen_module_runtime;
extern unsigned shen_module_ready,shen_module_token;
#ifdef SHEN_HUNTER_SOURCES
extern void shen_m4_hit_reset(void);
extern void shen_m4_hit_begin(unsigned,const unsigned *,unsigned,unsigned);
extern void shen_m4_hit_end(unsigned,int);
#endif
#ifdef SHEN_BODY_PORT
#include "../stage-m3a/body_adapter.h"
#endif
typedef struct {
    unsigned sequence,token,owner,area,site,body,host_part;
    int input,kind,effective;
    unsigned before,after,bone_a,bone_b,shape,hitzone,body_part,flags,mask;
    int hp;
    unsigned host_action;
} ShenPartHit;
typedef struct {
    unsigned version,head,count,total,overwritten,pending,unpaired;
    ShenPartHit active,rows[PART_RING];
} ShenPartInput;
ShenPartInput shen_m2_parts={.version=1};
#ifdef SHEN_M2_REACTIONS
extern void shen_m2_reaction_contact(unsigned,unsigned,int,unsigned);
#ifdef SHEN_BODY_PORT
extern void shen_m2_reaction_contact_part(unsigned,unsigned,int,unsigned);
#endif
extern int shen_m2_reaction_dispatch(void *,unsigned);
unsigned shen_m2_reaction_dispatch_hook(void *unused,ShenNativeHookFrame *f) {
    (void)unused;
    f->r[1]=PF(unsigned short,f->r[0],f->r[1]); /* displaced LDRH */
    if(shen_m2_reaction_dispatch((void *)f->r[4],f->r[1]))return PART_MAIN+0x9a9c0;
    return PART_MAIN+0x9a848;
}
#endif

void shen_m2_parts_reset(void) {
    /* Clear bounded observation state only, never touch the GU object. */
    unsigned *p=(unsigned *)&shen_m2_parts;
    for(unsigned i=0;i<sizeof(shen_m2_parts)/sizeof(unsigned);i++)p[i]=0;
    shen_m2_parts.version=1;
#ifdef SHEN_HUNTER_SOURCES
    shen_m4_hit_reset();
#endif
}
static int part_scope(void *obj) {
    if(!shen_module_ready || !obj ||
       PF(unsigned,shen_module_runtime,496)!=(unsigned)obj ||
       !shen_sdk_identity(obj))return 0;
    unsigned area=PF(unsigned char,obj,0x1054);
    #ifdef SHEN_FULL_QUEST
    if(area<1 || area>5)return 0;
#elif defined(SHEN_FORTRESS_BATTLE)
    if(area!=5)return 0;
#elif defined(SHEN_MARCH_ROUTE)
    if(area<1 || area>4)return 0;
#else
    if(area!=1 && area!=2)return 0;
#endif
    void *q=PF(void *,PART_MAIN+0x1838d28,0);q=q?PF(void *,q,0):0;
    if(!q || PF(unsigned,q,0xe0)!=SHEN_QUEST_ID)return 0;
    void *rec=PF(void *,obj,0x1428);
    return rec && PF(int,rec,0x370)>0 &&
        !(PF(unsigned,shen_module_runtime,500)==3 && PF(unsigned,shen_module_runtime,16)==7);
}
unsigned shen_m2_part_begin_hook(void *unused,ShenNativeHookFrame *f) {
    (void)unused;
    unsigned site=f->r[14]-PART_MAIN-4,body=0;
    switch(site) {
    case 0x171b70:case 0x174208:body=f->r[11];break;
    case 0x1733b8:body=f->r[9];break;
    case 0x175300:body=f->r[10];break;
    case 0x17777c:body=PF(unsigned,f->r[13],0xd0);break;
    default:return PART_MAIN+0x9d6f8;
    }
    void *obj=(void *)f->r[0];
    if(!part_scope(obj))return PART_MAIN+0x9d6f8;
    /* Pending overlap is diagnostic loss, never permission to alter a hit. */
    if(shen_m2_parts.pending){shen_m2_parts.unpaired++;return PART_MAIN+0x9d6f8;}
    ShenPartHit *r=&shen_m2_parts.active;
#ifndef SHEN_DISABLE_HOT_TRACE
    for(unsigned i=0;i<sizeof(*r)/sizeof(unsigned);i++)((unsigned volatile *)r)[i]=0;
#endif
    r->token=shen_module_token;r->owner=(unsigned)obj;r->area=PF(unsigned char,obj,0x1054);
    r->site=site;r->body=body;r->host_part=f->r[1];r->input=(int)f->r[2];r->kind=(int)f->r[3];
    r->bone_a=body?PF(unsigned short,body,0):0;
#ifndef SHEN_DISABLE_HOT_TRACE
    void *rec=PF(void *,obj,0x1428);
    r->before=r->host_part<8?PF(unsigned short,rec,0x488+2*r->host_part):0;
    if(body) {
        r->bone_b=PF(unsigned short,body,2);
        r->shape=PF(unsigned short,body,4);r->hitzone=PF(unsigned short,body,6);
        r->body_part=PF(unsigned short,body,8);r->flags=PF(unsigned short,body,10);
        r->mask=PF(unsigned short,body,12);
    }
    r->hp=PF(int,rec,0x370);r->host_action=PF(unsigned short,obj,0x73e0);
#endif
    shen_m2_parts.pending=1;
#ifdef SHEN_HUNTER_SOURCES
    shen_m4_hit_begin(PART_MAIN,f->r,shen_module_token,r->area);
#endif
    return PART_MAIN+0x9d6f8;
}
void shen_sdk_part_end(unsigned owner, unsigned caller, int effective) {
    ShenPartHit *r=&shen_m2_parts.active;
    if(shen_m2_parts.pending && r->owner==owner && caller==PART_MAIN+r->site+4) {
        r->effective=effective;
#ifdef SHEN_HUNTER_SOURCES
        shen_m4_hit_end(r->owner,r->effective);
#endif
#ifndef SHEN_DISABLE_HOT_TRACE
        void *rec=PF(void *,r->owner,0x1428);
        r->after=r->host_part<8?PF(unsigned short,rec,0x488+2*r->host_part):0;
#endif
#ifdef SHEN_M2_REACTIONS
#ifdef SHEN_BODY_PORT
        if(shen_body_binding.owner==r->owner) {
            /* Once bound, a foreign/changed row is unknown; never fall back
             * to legacy bone guesses for a rejected candidate contact. */
            unsigned part=shen_body_part(&shen_body_binding,r->owner,(void *)r->body);
            shen_m2_reaction_contact_part(r->owner,part,r->effective,(unsigned)r->kind);
        } else
#endif
        shen_m2_reaction_contact(r->owner,r->bone_a,r->effective,(unsigned)r->kind);
#endif
#ifndef SHEN_DISABLE_HOT_TRACE
        r->sequence=++shen_m2_parts.total;
        unsigned volatile *dst=(unsigned volatile *)&shen_m2_parts.rows[shen_m2_parts.head];
        for(unsigned i=0;i<sizeof(*r)/sizeof(unsigned);i++)dst[i]=((unsigned volatile *)r)[i];
        shen_m2_parts.head=(shen_m2_parts.head+1)%PART_RING;
        if(shen_m2_parts.count<PART_RING)shen_m2_parts.count++;
        else shen_m2_parts.overwritten++;
#endif
        shen_m2_parts.pending=0;
    }
}
