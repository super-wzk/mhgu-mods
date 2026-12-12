/* LB-025: source rotations are 32-bit sums. Original 0205D6C8 /
 * 0205D7B4 / 0205D8A0 mask each component to 16 bits before rotation.
 * Keep raw event data; normalize only the host presentation angle.
 */
/* Native GU API adapter; EFL/PEL preparation and hook installation are separate
 * gates. This DLL is diagnostic, not a loadable engine module. */
#include "legacy_stdlib.h"
#include "legacy_string.h"
#include "legacy_math.h"
#include "legacy_host_effect_bridge.h"
#define API __declspec(dllexport)
typedef struct FxSlot {
    uint32_t token,generation,source,pointer,flags;
    LucentPresentation latest;
} FxSlot;
struct FxBridge {FxHost h;FxSlot slots[48];uint32_t busy,failed,created,moved,stopped,retired,last_token;};
static int rd(FxBridge*b,uint32_t a,void*p,uint32_t n){return b->h.read(b->h.context,a,p,n);}
static int wr(FxBridge*b,uint32_t a,const void*p,uint32_t n){return b->h.write(b->h.context,a,p,n);}
static int w32(FxBridge*b,uint32_t a,uint32_t x){return wr(b,a,&x,4);}
static int call(FxBridge*b,uint32_t pc,const uint32_t*a,uint32_t n,uint32_t*r){
    return b->h.call(b->h.context,b->h.base+pc,a,n,r);
}
static int call1(FxBridge*b,uint32_t pc,uint32_t x){uint32_t r;return call(b,pc,&x,1,&r);}
static int stop(FxBridge*b,FxSlot*s){
    if(!s->token)return 1;
    if(s->pointer){uint32_t a[2]={s->pointer,1},r;if(!call(b,0x32a400,a,2,&r))return 0;}
    memset(s,0,sizeof *s);b->stopped++;return 1;
}
API FxBridge *fx_open(const FxHost*h){
    if(!h||h->version!=2||!h->read||!h->write||!h->call||(h->guard_installed&3u)!=3u||
       h->scratch<4096||(h->scratch&15)||h->scratch>0xfffffdff||!h->owner||!h->pel||
       h->base>0xfe000000)return NULL;
    FxBridge*b=calloc(1,sizeof *b);if(b)b->h=*h;return b;
}
API void fx_retiring(FxBridge*b,uint32_t p){
    if(!b||!p)return;
    for(unsigned i=0;i<48;i++)if(b->slots[i].pointer==p){b->slots[i].pointer=0;b->retired++;}
}
static int pose(FxBridge*b,FxSlot*s,const LucentPresentation*q){
    uint32_t r,a[3]={s->pointer,b->h.scratch+0x100,0};
    float v[4]={q->position[0],q->position[1],q->position[2],0};
    if(!wr(b,a[1],v,sizeof v)||!call(b,0x32a45c,a,3,&r))return 0;
    for(int i=0;i<3;i++)v[i]=(float)(q->angles[i]&65535u)*(360.f/65536.f);
    return s->pointer&&wr(b,a[1],v,sizeof v)&&call(b,0x32a4c4,a,3,&r);
}
/* Invoke AFTER original child initialization 43D68 returns, using child+374
 * to identify its parent, before the first child effect update. Native setters
 * alone discard updates while
 * resources are pending. 4267C is too early: child initialization still applies
 * PEL rotation. Do not force loading, initialize twice, or restart. */
