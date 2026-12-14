#include "legacy_resource_bridge.h"
#include "legacy_stdlib.h"
#include "legacy_string.h"

/* GU 1.4 main RVAs, pinned by verify_resources.py; no inline hooks. */
enum { TEX,MRL,MOD,EFL,PEL,NRES };
static const uint32_t dti[NRES]={0x21255d0,0x21250f8,0x21251c8,0x21257b8,0x1889fdc};
static const uint32_t vt[NRES]={0x17936dc,0x1792da4,0x1792f34,0x1793aa4,0x175261c};
static const char *paths[NRES]={
 "effect\\mod\\em\\em061\\em061_000_BM",
 "effect\\mod\\em\\em061\\em061_003",
 "effect\\mod\\em\\em061\\em061_003",
 "effect\\efl\\em\\em061\\em061_014",
 "effect\\pel\\lucent\\lb024_flight"};
struct LrResources {
    LrHost h;
    uint32_t state,error,busy,uncertain,manager,effects,materials,res[NRES],handle,index;
    uint32_t acquired,ready_mask,polls,gets,releases,registered;
    uint32_t detail[4];
};
static void detail(LrResources*s,uint32_t id,uint32_t addr,uint32_t expected,uint32_t actual){
    s->detail[0]=id;s->detail[1]=addr;s->detail[2]=expected;s->detail[3]=actual;
}
static int fail(LrResources*s,uint32_t error){s->error=error;s->state=LR_ERROR;return -1;}
static int rd(LrResources*s,uint32_t a,void*p,uint32_t n){
    if(!a || a>UINT32_MAX-n || !s->h.read(s->h.context,a,p,n)){detail(s,1,a,n,0);fail(s,LR_IO);return 0;}return 1;
}
static int word(LrResources*s,uint32_t a,uint32_t*p){return rd(s,a,p,4);}
static int invoke(LrResources*s,uint32_t fn,const uint32_t*a,uint32_t n,uint32_t*r){
    if(!s->h.call(s->h.context,fn,a,n,r)){
        s->uncertain=1;fail(s,LR_UNCERTAIN_CALL);return 0;
    }
    /* A callback attempting reentry invalidates the outer operation too. */
    if(s->state==LR_ERROR){s->uncertain=1;return 0;}return 1;
}
static int manager_stable(LrResources*s){
    uint32_t r,e,m;
    if(!word(s,s->h.base+0x2126a64,&r)||!word(s,s->h.base+0x188a0d4,&e)||
       !word(s,s->h.base+0x2126554,&m))return 0;
    if(r!=s->manager || e!=s->effects || m!=s->materials){fail(s,LR_CHANGED_MANAGER);return 0;}return 1;
}
static int deps(LrResources*s){
    uint32_t p,q,n,entry,mats,material,cache;uint16_t id;
#define READ(a,v) do{if(!word(s,(a),&(v)))return -1;}while(0)
#define MATCH(k,a,v,w) do{if((v)!=(w)){detail(s,(k),(a),(w),(v));return fail(s,LR_DEPENDENCY);}}while(0)
#define NONZERO(k,a,v) do{if(!(v)){detail(s,(k),(a),UINT32_MAX,0);return fail(s,LR_DEPENDENCY);}}while(0)
#define WAIT(k,a,v) do{if(!(v)){detail(s,(k),(a),UINT32_MAX,0);return 0;}}while(0)
    READ(s->res[TEX]+0xd0,p);WAIT(10,s->res[TEX]+0xd0,p);
    READ(s->res[TEX]+0xdc,q);WAIT(11,s->res[TEX]+0xdc,q);
    READ(s->res[TEX]+0xe0,n);WAIT(12,s->res[TEX]+0xe0,n);
    READ(s->res[MRL]+0x64,p);NONZERO(20,s->res[MRL]+0x64,p);
    READ(p+8,n);MATCH(21,p+8,n,1);READ(p+0xc,n);MATCH(22,p+0xc,n,1);
    READ(p+0x14,q);NONZERO(23,p+0x14,q);READ(q+4,n);MATCH(24,q+4,n,s->res[TEX]);
    READ(s->res[MRL]+0x68,cache);NONZERO(25,s->res[MRL]+0x68,cache);
    READ(cache,material);WAIT(26,cache,material);
    READ(s->res[MOD]+0x210,p);MATCH(30,s->res[MOD]+0x210,p,s->res[MRL]);
    READ(s->res[MOD]+0x84,n);MATCH(31,s->res[MOD]+0x84,n,1);
    READ(s->res[MOD]+0x214,mats);NONZERO(32,s->res[MOD]+0x214,mats);
    READ(mats,p);MATCH(33,mats,p,material);
    uint32_t fn,args[2]={s->materials,material},ready;
    READ(s->materials,p);NONZERO(34,s->materials,p);READ(p+0x6c,fn);NONZERO(35,p+0x6c,fn);
    if(!invoke(s,fn,args,2,&ready))return -1;
    WAIT(36,material,ready);
    READ(s->res[MOD]+0xa4,p);WAIT(37,s->res[MOD]+0xa4,p);
    READ(s->res[MOD]+0xa0,q);WAIT(38,s->res[MOD]+0xa0,q);
    READ(s->res[EFL]+0x70,entry);NONZERO(40,s->res[EFL]+0x70,entry);
    READ(entry,p);MATCH(41,entry,p&0x10,0);READ(entry+0x18,q);MATCH(42,entry+0x18,q,s->res[MOD]);
    if(!rd(s,s->res[EFL]+0x74,&id,2))return -1;MATCH(43,s->res[EFL]+0x74,id,1);
    READ(s->res[PEL]+0x68,n);MATCH(50,s->res[PEL]+0x68,n,0);
    READ(s->res[PEL]+0x7c,n);MATCH(51,s->res[PEL]+0x7c,n,1);
    READ(s->res[PEL]+0x90,n);MATCH(52,s->res[PEL]+0x90,n,0);
    READ(s->res[PEL]+0x88,p);NONZERO(53,s->res[PEL]+0x88,p);
    READ(p,entry);NONZERO(54,p,entry);
    if(!rd(s,entry+0x50,&id,2))return -1;MATCH(55,entry+0x50,id,20);
    READ(entry+0x14,p);NONZERO(56,entry+0x14,p);
    char name[64]={0};uint32_t len=(uint32_t)strlen(paths[EFL])+1;
    if(!rd(s,p+8,name,len))return -1;
    for(uint32_t i=0;i<len;i++)MATCH(57,p+8+i,(uint8_t)name[i],(uint8_t)paths[EFL][i]);
    READ(entry+0xc,p);if(p)MATCH(58,entry+0xc,p,s->res[EFL]);
#undef READ
#undef MATCH
#undef NONZERO
#undef WAIT
    return 1;
}
static int registration_valid(LrResources*s){
    uint32_t cap,tab,handles,refs,p,idx,n;
    /* A deferred close must validate the current registry before reading
     * the previous handle. No dereference of a retired handle array. */
    if(!word(s,s->effects+0x5c,&cap)||
       !word(s,s->effects+0x60,&tab)||!word(s,s->effects+0x64,&handles)||
       !word(s,s->effects+0x68,&refs)||!tab||!handles||!refs||
       s->handle<handles || (s->handle-handles)%8 ||
       (idx=(s->handle-handles)/8)>=cap || (s->registered && idx!=s->index) ||
       idx>(UINT32_MAX-handles)/8||idx>(UINT32_MAX-tab)/4||idx>(UINT32_MAX-refs)/4||
       s->handle!=handles+idx*8||!word(s,s->handle+4,&p)||p!=idx||
       !word(s,tab+idx*4,&p)||p!=s->res[PEL]||!word(s,refs+idx*4,&n)||!n)
        return fail(s,LR_REGISTRY);
    s->index=idx;return 1;
}
LR_API LrResources *lr_open(const LrHost*h){
    if(!h||h->version!=1||!h->read||!h->write||!h->call||!h->scratch||
       h->scratch>UINT32_MAX-0x100||h->base>UINT32_MAX-0x2130000)return NULL;
    LrResources*s=calloc(1,sizeof(*s));if(s){s->h=*h;s->index=UINT32_MAX;}return s;
}
LR_API int lr_poll(LrResources*s){
    if(!s)return -1;
    if(s->busy)return fail(s,LR_REENTRY);
    if(s->state==LR_ERROR||s->state==LR_CLOSED)return -1;
    s->busy=1;s->polls++;int result=-1;uint32_t a[4],r,fn,v;uint8_t flags;
    if(!s->manager){
        if(!word(s,s->h.base+0x2126a64,&s->manager)||!word(s,s->h.base+0x188a0d4,&s->effects)||
           !word(s,s->h.base+0x2126554,&s->materials))goto done;
        if(!s->manager||!s->effects||!s->materials){s->manager=s->effects=s->materials=0;result=0;goto done;}
    }
    if(!manager_stable(s))goto done;
    if(!word(s,s->manager,&v)||!v||!word(s,v+0x30,&fn)||!fn){fail(s,LR_IO);goto done;}
    for(uint32_t i=0;i<NRES;i++){
        if(s->acquired&(1u<<i))continue;
        uint32_t len=(uint32_t)strlen(paths[i])+1;
        if(!s->h.write(s->h.context,s->h.scratch,paths[i],len)){fail(s,LR_IO);goto done;}
        a[0]=s->manager;a[1]=s->h.base+dti[i];a[2]=s->h.scratch;a[3]=1;
        if(!invoke(s,fn,a,4,&r))goto done;
        s->gets++;
        if(!r){detail(s,200+i,0,UINT32_MAX,0);fail(s,LR_DEPENDENCY);goto done;}
        s->res[i]=r;s->acquired|=1u<<i;
    }
    s->state=LR_PENDING;s->ready_mask=0;
    for(uint32_t i=0;i<NRES;i++){
        if(!word(s,s->res[i],&v))goto done;
        if(v!=s->h.base+vt[i]){detail(s,300+i,s->res[i],s->h.base+vt[i],v);fail(s,LR_TYPE);goto done;}
        if(!rd(s,s->res[i]+0x50,&flags,1))goto done;
        if(flags&0x50){detail(s,400+i,s->res[i]+0x50,0,flags&0x50);fail(s,LR_DEPENDENCY);goto done;}
        if(flags&1)s->ready_mask|=1u<<i;
        else detail(s,500+i,s->res[i]+0x50,1,flags&1);
    }
    if(s->ready_mask!=31){result=0;goto done;}
    result=deps(s);if(result!=1)goto done;
    if(!s->handle){
        a[0]=s->effects;a[1]=s->res[PEL];
        if(!invoke(s,s->h.base+0x3268d8,a,2,&r)){result=-1;goto done;}
        s->handle=r; /* retain evidence even on a malformed return */
        if(!r||registration_valid(s)!=1){fail(s,LR_REGISTRY);result=-1;goto done;}
        s->registered=1;
    }else if(registration_valid(s)!=1){result=-1;goto done;}
    s->state=LR_READY;memset(s->detail,0,sizeof s->detail);result=1;
done:
    s->busy=0;return result;
}
LR_API int lr_close(LrResources*s,uint32_t outstanding){
    if(!s)return 1;
    if(s->busy){fail(s,LR_REENTRY);return 0;}
    if(s->state==LR_CLOSED)return 1;
    if(outstanding||s->uncertain)return 0;
    s->busy=1;uint32_t a[2],r;
    if(s->manager&&!manager_stable(s))goto failed;
    /* Errors detected before native calls are safely closable. */
    if(s->handle && !s->registered){
        /* Fallback index -1 carries no reference. Any other unknown handle is quarantined. */
        if(!word(s,s->handle+4,&r)||r!=UINT32_MAX)goto failed;
        s->handle=0;
    }
    if(s->registered){
        if(registration_valid(s)!=1)goto failed;
        s->state=LR_PENDING;a[0]=s->effects;a[1]=s->handle;
        if(!invoke(s,s->h.base+0x326c78,a,2,&r))goto failed;
        s->registered=0;s->handle=0;
    }
    s->state=LR_PENDING;
    for(int i=NRES-1;i>=0;i--)if(s->acquired&(1u<<i)){
        a[0]=s->res[i];if(!invoke(s,s->h.base+0x887660,a,1,&r))goto failed;
        s->acquired&=~(1u<<i);s->res[i]=0;s->releases++;
    }
    s->state=LR_CLOSED;s->busy=0;return 1;
failed:s->busy=0;return 0;
}
LR_API int lr_snapshot(LrResources*s,uint32_t out[16]){
    if(!s||!out)return 0;
    uint32_t v[16]={s->state,s->error,s->acquired,s->ready_mask,s->handle,s->index,
        s->res[0],s->res[1],s->res[2],s->res[3],s->res[4],s->polls,s->gets,
        s->releases,s->registered,s->uncertain};
    memcpy(out,v,sizeof(v));return 1;
}
LR_API int lr_dispose(LrResources*s){
    if(!s)return 1;if(s->busy||s->state!=LR_CLOSED)return 0;free(s);return 1;
}

LR_API int lr_diagnostic(LrResources*s,uint32_t out[4]){if(!s||!out)return 0;memcpy(out,s->detail,sizeof s->detail);return 1;}
