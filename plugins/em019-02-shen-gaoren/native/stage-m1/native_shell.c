#include "native_shell.h"
#define W(p,o) (*(ShnU32 *)((unsigned char *)(p)+(o)))
#define P(p,o) (*(void **)((unsigned char *)(p)+(o)))
#define FN(c,r,t) ((t)((c)->base+(r)))
#define OFF(t,m) __builtin_offsetof(t,m)
#define MAGIC 0x53484e31u
typedef void (*Void1)(void *);
typedef void *(*Ptr1)(void *);
typedef struct { ShnU32 w[8]; } Dti;
typedef struct {
    ShenNativeContext *ctx;
    ShnU32 terminal, stage, destroyed;
} Meta;
struct ShenNativeContext {
    ShnU32 magic, base, id, seed_bytes, state_bytes, hooks_ready, busy;
    ShenNativeOps ops;
    void *user, *family;
    Dti param_dti, shell_dti;
    ShnU32 param_dvt[3], shell_dvt[3];
    ShnU32 param_vt[8], shell_vt[85], attack_vt[10]; /* includes -8/-4 headers */
    ShenNativeHook hooks[3];
    ShenNativeStats stats;
};
typedef char ArmPointersRequired[(sizeof(void *)==4)?1:-1];
static void zero(void *p, ShnU32 n) {
    volatile unsigned char *d=p; while(n--) *d++=0;
}
static void copy(void *p,const void *q,ShnU32 n) {
    unsigned char *d=p; const unsigned char *s=q; while(n--) *d++=*s++;
}
static Meta *meta(void *s) {return (Meta *)((unsigned char *)s+0x15d0);}
void *shen_native_state(void *s) {return (unsigned char *)s+0x15e0;}
static ShenNativeContext *param_context(void *p) {return P(p,0x40);}
static int owns(ShenNativeContext *c,void *p) {
    /* Do not inspect an unknown param beyond its original 0x40-byte prefix. */
    return p && P(p,0)==c->param_vt+2 && param_context(p)==c;
}
static void *allocate(ShenNativeContext *c,Dti *d,ShnU32 size) {
    void *a=FN(c,0x7aa47c,Ptr1)(d);
    typedef void *(*Alloc)(void *,ShnU32,ShnU32,ShnU32);
    return a?((Alloc)W(P(a,0),0x20))(a,size,16,d->w[7]):0;
}
static void deallocate(ShenNativeContext *c,Dti *d,void *p) {
    void *a=FN(c,0x7aa47c,Ptr1)(d);
    ((void (*)(void *,void *))W(P(a,0),0x34))(a,p);
}
static void release(ShenNativeContext *c,void *p) {if(p) FN(c,0x887660,Void1)(p);}
static void param_destroy(void *p) {(void)p;} /* original prefix owns no subobjects */
static void param_delete(void *p) {
    ShenNativeContext *c=param_context(p);
    param_destroy(p); c->stats.params_live--; c->stats.params_deleted++;
    deallocate(c,&c->param_dti,p);
}
static void *param_dti(void *p) {return &param_context(p)->param_dti;}
static void *param_new(void *d) {
    ShenNativeContext *c=(void *)((unsigned char *)d-OFF(ShenNativeContext,param_dti));
    void *p=allocate(c,&c->param_dti,0x50+c->seed_bytes);
    if(!p) return 0;
    zero(p,0x50+c->seed_bytes); P(p,0)=c->param_vt+2;
    W(p,4)=c->id; *(unsigned short *)((unsigned char *)p+0x3c)=0xffff;
    P(p,0x40)=c; c->stats.params_live++; return p;
}
static void *shell_dti(void *s) {return &meta(s)->ctx->shell_dti;}
static void shell_destroy(void *s) {
    Meta *m=meta(s); ShenNativeContext *c=m->ctx;
    if(m->destroyed) return;
    m->destroyed=1; m->terminal=1;
    if(c->ops.destroy) c->ops.destroy(c->user,s,shen_native_state(s),m->stage);
    /* Original destructor deletes held param and releases bound rShell/HTS. */
    FN(c,0x43b488,Void1)(s);
}
static void shell_delete(void *s) {
    ShenNativeContext *c=meta(s)->ctx;
    shell_destroy(s); c->stats.shells_live--; c->stats.shells_deleted++;
    deallocate(c,&c->shell_dti,s);
}
void shen_native_kill(void *s) {
    Meta *m=meta(s); ShenNativeContext *c=m->ctx;
    if(m->terminal || m->destroyed) return;
    m->terminal=1;
    if(c->ops.kill) c->ops.kill(c->user,s,shen_native_state(s));
    FN(c,0x4a247c,Void1)(s);
}
static void shell_move(void *s) {
    Meta *m=meta(s); ShenNativeContext *c=m->ctx; ShnU32 status;
    FN(c,0x4a2304,Void1)(s);
    status=W(s,0xc)&7;
    if(!m->terminal && !m->destroyed && (status==1 || status==2) && c->ops.move)
        c->ops.move(c->user,s,shen_native_state(s));
    /* Never tick attack records here. The collision manager owns +18 dispatch. */
}
static void attack_tick(void *a) {
    void *s=(unsigned char *)a-0x13a8;
    Meta *m=meta(s); ShenNativeContext *c=m->ctx;
    if(c->ops.attack_tick)
        c->ops.attack_tick(c->user,a,s,shen_native_state(s),m->terminal);
    else FN(c,0x16919c,Void1)(a);
}
static void shell_prepare_collision(void *s) {
    Meta *m=meta(s); ShenNativeContext *c=m->ctx;
    ShnU32 status=W(s,0xc)&7;
    if(!m->terminal && !m->destroyed && (status==1 || status==2) && c->ops.prepare_collision)
        c->ops.prepare_collision(c->user,s,shen_native_state(s));
    FN(c,0x4a2360,Void1)(s);
}
static int shell_setup(void *s,void *p) {
    Meta *m=meta(s); ShenNativeContext *c=m->ctx;
    typedef int (*Setup)(void *,void *);
    m->stage=1;
    /* Always enter original setup: +136C takes param even on owner rejection. */
    int ok=FN(c,0x43b4bc,Setup)(s,p);
    if(ok==1 && !m->terminal && owns(c,p)) {
        m->stage=2;
        if(c->ops.setup)
            ok=c->ops.setup(c->user,s,shen_native_state(s),
                            (unsigned char *)p+0x50,c->seed_bytes);
        if(ok==1 && !m->terminal) {m->stage=3;return 1;}
    }
    c->stats.setup_failed++;
    /* Original 48C654 returns NULL without deleting this unregistered object. */
    shell_delete(s); return 0;
}
static void *shell_new(void *d) {
    ShenNativeContext *c=(void *)((unsigned char *)d-OFF(ShenNativeContext,shell_dti));
    void *s=allocate(c,&c->shell_dti,0x15e0+c->state_bytes);
    if(!s) return 0;
    zero(s,0x15e0+c->state_bytes);
    FN(c,0x43b3f8,Ptr1)(s);
    meta(s)->ctx=c; P(s,0)=c->shell_vt+2;
    P(s,0x13a8)=c->attack_vt+2;
    c->stats.shells_live++; return s;
}
ShnU32 shen_native_context_size(void) {return sizeof(ShenNativeContext);}
void shen_native_bootstrap(ShenNativeContext *c,ShnU32 base) {
    if(!c->magic)c->base=base;
}
static ShnU32 cmp_flags(ShnU32 cpsr,ShnU32 a,ShnU32 b) {
    ShnU32 r=a-b, v=((a^b)&(a^r))>>31;
    return (cpsr&0x0fffffff)|(r&0x80000000)|((r==0)?0x40000000:0)|
           ((a>=b)?0x20000000:0)|(v<<28);
}
ShnU32 shen_native_hook_gate(ShenNativeContext *c,ShenNativeHookFrame *f) {
    void *p=(void *)f->r[6]; ShnU32 id=W(p,4);
    f->r[0]=id; f->cpsr=cmp_flags(f->cpsr,id,412);
    return c->base+(((owns(c,p) && id==c->id) || (int)id<412)?0x48c558:0x48c53c);
}
ShnU32 shen_native_hook_select(ShenNativeContext *c,ShenNativeHookFrame *f) {
    void *p=(void *)f->r[6];
    if(!owns(c,p)) {f->r[2]=W((void *)f->r[0],0x1c);return c->base+0x48c5c0;}
    if(W(p,4)!=c->id || !f->r[0] || W((void *)f->r[0],0x1c)!=c->param_dti.w[7] || !c->family)
        return c->base+0x48c698;
    f->r[7]=(ShnU32)c->family;f->r[8]=(ShnU32)&c->shell_dti;
    return c->base+0x48c600;
}
ShnU32 shen_native_hook_alloc_fail(ShenNativeContext *c,ShenNativeHookFrame *f) {
    void *p=(void *)f->r[6];
    if(owns(c,p)) param_delete(p); /* native temporary resource release already ran */
    return c->base+0x48c6a8;
}
ShnU32 shen_native_hook_target_result(ShenNativeContext *c,ShenNativeHookFrame *f) {
    void *attack=(void *)f->r[8];
    /* Check the attack's private vtable BEFORE deriving/reading shell storage.
     * Other GU attacks can have a different owner layout or be stack objects. */
    if(c->magic==MAGIC && attack && P(attack,0)==c->attack_vt+2) {
        void *shell=(unsigned char *)attack-0x13a8;
        Meta *m=meta(shell);
        if(m->ctx==c && !m->destroyed && c->ops.target_result)
            c->ops.target_result(c->user,shell,shen_native_state(shell),
                *((unsigned char *)attack+6),f->r[0],(void *)f->r[9]);
    }
    /* Replay displaced LDR R1,[SP,#44]; preserve all other native registers. */
    f->r[1]=W((void *)f->r[13],0x44);
    return c->base+0x17973c;
}
int shen_native_init(ShenNativeContext *c,const ShenNativeConfig *cfg) {
    typedef void *(*DtiCtor)(void *,const char *,void *,ShnU32,ShnU32,ShnU32,ShnU32);
    typedef ShnU32 (*Crc)(const char *,ShnU32);
    ShnU32 state, pid, sid;
    if(!c || !cfg || ((ShnU32)c&15) || c->magic || cfg->private_id<412 ||
       cfg->private_id>0x7fffffff || cfg->seed_bytes>4096 ||
       !cfg->param_name || !cfg->shell_name) return 0;
    state=cfg->state_bytes?cfg->state_bytes:SHEN_NATIVE_STATE_MIN;
    if(state<SHEN_NATIVE_STATE_MIN || state>65536 || (state&15) ||
       !W((void *)(cfg->main_base+0x188cb88),0) ||
       !W((void *)(cfg->main_base+0x188ee88),0)) return 0;
    zero(c,sizeof(*c));c->base=cfg->main_base;c->id=cfg->private_id;
    c->seed_bytes=cfg->seed_bytes;c->state_bytes=state;c->user=cfg->user;
    if(cfg->ops) c->ops=*cfg->ops;
    pid=FN(c,0x7cbdb4,Crc)(cfg->param_name,~0u)&0x7fffffff;
    sid=FN(c,0x7cbdb4,Crc)(cfg->shell_name,~0u)&0x7fffffff;
    if(!pid || !sid || pid==sid) return 0;
    copy(c->param_vt,(void *)(c->base+0x1755698),sizeof(c->param_vt));
    copy(c->shell_vt,(void *)(c->base+0x175b260),sizeof(c->shell_vt));
    copy(c->attack_vt,(void *)(c->base+0x173eb24),sizeof(c->attack_vt));
    copy(c->param_dvt,P((void *)(c->base+0x188cb88),0),sizeof(c->param_dvt));
    copy(c->shell_dvt,P((void *)(c->base+0x188ee88),0),sizeof(c->shell_dvt));
    FN(c,0x7aedcc,DtiCtor)(&c->param_dti,cfg->param_name,(void *)(c->base+0x188cb88),
                          0x50+c->seed_bytes,pid,0,0);
    FN(c,0x7aedcc,DtiCtor)(&c->shell_dti,cfg->shell_name,(void *)(c->base+0x188ee88),
                          0x15e0+state,sid,0,0);
    c->param_dvt[2]=(ShnU32)param_new;c->shell_dvt[2]=(ShnU32)shell_new;
    c->param_dti.w[0]=(ShnU32)c->param_dvt;c->shell_dti.w[0]=(ShnU32)c->shell_dvt;
    c->param_vt[2]=(ShnU32)param_destroy;c->param_vt[3]=(ShnU32)param_delete;
    c->param_vt[7]=(ShnU32)param_dti;
    c->shell_vt[2]=(ShnU32)shell_destroy;c->shell_vt[3]=(ShnU32)shell_delete;
    c->shell_vt[7]=(ShnU32)shell_dti;c->shell_vt[11]=(ShnU32)shell_move;
    c->shell_vt[13]=(ShnU32)shell_prepare_collision;
    c->shell_vt[18]=(ShnU32)shen_native_kill;c->shell_vt[81]=(ShnU32)shell_setup;
    c->attack_vt[8]=(ShnU32)attack_tick;
    c->hooks[0]=(ShenNativeHook){0x48c530,12,{0xe5960004,0xe3500f67,0xba000006},shen_native_hook_gate};
    c->hooks[1]=(ShenNativeHook){0x48c5bc,4,{0xe590201c,0,0},shen_native_hook_select};
    c->hooks[2]=(ShenNativeHook){0x48c6b8,4,{0xeafffffa,0,0},shen_native_hook_alloc_fail};
    c->magic=MAGIC;return 1;
}
const ShenNativeHook *shen_native_hooks(ShenNativeContext *c) {return c->hooks;}
void shen_native_hooks_ready(ShenNativeContext *c,ShnU32 mask) {c->hooks_ready=mask&7;}
int shen_native_family_adopt(ShenNativeContext *c,void *res) {
    void *old;
    if(!c || c->magic!=MAGIC || c->busy) return 0;
    old=c->family;c->family=res;release(c,old);return 1;
}
int shen_native_family_find(ShenNativeContext *c,ShnU32 hash) {
    typedef void *(*Find)(void *,ShnU32,ShnU32,ShnU32);
    void *mgr,*res;Find find;
    if(!c || c->magic!=MAGIC || c->busy) return 0;
    mgr=P((void *)(c->base+0x2126a64),0);if(!mgr) return 0;
    find=(Find)W(P(mgr,0),0x38);
    res=find(mgr,(ShnU32)find,hash,0x4aa69872);
    if(!res) return 0;
    return shen_native_family_adopt(c,res);
}
void *shen_native_post(ShenNativeContext *c,const ShenNativeRequest *r) {
    typedef void *(*Request)(void *,void *,ShnU32,ShnU32);
    void *mgr,*p,*s;ShnU32 i;
    if(!c || c->magic!=MAGIC || !r) return 0;
    if(c->hooks_ready!=7 || c->busy || r->seed_bytes!=c->seed_bytes ||
       (r->seed_bytes && !r->seed)) {c->stats.rejected++;return 0;}
    mgr=P((void *)(c->base+0x1892550),0);
    if(!mgr) {c->stats.rejected++;return 0;}
    for(i=0;i<144;i++) if(!W(mgr,0x6d8c+4*i)) break;
    if(i==144) {c->stats.rejected++;return 0;}
    c->busy=1;p=param_new(&c->param_dti);
    if(!p) {c->busy=0;c->stats.rejected++;return 0;}
    P(p,0xc)=r->owner;W(p,8)=r->kind;
    copy((unsigned char *)p+0x10,r->position,12);
    copy((unsigned char *)p+0x20,r->vector,12);
    copy((unsigned char *)p+0x30,r->angles,12);
    *(unsigned short *)((unsigned char *)p+0x3c)=r->field_3c;
    copy((unsigned char *)p+0x50,r->seed,r->seed_bytes);
    c->stats.requests++;
    s=FN(c,0x48c4f0,Request)(mgr,p,r->flag,0);
    c->busy=0;return s;
}
void shen_native_stats(const ShenNativeContext *c,ShenNativeStats *out) {*out=c->stats;}
#ifdef SHEN_AREA1_ROUTE
#include "../stage-m2/owner_teardown.c"
#endif
