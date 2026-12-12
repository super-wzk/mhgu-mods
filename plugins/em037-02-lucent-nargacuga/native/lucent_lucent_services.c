#include "include/lucent_compat.h"
/* Accepted GU adapters compiled as ARM. No Windows transport or VM. */
#include "include/legacy_stdlib.h"
#include "include/legacy_string.h"
#include <game.h>
void *calloc(size_t n,size_t size){
    if(size&&n>(0xffffffffu-16u)/size)return 0;
    size_t bytes=n*size;
    void *a=get_allocator(DTI_uFestaEnemy);if(!a)return 0;
    uint32_t *vt=*(uint32_t**)a;
    uint32_t *p=((void*(*)(void*,uint32_t,uint32_t,uint32_t))vt[8])(a,bytes+16,16,DTI_uFestaEnemy->w[7]);
    if(!p)return 0;
    p[0]=(uint32_t)a;p[1]=bytes;memset(p+4,0,bytes);return p+4;
}
void free(void *ptr){
    if(!ptr)return;
    uint32_t*p=(uint32_t*)ptr-4;void*a=(void*)p[0];
    ((void(*)(void*,void*))(*(uint32_t**)a)[13])(a,p);
}
int memcmp(const void*a,const void*b,size_t n){
    const unsigned char*x=a,*y=b;while(n--){if(*x!=*y)return (int)*x-(int)*y;x++;y++;}return 0;
}
size_t strlen(const char*s){const char*p=s;while(*p)p++;return p-s;}
void __aeabi_memcpy4(void*d,const void*s,size_t n){memcpy(d,s,n);}
void __aeabi_memclr8(void*d,size_t n){memset(d,0,n);}
