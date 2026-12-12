#include "legacy_hit_runtime.h"
#include "legacy_stdlib.h"
#include "legacy_string.h"
#include "legacy_math.h"
#define CAP 48
typedef struct HitSlot {GuShell *shell;LucentBattleAttack q;uint32_t seen,submitted;} HitSlot;
struct LucentHitRuntime {
    GuShellHost h;uint32_t owner,hts;uint8_t row[56];
    LucentHitFeedback feedback;void *context;HitSlot slots[CAP];
    uint32_t live,created,closed,prepared,finished,contacts,fault,stopping,busy,scanning;
};
static int close_slot(LucentHitRuntime*s,HitSlot*p){
    if(!p->shell)return 1;
    int r=ls_shell_close(p->shell);
    if(r==1){if(!ls_shell_destroy(p->shell)){s->fault=1;return -1;}
        memset(p,0,sizeof *p);s->live--;s->closed++;}
    else if(r<0)s->fault=2;
    return r;
}
LS_API LucentHitRuntime *ls_hits_open(const GuShellHost*h,uint32_t owner,uint32_t hts,
    const uint8_t row[56],uint32_t bound,LucentHitFeedback feedback,void*context){
    if(!h||h->engine.version!=1||h->engine.busy||!h->engine.read||!h->engine.write||
       !h->engine.call||!h->allocate||!h->release||!owner||!hts||!row||bound!=1||!feedback)return NULL;
    LucentHitRuntime*s=calloc(1,sizeof *s);if(!s)return NULL;
    s->h=*h;s->owner=owner;s->hts=hts;memcpy(s->row,row,56);s->feedback=feedback;s->context=context;return s;
}
static int valid(const LucentBattleAttack*q){
    if(!q->object||!q->generation||!q->tick||q->area>1||q->active>1||q->mask!=0xc0002||
       q->mode>3||q->contact>255||!isfinite(q->power)||q->power<0||q->power>32767||
       !isfinite(q->amount)||q->amount<0||q->amount>32767||
       !isfinite(q->radius)||q->radius<0||!isfinite(q->window_start)||!isfinite(q->window_end))return 0;
    for(unsigned j=0;j<3;j++)if(!isfinite(q->current[j])||!isfinite(q->previous[j]))return 0;
    return 1;
}
LS_API int ls_hits_prepare(LucentHitRuntime*s,const LucentBattleAttack*q,uint32_t count){
    if(!s||s->busy||s->fault||s->stopping||s->scanning||count>CAP||(count&&!q))return 0;
    /* Reject a malformed batch before changing any native object. */
    for(unsigned i=0;i<count;i++){
        if(!valid(q+i)||(i&&q[i].tick!=q[0].tick))return 0;
        for(unsigned j=0;j<i;j++)if(q[i].object==q[j].object)return 0;
        for(unsigned j=0;j<CAP;j++)if(s->slots[j].shell&&s->slots[j].q.object==q[i].object&&
            s->slots[j].q.generation==q[i].generation&&q[i].tick<=s->slots[j].q.tick)return 0;
    }
    /* The native cache has 64 entries. Reserve the entire batch before any
     * constructor, shape append or intrusive-list mutation; a per-shell
     * check alone could publish only a prefix of the source emission batch. */
    uint32_t needed=0,manager=0,used=0;
    for(unsigned i=0;i<count;i++)
        if(q[i].mode<2&&q[i].active&&q[i].window_start<=0)needed++;
    if(needed){
        if(!s->h.engine.read(s->h.engine.context,s->h.engine.base+0x1857830,&manager,4)||
           manager<4096||(manager&3)||manager>UINT32_MAX-0x2834||
           !s->h.engine.read(s->h.engine.context,manager+0x2830,&used,4)||
           used>64||needed>64-used)return 0;
    }
    s->busy=1;
    for(unsigned j=0;j<CAP;j++){HitSlot*p=s->slots+j;p->seen=p->submitted=0;
        if(!p->shell)continue;
        for(unsigned i=0;i<count;i++)if(q[i].object==p->q.object&&q[i].generation==p->q.generation&&q[i].mode<2&&q[i].active&&q[i].window_start<=0)p->seen=1;
        if(!p->seen&&close_slot(s,p)!=1){s->fault=s->fault?s->fault:3;goto bad;}
    }
    for(unsigned i=0;i<count;i++){
        if(q[i].mode>=2||!q[i].active||q[i].window_start>0)continue;
        HitSlot*p=NULL;
        for(unsigned j=0;j<CAP;j++)if(s->slots[j].shell&&s->slots[j].q.object==q[i].object&&s->slots[j].q.generation==q[i].generation){p=s->slots+j;break;}
        if(!p){for(unsigned j=0;j<CAP;j++)if(!s->slots[j].shell){p=s->slots+j;break;}
            if(!p){s->fault=4;goto bad;}
            p->q=q[i];p->shell=ls_shell_open(&s->h,s->owner,s->hts,s->row,q[i].object,q[i].generation,1);
            if(!p->shell){s->fault=5;goto bad;}s->live++;s->created++;
        }
        /* Normal native geometry prepass already ran. Prepare this newly
         * submitted attack once without another native/source clock tick,
         * checking cache admission before publishing the intrusive list link. */
        if(!ls_shell_sync(p->shell,q+i)||!ls_shell_prepare(p->shell)||!ls_shell_register(p->shell)){s->fault=6;goto bad;}
        p->q=q[i];p->seen=p->submitted=1;
    }
    s->prepared++;s->scanning=1;s->busy=0;return 1;
bad:s->stopping=1;
    /* Nothing partially prepared is allowed to enter the original scan. */
    for(unsigned j=0;j<CAP;j++)if(s->slots[j].shell)close_slot(s,s->slots+j);
    s->busy=0;return 0;
}
LS_API int ls_hits_finish(LucentHitRuntime*s){
    if(!s||s->busy||s->fault||!s->scanning)return 0;
    s->busy=1;
    for(unsigned i=0;i<CAP;i++){HitSlot*p=s->slots+i;if(!p->submitted)continue;
        uint32_t contact;
        if(!ls_shell_contact(p->shell,&contact)){s->fault=9;goto bad;}
        if(contact!=255){
            if(!s->feedback(s->context,p->q.object,p->q.generation,p->q.tick,contact)){s->fault=10;goto bad;}
            s->contacts++;
        }
        if(!ls_shell_disarm(p->shell)){s->fault=11;goto bad;}
    }
    s->finished++;s->scanning=0;s->busy=0;return 1;
bad:s->stopping=1;s->scanning=0;
    for(unsigned i=0;i<CAP;i++)if(s->slots[i].shell)close_slot(s,s->slots+i);
    s->busy=0;return 0;
}
LS_API int ls_hits_close(LucentHitRuntime*s){
    if(!s)return 1;if(s->busy||s->scanning)return -1;
    s->stopping=1;s->busy=1;int result=1;
    for(unsigned i=0;i<CAP;i++){int r=close_slot(s,s->slots+i);if(r<0)result=-1;else if(!r&&result>0)result=0;}
    s->busy=0;return result;
}
LS_API int ls_hits_destroy(LucentHitRuntime*s){
    if(!s)return 1;if(s->busy||s->scanning||s->live)return 0;free(s);return 1;
}
LS_API int ls_hits_state(LucentHitRuntime*s,uint32_t out[8]){
    if(!s||!out||s->busy)return 0;
    uint32_t v[8]={s->live,s->created,s->closed,s->prepared,s->finished,s->contacts,s->fault,s->stopping};memcpy(out,v,sizeof v);return 1;
}