API int fx_ready(FxBridge*b,uint32_t p){
    if(!b||!p)return 0;
    FxSlot*s=NULL;
    for(unsigned i=0;i<48;i++)if(b->slots[i].pointer==p){s=&b->slots[i];break;}
    if(!s)return 1; /* foreign, already stopped, or retired */
    if(b->busy||b->failed)return 0;
    uint32_t state=0,children[2]={0};
    if(!rd(b,p+0x30,&state,4)||!rd(b,p+0x150,children,sizeof children)){
        b->failed=1;return 0;
    }
    if((state&255)!=1||(!children[0]&&!children[1]))return 1;
    b->busy=1;int ok=pose(b,s,&s->latest);b->busy=0;
    if(!ok)b->failed=1;
    return ok;
}
static int create(FxBridge*b,FxSlot*s,const LucentPresentation*q,uint32_t*accepted){
    uint32_t req=b->h.scratch,fields=0,flags=0,p=0;
    if(!call1(b,0x40b10,req))return 0;
    int ok=rd(b,req+0x14,&fields,4)&&rd(b,req+0x1c,&flags,4);
    float pos[4]={q->position[0],q->position[1],q->position[2],0},rot[4]={0};
    for(int i=0;i<3;i++)rot[i]=(float)(q->angles[i]&65535u)*(360.f/65536.f);
    /* World PEL record, no monster attachment or inherited monster scale.
     * Native ctor supplies area FE, 53B500 resolves it from owner+1054. */
    ok=ok&&w32(b,req+0x14,fields|2)&&w32(b,req+0x1c,flags|1)&&
        wr(b,req+0x30,rot,sizeof rot)&&wr(b,req+0xc0,pos,sizeof pos);
    if(ok){uint32_t a[6]={b->h.owner,b->h.pel,2,q->effect_id,req,b->h.tied};
        ok=call(b,0x53b500,a,6,&p);}
    /* Even a rejected post must destruct the native request. */
    int cleaned=call1(b,0x40b50,req);
    if(p){
        s->token=q->token;s->source=q->source_object;s->generation=q->generation;
        s->pointer=p;s->flags=q->source_effect_flags;b->created++;
        s->latest=*q;
        uint32_t vt=0;
        if(!rd(b,p,&vt,4)||vt!=b->h.base+0x1731578)ok=0;
    }
    if(!ok||!cleaned)return 0;
    *accepted=p!=0;return 1;
}
API int fx_event(void*ctx,const LucentPresentation*q,uint32_t*accepted){
    FxBridge*b=ctx;if(!b||!q||!accepted)return 0;*accepted=0;
    if(b->busy){b->failed=1;return 0;}
    if(b->failed&&q->operation!=3)return 0;
    if(q->version!=1||q->effect_id!=20||!q->token||!q->generation||q->operation<1||q->operation>3||
       (q->source_effect_flags&~4u)){b->failed=1;return 0;}
    for(int i=0;i<3;i++)if(!isfinite(q->position[i])){b->failed=1;return 0;}
    FxSlot*s=NULL,*empty=NULL;
    for(unsigned i=0;i<48;i++){
        if(b->slots[i].token==q->token)s=&b->slots[i];
        if(!b->slots[i].token&&!empty)empty=&b->slots[i];
    }
    b->busy=1;int ok=0;
    if(q->operation==1){
        if(!s&&empty&&q->token>b->last_token){
            b->last_token=q->token;ok=create(b,empty,q,accepted);
        }
    }else if(s&&s->source==q->source_object&&s->generation==q->generation){
        if(q->operation==3){ok=stop(b,s);*accepted=ok;}
        else if(s->pointer){s->flags=q->source_effect_flags;s->latest=*q;
            ok=pose(b,s,q);if(ok)b->moved++;*accepted=ok;}
        else {
            /* GU PEL duration can end before the original 3U shell. Renew
             * only its visual after destructor invalidation, at the current
             * source pose. Flight, token, generation and hit ID continue.
             * A stopped token has no slot and cannot be renewed. */
            ok=create(b,s,q,accepted);
        }
    }
    b->busy=0;if(!ok)b->failed=1;return ok&&(!b->failed||q->operation==3);
}
API int fx_counts(FxBridge*b,uint32_t out[6]){
    if(!b||!out)return 0;uint32_t live=0;
    for(unsigned i=0;i<48;i++)live+=b->slots[i].token!=0;
    uint32_t a[6]={b->created,b->moved,b->stopped,b->retired,live,b->failed};
    memcpy(out,a,sizeof a);return 1;
}
API int fx_close(FxBridge*b){
    if(!b)return 1;if(b->busy){b->failed=1;return 0;}
    int ok=1;b->busy=1;
    for(unsigned i=0;i<48;i++)if(!stop(b,&b->slots[i]))ok=0;
    b->busy=0;
    /* Keep ownership when a native call failed: caller can report/retry cleanup. */
    if(ok)free(b);return ok;
}
