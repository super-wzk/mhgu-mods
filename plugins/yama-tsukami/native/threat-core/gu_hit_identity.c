/* Actual GU hunter identity, distinct from targetability or FU amount mapping.
 * OriginalC540C..C54CC walks virtual+14's DTI ancestry against1898670.
 * Do not require same area, virtual+88 activity, or49240 targetability here:
 * FU44E4C writer has no such filters (its later contribution consumer does).
 * Caller has already matched a unique current four-player registry slot.
 */
typedef struct {unsigned source_type,parent_type,damage_family,identity;} GuHitIdentity;
/* identity0 unresolved/general path;1 absent/non-registry;2 wrong DTI;
 *3 original player-source branch+player DTI;4 unsupported damage family.
 * These are GU facts, not a claim that every FU contact flag is mapped. */
static unsigned hi_read(unsigned p){return *(const unsigned volatile *)p;}
static unsigned hi_byte(unsigned p){return *(const unsigned char volatile *)p;}
void shen_gu_hit_identity(unsigned base,unsigned site,unsigned attack,unsigned object,
                         unsigned resolution,GuHitIdentity *out) {
    *out=(GuHitIdentity){255,255,255,0};
    if(!attack)return;
    out->source_type=hi_byte(attack+0x10);out->parent_type=hi_byte(attack+0x6e);
    out->damage_family=hi_byte(attack+0x6d);
    if(resolution!=3 || !object){out->identity=1;return;}
    /* A shared effect has no ordinary type0 branch.17147C's actual owner
     * branch selects parent+70 only for200000 without8000; the source
     * resolver has already followed precisely that branch. A real player
     * parent earns its own ledger credit, never GU9DD40's all-player split.
     * Other source families still need type0/family1, not a guessed slot. */
    unsigned shared=site==0x171b70;
    if(!shared && site!=0x174208 && site!=0x17777c)return;
    if((!shared && (out->damage_family!=1 ||
        (out->source_type!=0 && out->parent_type!=0))) ||
       (shared && ((hi_read(attack+0x30)&0x208000)!=0x200000))) {
        out->identity=4;return;
    }
    unsigned vt=hi_read(object),getter=vt?hi_read(vt+0x14):0;
    out->identity=2;
    if(!getter)return;
    unsigned d=((unsigned(*)(unsigned))getter)(object),key=hi_read(base+0x1898674);
    for(;d;d=hi_read(d+0x10))if(hi_read(d+4)==key){out->identity=3;return;}
}
