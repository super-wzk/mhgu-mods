#include <stdint.h>
#include <stddef.h>
typedef struct Cpu { uint32_t r[16]; union {float f[32];double d[16];}v; } Cpu;
_Static_assert(sizeof(Cpu)==192 && offsetof(Cpu,v)==64,"Lucent Cpu contract");
typedef struct Next {void (*invoke)(Cpu*,const void*);const void*context;} Next;
uint32_t g_main_base;
extern int lc_sdk_scope(uint32_t);
static const Next *continuation;
void lc_forward(Cpu*c){continuation->invoke(c,continuation->context);}
#define HANDLER(n) extern void n##_c(Cpu*);
HANDLER(lc_challenge_stamina)
static void(*const handlers[])(Cpu*)={[19]=lc_challenge_stamina_c};
void lc_sdk_dispatch(Cpu*c,const Next*next,uint32_t boundary){
 const Next*prior=continuation;continuation=next;
 handlers[boundary](c);continuation=prior;
}
