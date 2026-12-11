#include "legacy_gu_attack.h"
#include "legacy_stdlib.h"
#include "legacy_string.h"
#include "legacy_math.h"
struct GuAttack {
    GuSegmentHost h;uint32_t shell,owner,attack,object,generation,manager;
    uint32_t busy,failed,closed,synced,tick,active,closing;
};
enum { HIT_MANAGER_POINTER=0x1857830 };
static int addr(uint32_t a,uint32_t n){return a>=4096 && !(a&3) && a<=UINT32_MAX-n;}
static int rd(GuAttack*s,uint32_t a,void*p,uint32_t n){
    if(!s->h.read(s->h.context,a,p,n)){s->failed=1;return 0;}return 1;
}
static int wr(GuAttack*s,uint32_t a,const void*p,uint32_t n){
    if(!s->h.write(s->h.context,a,p,n)){s->failed=1;return 0;}return 1;
}
static int call(GuAttack*s,uint32_t fn,const uint32_t*a,uint32_t n){
    uint32_t r;if(!s->h.call(s->h.context,s->h.base+fn,a,n,&r)){s->failed=1;return 0;}return 1;
}
static int linked(GuAttack*s){
    uint32_t p,manager;
    if(!rd(s,s->h.base+HIT_MANAGER_POINTER,&manager,4))return -1;
    /* GOT resolution is pinned by test, not a guessed shared symbol. */
    if(manager!=s->manager){s->failed=1;return -1;}
    if(!rd(s,s->manager+0x2020,&p,4))return -1;
    for(unsigned n=0;p&&n<256;n++){
        if(p==s->attack)return 1;
        if(!addr(p,0xb8)||!rd(s,p+0x2c,&p,4))return -1;
    }
    if(p){s->failed=1;return -1;}return 0;
}
LS_API GuAttack *ls_attack_open(const GuSegmentHost*h,uint32_t shell,uint32_t owner,
    uint32_t hts,uint32_t row,uint32_t object,uint32_t generation,uint32_t bound){
    if(!h||h->version!=1||!h->read||!h->write||!h->call||h->busy||
       h->base>UINT32_MAX-0x2130000||!addr(shell,0x15d0)||!addr(owner,0x1430)||
       !addr(hts,0x70)||!addr(row,56)||!object||!generation||bound!=1)return NULL;
    GuAttack*s=calloc(1,sizeof *s);if(!s)return NULL;
    s->h=*h;s->shell=shell;s->owner=owner;s->attack=shell+0x13a8;
    s->object=object;s->generation=generation;
    if(!rd(s,h->base+HIT_MANAGER_POINTER,&s->manager,4)||!addr(s->manager,0x2840)){free(s);return NULL;}
    /* A constructed shell already owns a constructed attack slot. No second
     * constructor over a live refcount. A fresh inactive empty slot is required. */
    uint32_t ref=0;uint8_t active=0;
    if(!rd(s,s->attack+0x84,&ref,4)||!rd(s,s->attack+5,&active,1)||ref||active||linked(s)!=0){free(s);return NULL;}
    uint32_t a[8]={s->attack,2,shell,row,hts,0,31,2};
    s->busy=1;
    if(!call(s,0x168e98,a,8)){s->busy=0;return s;} /* retain uncertain ownership */
    uint8_t kind=1,off=0;
    if(!wr(s,s->attack+0x6e,&kind,1)||!wr(s,s->attack+0x70,&owner,4)||
       !wr(s,s->attack+5,&off,1)){s->busy=0;return s;}
    s->busy=0;return s;
}
LS_API int ls_attack_sync(GuAttack*s,const LucentBattleAttack*q){
    if(!s||!q||s->busy||s->failed||s->closed||s->closing||q->object!=s->object||
       q->generation!=s->generation||q->area>1||q->active>1||
       (s->synced&&q->tick<=s->tick)||!isfinite(q->radius)||q->radius<0||
       !isfinite(q->power)||q->power<0||q->power>32767||
       !isfinite(q->amount)||q->amount<0||q->amount>32767||q->mask!=0xc0002)return 0;
    if(!isfinite(q->window_start)||!isfinite(q->window_end))return 0;
    for(unsigned i=0;i<3;i++)if(!isfinite(q->current[i])||!isfinite(q->previous[i]))return 0;
    if(linked(s)!=0)return 0;
    s->busy=1;uint8_t off=0,active=(uint8_t)q->active,area=(uint8_t)q->area,none=255;
    uint16_t power=(uint16_t)q->power,amount=(uint16_t)q->amount;
    float scale=q->radius/100.f;
    /* Copy actual source window state, no adapter-invented lifetime. Caller
     * must place this before the host attack update/scan and return contacts
     * before the next source update. Frame ordering is not yet installed. */
    int ok=wr(s,s->attack+5,&off,1)&&wr(s,s->shell+0x40,q->current,12)&&
       wr(s,s->shell+0x1000,q->previous,12)&&wr(s,s->shell+0x1054,&area,1)&&
       wr(s,s->attack+7,&area,1)&&wr(s,s->attack+0x14,&scale,4)&&
       wr(s,s->attack+0x38,&power,2)&&wr(s,s->attack+0x50,&amount,2)&&
       wr(s,s->attack+0x48,&q->mask,4)&&wr(s,s->attack+0x5c,&q->window_start,4)&&
       wr(s,s->attack+0x60,&q->window_end,4)&&wr(s,s->attack+6,&none,1)&&wr(s,s->attack+5,&active,1);
    if(ok){s->tick=q->tick;s->active=q->active;s->synced=1;}s->busy=0;return ok;
}
LS_API int ls_attack_register(GuAttack*s){
    if(!s||s->busy||s->failed||s->closed||s->closing||!s->synced)return 0;
    int present=linked(s);if(present<0)return 0;if(present||!s->active)return 1;
    s->busy=1;uint32_t a=s->attack;int ok=call(s,0x1696e4,&a,1);s->busy=0;return ok;
}
LS_API int ls_attack_prepare(GuAttack*s){
    if(!s||s->busy||s->failed||s->closed||s->closing||!s->synced||!s->active||linked(s)!=0)return 0;
    uint32_t used,after,hts,table,group,count,entries,shape,index;uint16_t kind;
    float delay;
    if(!rd(s,s->manager+0x2830,&used,4)||used>=64||!rd(s,s->attack+0x5c,&delay,4)||delay>0||
       !rd(s,s->attack+0x84,&hts,4)||!addr(hts,0x70)||!rd(s,hts+0x68,&table,4)||!addr(table,4)||
       !rd(s,s->attack+0x88,&index,4)||index!=0||!rd(s,table,&group,4)||!addr(group,12)||
       !rd(s,group+4,&count,4)||count!=1||!rd(s,group+8,&entries,4)||!addr(entries,4)||
       !rd(s,entries,&shape,4)||!addr(shape,48)||!rd(s,shape,&kind,2)||kind!=1001)return 0;
    s->busy=1;uint32_t result=0;
    int ok=s->h.call(s->h.context,s->h.base+0x1696fc,&s->attack,1,&result);
    if(!ok){s->failed=1;s->busy=0;return 0;}
    ok=result==1&&rd(s,s->manager+0x2830,&after,4)&&after==used+1;
    if(!ok)s->failed=1;s->busy=0;return ok;
}
LS_API int ls_attack_disarm(GuAttack*s){
    if(!s||s->busy||s->failed||s->closed||s->closing)return 0;
    uint8_t off=0;if(!wr(s,s->attack+5,&off,1))return 0;s->active=0;return 1;
}
LS_API int ls_attack_contact(GuAttack*s,uint32_t*out){
    uint8_t value;
    if(!s||!out||s->busy||s->failed||s->closed||!s->synced||!rd(s,s->attack+6,&value,1))return 0;
    *out=value;return 1;
}
static int finish_close(GuAttack*s,int parent_destroys){
    if(!s||s->closed)return 1;if(s->busy||s->failed)return -1;
    s->closing=1;uint8_t off=0;if(!wr(s,s->attack+5,&off,1))return -1;
    int present=linked(s);if(present!=0)return present<0?-1:0;
    if(parent_destroys){s->closed=1;return 1;}
    s->busy=1;uint32_t a=s->attack;int ok=call(s,0x1688c8,&a,1);s->busy=0;
    if(ok)s->closed=1;return ok?1:-1;
}
LS_API int ls_attack_close(GuAttack*s){return finish_close(s,0);}
LS_API int ls_attack_release_to_shell(GuAttack*s){return finish_close(s,1);}
LS_API int ls_attack_destroy(GuAttack*s){if(!s)return 1;if(!s->closed||s->busy)return 0;free(s);return 1;}
LS_API int ls_attack_faulted(const GuAttack*s){return !s||s->failed;}
