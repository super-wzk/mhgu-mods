/* Opt-in body51 adapter at the native per-part processing loop.
 * Preserve the signed pending HP amounts and the original status/HP/death
 * tail. FU's private batch owns part thresholds/reactions; never feed FU
 * part IDs into the em019 threshold, break callback or reward tables.
 */
#include "body_resource.h"
#include "body_adapter.h"
#include "../stage-m1/event3_native.h"
extern unsigned shen_game_base;
#define DM shen_game_base
#define DF(t,p,o) (*(t volatile *)((unsigned char *)(p)+(o)))
extern unsigned char *shen_module_runtime;
extern unsigned shen_module_ready,shen_module_token;
typedef struct {
    unsigned version,loops,owner,token,part,amount,sum_before,sum_after;
} ShenBodyDamageStats;
ShenBodyDamageStats shen_body_damage_stats={.version=1};

unsigned shen_body_damage_hook(void *unused,ShenNativeHookFrame *f) {
    (void)unused;
    unsigned owner=f->r[9],part=f->r[8];
    ShenBodyResource *s=&shen_body_resource;
    /* R10 is the native pointer-to-record, not the record itself. Replay the
     * original load on every fallback; no changes to flags or stack arguments. */
    unsigned record=DF(unsigned,f->r[10],0);
    if(shen_module_ready && owner && s->owner==owner && s->record==record &&
       s->status==1 && shen_body_binding.owner==owner && part<8 &&
       f->r[10]==owner+0x1428 && DF(unsigned,owner,0x75cc)==s->resource &&
       DF(unsigned,shen_module_runtime,496)==owner &&
       DF(unsigned,shen_module_runtime,500)!=3 && DF(int,record,0x370)>0) {
        /* Native 98178/981D0 saves signed pending damage before applying the
         * host part modifiers; 98750/98754 adds that same value to SP+4C.
         * Include all eight FU parts, even where the host tuning row is zero.
         * The original frame reset owns +488; do not clear it prematurely. */
        unsigned amount=(unsigned)(int)DF(short,record,0x488+2*part);
        unsigned before=DF(unsigned,f->r[13],0x4c);
        DF(unsigned,f->r[13],0x4c)=before+amount;
        ShenBodyDamageStats *d=&shen_body_damage_stats;
        d->loops++;d->owner=owner;d->token=shen_module_token;d->part=part;
        d->amount=amount;d->sum_before=before;d->sum_after=before+amount;
        /* Original loop increment -> original status processing (9A34C),
         * HP/poison floor, death and reaction dispatch. No global busy. */
        return DM+0x98a50;
    }
    f->r[5]=record;
    return DM+0x9813c;
}
