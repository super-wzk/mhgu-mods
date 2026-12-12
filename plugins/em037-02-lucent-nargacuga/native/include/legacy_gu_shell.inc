#include "legacy_gu_shell.h"
#include "legacy_stdlib.h"
#include "legacy_string.h"
struct GuShell {
    GuShellHost h;GuAttack *attack;
    uint32_t guest,object,generation,constructed,failed,closed,busy;
};
enum { SHELL_BYTES=0x15d0, STORAGE_BYTES=0x1610 };
static int invoke(GuShell*s,uint32_t fn,uint32_t *result){
    return s->h.engine.call(s->h.engine.context,s->h.engine.base+fn,&s->guest,1,result);
}
LS_API GuShell *ls_shell_open(const GuShellHost*h,uint32_t owner,uint32_t hts,
    const uint8_t row[56],uint32_t object,uint32_t generation,uint32_t bound){
    if(!h||h->engine.version!=1||!h->engine.read||!h->engine.write||!h->engine.call||
       !h->allocate||!h->release||h->engine.busy||!row||!object||!generation||bound!=1||
       owner<4096||(owner&3)||owner>UINT32_MAX-0x1430||
       hts<4096||(hts&3)||hts>UINT32_MAX-0x70||
       h->engine.base>UINT32_MAX-0x2130000)return NULL;
    GuShell*s=calloc(1,sizeof *s);if(!s)return NULL;
    s->h=*h;s->object=object;s->generation=generation;
    if(!h->allocate(h->engine.context,STORAGE_BYTES,16,&s->guest)||!s->guest){free(s);return NULL;}
    /* A broken allocator may return memory it does not own; do not free it. */
    if(s->guest<4096||(s->guest&15)||s->guest>UINT32_MAX-STORAGE_BYTES){s->failed=1;return s;}
    uint8_t storage[STORAGE_BYTES]={0};memcpy(storage+SHELL_BYTES,row,56);
    if(!h->engine.write(h->engine.context,s->guest,storage,sizeof storage)){s->failed=1;return s;}
    uint32_t result=0;
    if(!invoke(s,0x43b3f8,&result)||result!=s->guest){s->failed=1;return s;}
    s->constructed=1;
    uint32_t vt=0;
    if(!h->engine.read(h->engine.context,s->guest,&vt,4)||vt!=h->engine.base+0x175b268){s->failed=1;return s;}
    s->attack=ls_attack_open(&h->engine,s->guest,owner,hts,s->guest+SHELL_BYTES,object,generation,bound);
    if(!s->attack){
        /* open returning NULL has not entered the native attack initializer. */
        if(ls_shell_close(s)!=1){return s;}
        if(s->closed){free(s);return NULL;}
    }
    if(ls_attack_faulted(s->attack))s->failed=1;
    return s;
}
LS_API int ls_shell_sync(GuShell*s,const LucentBattleAttack*q){
    if(!s||s->busy||s->failed||s->closed||!s->attack)return 0;
    s->busy=1;int ok=ls_attack_sync(s->attack,q);
    if(ls_attack_faulted(s->attack))s->failed=1;
    s->busy=0;return ok;
}
LS_API int ls_shell_register(GuShell*s){
    if(!s||s->busy||s->failed||s->closed||!s->attack)return 0;
    s->busy=1;int ok=ls_attack_register(s->attack);
    if(ls_attack_faulted(s->attack))s->failed=1;
    s->busy=0;return ok;
}
LS_API int ls_shell_prepare(GuShell*s){
    if(!s||s->busy||s->failed||s->closed||!s->attack)return 0;
    s->busy=1;int ok=ls_attack_prepare(s->attack);
    if(ls_attack_faulted(s->attack))s->failed=1;
    s->busy=0;return ok;
}
LS_API int ls_shell_disarm(GuShell*s){
    if(!s||s->busy||s->failed||s->closed||!s->attack)return 0;
    s->busy=1;int ok=ls_attack_disarm(s->attack);
    if(ls_attack_faulted(s->attack))s->failed=1;
    s->busy=0;return ok;
}
LS_API int ls_shell_contact(GuShell*s,uint32_t*out){
    if(!s||s->busy||s->failed||s->closed||!s->attack)return 0;
    s->busy=1;int ok=ls_attack_contact(s->attack,out);
    if(ls_attack_faulted(s->attack))s->failed=1;
    s->busy=0;return ok;
}
LS_API int ls_shell_close(GuShell*s){
    if(!s||s->closed)return 1;if(s->busy||s->failed)return -1;
    s->busy=1;
    if(s->attack){
        int ready=ls_attack_release_to_shell(s->attack);
        if(ready!=1){if(ls_attack_faulted(s->attack))s->failed=1;s->busy=0;return ready;}
    }
    uint32_t result;
    if(s->constructed&&!invoke(s,0x43b488,&result)){s->failed=1;s->busy=0;return -1;}
    s->constructed=0;
    if(s->attack){if(!ls_attack_destroy(s->attack)){s->failed=1;s->busy=0;return -1;}s->attack=NULL;}
    if(!s->h.release(s->h.engine.context,s->guest)){s->failed=1;s->busy=0;return -1;}
    s->guest=0;s->closed=1;s->busy=0;return 1;
}
LS_API int ls_shell_destroy(GuShell*s){if(!s)return 1;if(s->busy||!s->closed)return 0;free(s);return 1;}
LS_API int ls_shell_state(GuShell*s,uint32_t out[6]){
    if(!s||!out||s->busy)return 0;
    uint32_t a[6]={s->guest,s->object,s->generation,s->constructed,s->failed,s->closed};
    memcpy(out,a,sizeof a);return 1;
}
