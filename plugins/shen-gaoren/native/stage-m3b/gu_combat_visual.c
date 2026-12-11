/* Model-owned native material instances and source shell groups. No gameplay
 * writes. FU phase producer/VFPU accuracy is pending: sine is an explicit
 * debug input, default0 (steady source middle color), never a claimed pulse.
 * 88EDD0 clones each material with B0CC8C/CF3C. FU mesh0 is unlit;
 * its independent GU leg instances tint the albedo, not donor lighting.
 */
#include "../stage-m1/event3_native.h"
#include "../stage-m1/shen_scope.h"
/* Original FU 09D209C4 mesh4 alpha -> GU groups1..7 (installed intro ELF). */
static const unsigned char shen_fu_shell_groups[16] = {87, 87, 91, 91, 171, 171, 171, 171, 171, 171, 171, 171, 171, 171, 171, 171};
extern unsigned shen_game_base;
#define VMAIN shen_game_base
#define VF(t,p,o) (*(t volatile *)((unsigned char *)(p)+(o)))
extern unsigned char *shen_module_runtime;
extern unsigned shen_combat_visual_input(unsigned,int *,unsigned *);
typedef struct {
    unsigned version,owner,status,calls,applied,missing,last_count,last_mask;
    int stages[4];unsigned colors[4],materials[4],buffers[4];
    float debug_sine;
} ShenCombatVisual;
ShenCombatVisual shen_combat_visual={.version=2};
volatile float shen_leg_debug_sine=0.f;

void shen_combat_visual_reset(void) {
    for(unsigned i=0;i<sizeof(shen_combat_visual);i++)((volatile unsigned char *)&shen_combat_visual)[i]=0;
    shen_combat_visual.version=2;
}
/* This is only the source scalar branch after the supplied sine result. */
unsigned shen_leg_color(int stage,float sine) {
    float r=25.f;
    if(stage==1)r=100.f+30.f*((1.f+sine)*.5f);
    else if(stage!=0)r=220.f+35.f*((1.f+sine)*.5f);
    return (unsigned)r|40u<<8|55u<<16;
}
static unsigned albedo(unsigned material) {
    unsigned count=VF(unsigned,material,0x18)&511u,table=VF(unsigned,material,0x34);
    if(!table || !count || count>128)return 0;
    for(unsigned i=0;i<count;i++) {
        unsigned d=table+12*i;
        /* $Globals record0x16D: fAlphaClipThreshold, then fAlbedoColor.rgb.
         * Preserve all other constants, including UVs and actor transparency.
         */
        if((VF(unsigned,d,0)&0xfff0000fu)==0x16d00001u) {
            unsigned base=VF(unsigned,d,4)&~15u;
            return base?base+4u:0;
        }
    }
    return 0;
}
static unsigned visual_subject(unsigned owner) {
    if(!shen_sdk_identity((void *)owner))return 0;
    if(VF(unsigned,shen_module_runtime,496)==owner)return 1;
#if defined(SHEN_FULL_QUEST) && SHEN_EM_ID != 19u
    /* The private model's group IDs never become Daimyo group IDs, including
     * before AI acquisition. This callback owns visibility only. */
    return 1;
#else
    return 0;
#endif
}
void shen_combat_visual_apply(void *obj) {
    ShenCombatVisual *s=&shen_combat_visual;int stages[4]={0,0,0,0};unsigned count=0;
    if(!visual_subject((unsigned)obj))return;
    unsigned owned=VF(unsigned,shen_module_runtime,496)==(unsigned)obj;
    /* Death/interruption retain the last FU mesh state. Do not resume AI,
     * clear damage, or replace any native lifecycle handler from drawing. */
    if(owned && VF(unsigned,shen_module_runtime,500)==3)return;
    if(owned)shen_combat_visual_input((unsigned)obj,stages,&count);
    s->calls++;s->owner=(unsigned)obj;
    /* Visibility must not depend on material instances or the first AI tick.
     * Before part state exists this fresh object has FU's unbroken count0;
     * once bound, the real persistent count/stages above remain authoritative. */
    if(count>15)count=15;
    unsigned mask=shen_fu_shell_groups[count];
    VF(unsigned,obj,0x110)=(VF(unsigned,obj,0x110)&~255u)|mask;
    s->last_count=count;s->last_mask=mask;
    for(unsigned i=0;i<4;i++)s->stages[i]=stages[i];
    unsigned table=VF(unsigned,obj,0xf8),materials[4],buffers[4];
    unsigned material_count=VF(unsigned,obj,0xfc);
    if(!VF(unsigned,obj,0xf0) || (material_count!=5 && material_count!=6) || !table)goto missing;
    float sine=shen_leg_debug_sine;
    if(!__builtin_isfinite(sine) || sine < -1.f || sine > 1.f)goto missing;
    unsigned body=VF(unsigned,table,0),body_buffer=body?albedo(body):0;
    for(unsigned i=0;i<4;i++) {
        materials[i]=VF(unsigned,table,4*(i+1));if(!materials[i])goto missing;
        buffers[i]=albedo(materials[i]);if(!buffers[i] || buffers[i]==body_buffer)goto missing;
        for(unsigned j=0;j<i;j++)if(buffers[i]==buffers[j] || materials[i]==materials[j])goto missing;
    }
    for(unsigned i=0;i<4;i++) {
        unsigned c=shen_leg_color(stages[i],sine);
        VF(float,buffers[i],0)=(float)(c&255)/255.f;
        VF(float,buffers[i],4)=40.f/255.f;
        VF(float,buffers[i],8)=55.f/255.f;
        s->stages[i]=stages[i];s->colors[i]=c;s->materials[i]=materials[i];s->buffers[i]=buffers[i];
    }
    s->debug_sine=sine;s->status=1;s->applied++;return;
missing:
    s->status=2;s->missing++; /* Visual gap must not release action control. */
}
unsigned shen_combat_visual_hook(void *unused,ShenNativeHookFrame *f) {
    (void)unused;
    unsigned owner=f->r[0];
    /* AE42C calls em019 vtable+210 (DB997C) after its other per-object
     * updates. Replace only the owned host's part-visibility callback.
     * Its 72D34 calls use host group numbers, incompatible with FU groups.
     * Missing visual resources must not re-enable those host group writes.
     * The original prologue/epilogue and unrelated objects are preserved. */
    if(visual_subject(owner)) {
        shen_combat_visual_apply((void *)owner);
        return VMAIN+0xdb9b88;
    }
    f->r[4]=owner; /* displaced MOV r4,r0 after original prologue */
    return VMAIN+0xdb9988;
}
