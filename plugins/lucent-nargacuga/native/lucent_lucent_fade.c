#include "lucent_config.h"
#include "include/lucent_compat.h"
/* ARM-native port of the accepted LB046 fade implementation. No host DLL.
 * Source transitions and native update order are retained per actor.
 * Calls use game memory directly and ordinary AAPCS, with native originals
 * reached through DE's relocated trampolines. No AI or motion replacement. */
#include <stdint.h>
#include <stddef.h>
#include <game.h>
#include <util.h>
#include "include/legacy_source_fade.h"

void *memcpy(void *d,const void *s,size_t n){uint8_t*a=d;const uint8_t*b=s;while(n--)*a++=*b++;return d;}
void *memset(void *d,int v,size_t n){uint8_t*a=d;while(n--)*a++=(uint8_t)v;return d;}
typedef struct Cpu {uint32_t r[16];union {float f[32];double d[16];}v;} Cpu;
extern void lc_call(Cpu*,void*);
extern int lc_sdk_scope(uint32_t);
extern void lc_forward(Cpu*);
static void m_original(Cpu*c,uint32_t index){(void)index;lc_forward(c);}
static const uint32_t hook_pc[25]={0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24};
#define MB MAIN_BASE
static uint32_t m_word(uint32_t a){return *(uint32_t*)a;}
static uint8_t m_byte(uint32_t a){return *(uint8_t*)a;}
static float m_float(uint32_t a){return *(float*)a;}
static int m_put(uint32_t a,uint32_t v){*(uint32_t*)a=v;return 1;}
static int fx_cpu_read(void*ctx,uint32_t a,void*b,uint32_t n){(void)ctx;memcpy(b,(void*)a,n);return 1;}
static int fx_cpu_write(void*ctx,uint32_t a,const void*b,uint32_t n){(void)ctx;memcpy((void*)a,b,n);return 1;}
typedef struct LCContext {Cpu*cpu;} LCContext;
static LCContext m_cpu;
static uint8_t lc_scratch[0x320] __attribute__((aligned(16)));
#define m_scratch ((uint32_t)lc_scratch)
static int fx_cpu_call(void*context,uint32_t pc,const uint32_t*args,uint32_t n,uint32_t*out){
    (void)context;
    if(n>8||!pc||!out)return 0;
    uint32_t a[8]={0};for(unsigned i=0;i<n;i++)a[i]=args[i];
    typedef uint32_t(*Fn)(uint32_t,uint32_t,uint32_t,uint32_t,uint32_t,uint32_t,uint32_t,uint32_t);
    *out=((Fn)pc)(a[0],a[1],a[2],a[3],a[4],a[5],a[6],a[7]);return 1;
}
static int m_scope(uint32_t self){
    return lc_sdk_scope(self);
}
static int lc_challenge_scope(uint32_t self){
    if(!m_scope(self))return 0;
    uint32_t q=m_word(MAIN(0x188ae38)),id=q?m_word(q+0xd68):0;
    if(!id){q=m_word(MAIN(0x188ad90));id=q?m_word(q+0xe0):0;}
    return id==LC_CHALLENGE_QUEST_ID;
}
/* GU 82DDC consumes only the EMC delay at self+7300, using timerDown(1).
 * Give that same timer an extra half-step while GU permits thinking. This
 * changes no motion clocks, attack/event windows, action requests or reactions. */
void lc_challenge_wait(uint32_t self){
    if(!lc_challenge_scope(self)||m_float(self+0x1c)<=0||
       !m_byte(self+0x7420)||!m_byte(self+0x72f0)||m_byte(self+0x73dd)||
       m_byte(self+0x73e0)==13||!m_word(self+0x72f8))return;
    float *delay=(float*)(self+0x7300);
    if(*delay>0)timerDown((void*)self,delay,.5f);
}
/* GU 75768 and BD494 route stamina deltas to BD260. Blocking only negative
 * deltas keeps initialization/recovery native and does not force rage or clear
 * reaction states. Other quests/species take the untouched original path. */
extern void lc_challenge_stamina_original(void);
void lc_challenge_stamina_c(Cpu*c){
    if((int32_t)c->r[1]<0&&lc_challenge_scope(c->r[0]))c->r[1]=0;
    lc_forward(c);
}
float lc_challenge_spike_scale(uint32_t self){
    return lc_challenge_scope(self)?(8.5f/6.5f):1.f;
}
/* Native BAAAC selector2 supplies the difficulty row used by 99DB8 (part
 * endurance, including every reset) and 9D1A8 (related part thresholds).
 * Restore 3U q_11824's 1.8 for 11400/11500; 11501/11502 add 15%.
 * Return a private row with only column3 replaced. Shared resource data,
 * defense and status columns stay native; no per-frame counter writes. */
extern void lc_challenge_parts_original(void);
static float lc_challenge_parts_row[8];
void lc_challenge_parts_c(Cpu*c){
    uint32_t self=c->r[0],kind=c->r[1];
    lc_forward(c);
    if(kind!=2||!m_scope(self)||!c->r[0])return;
    uint32_t q=m_word(MAIN(0x188ae38)),id=q?m_word(q+0xd68):0;
    if(!id){q=m_word(MAIN(0x188ad90));id=q?m_word(q+0xe0):0;}
    if(!LC_QUEST_MATCH(id))return;
    const float *row=(const float*)c->r[0];
    for(unsigned i=0;i<8;i++)lc_challenge_parts_row[i]=row[i];
    lc_challenge_parts_row[3]=(id==LC_CHALLENGE_QUEST_ID||id==LC_DUAL_QUEST_ID)?1.8f*1.15f:1.8f;
    c->r[0]=(uint32_t)lc_challenge_parts_row;
}
/* Old buffered diagnostic output is excluded from release hot paths. */
#define m_log 0
static const struct {unsigned failed;} m_checked={0};
#define ll_printf(...) ((void)0)
static uint64_t m_clock(void){return 0;}
static const uint64_t m_frequency=1;
/* GU's monster roster has ten simultaneous actor entries. */
enum { LC_MONSTER_SLOTS = 10 };
#include "include/legacy_native_fade.h"
#include "include/legacy_native_spikes.h"

void lc_outer_c(Cpu*c){uint32_t self=c->r[0];lc_challenge_wait(self);mf_before(self);m_original(c,4);mf_after(self);lc_spike_update(self);}
void lc_destroy0_c(Cpu*c){mf_forget(c->r[0]);lc_spike_forget(c->r[0]);m_original(c,5);}
void lc_destroy1_c(Cpu*c){mf_forget(c->r[0]);lc_spike_forget(c->r[0]);m_original(c,6);}
void lc_fade_set_c(Cpu*c){m_fade_set(c);}
void lc_fade_display_c(Cpu*c){m_fade_display(c);}
void lc_fade_request_c(Cpu*c){m_fade_request(c);}
void lc_fade_camera_c(Cpu*c){m_fade_camera(c);}
/* Read-only offline ABI; not a runtime hook. */
uint32_t lc_fade_snapshot(uint32_t owner, float *out) {
    FadeState *mf = mf_find(owner);
    if (!mf) return 0;
    out[0] = mf->state.alpha;
    out[1] = mf->state.remaining;
    out[2] = mf->model_applied;
    return mf->state.active;
}
