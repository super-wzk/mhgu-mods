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
HANDLER(lc_outer) HANDLER(lc_destroy0) HANDLER(lc_destroy1)
HANDLER(lc_fade_set) HANDLER(lc_fade_display) HANDLER(lc_fade_request) HANDLER(lc_fade_camera)
HANDLER(lc_child_ready) HANDLER(lc_parent_destroy) HANDLER(lc_child_destroy)
HANDLER(lc_side) HANDLER(lc_spin) HANDLER(lc_slam) HANDLER(lc_slam_chain) HANDLER(lc_slam_spin)
HANDLER(lc_double_spin) HANDLER(lc_forward) HANDLER(lc_forward_simple)
HANDLER(lc_challenge_stamina) HANDLER(lc_challenge_parts)
static void(*const handlers[])(Cpu*)={lc_outer_c,lc_destroy0_c,lc_destroy1_c,lc_fade_set_c,
 lc_fade_display_c,lc_fade_request_c,lc_fade_camera_c,lc_child_ready_c,lc_parent_destroy_c,
 lc_child_destroy_c,NULL,lc_side_c,lc_spin_c,lc_slam_c,lc_slam_chain_c,lc_slam_spin_c,
 lc_double_spin_c,lc_forward_c,lc_forward_simple_c,lc_challenge_stamina_c,lc_challenge_parts_c};
void lc_sdk_dispatch(Cpu*c,const Next*next,uint32_t boundary){
 const Next*prior=continuation;continuation=next;
 handlers[boundary](c);continuation=prior;
}
