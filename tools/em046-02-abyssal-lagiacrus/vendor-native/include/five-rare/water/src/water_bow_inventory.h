/* GU2FF984/2FFCA0/287FEC and11B754C..756C. Inventory state is native;
 * source coating0 and native unloaded4A are different enum domains.
 * JP96 has no GU Spare Shot: call the same inventory virtual360 directly,
 * bypassing only3016F0's GU-only skill139 lottery. Do not pay per arrow. */
#ifndef WATER_BOW_INVENTORY_H
#define WATER_BOW_INVENTORY_H
#include "water_bow_values.h"
typedef struct {
    unsigned slot,item,native,source,quantity;
    bool loaded;
} WaterBowInventory;
static inline bool water_bow_source_coating(unsigned native,unsigned *source) {
    if(native==0x4a){*source=0;return true;}
    for(unsigned i=1;i<9;i++)if(water_bow_native_coating(i)==native){*source=i;return true;}
    return false; /* GU-only coatings must not silently become a3U coating. */
}
static inline bool water_bow_inventory_read(uint32_t actor,WaterBowInventory *out) {
    WaterBowInventory v={.slot=u8(actor+0x2b80)};uint32_t row=0;
    if(!invoke(0x2ff984,actor,0,0,0,&v.native) ||
       !water_bow_source_coating(v.native,&v.source))return false;
    v.loaded=v.native!=0x4a;
    /*2FF990 permits a null record;2FFCA0 dereferences it unconditionally.
     * An unloaded bow is still usable when no inventory slot exists. */
    if(!invoke(0x287fec,actor,v.slot,0,0,&row))return false;
    v.item=row?u16(row):0;
    uint32_t count=0;
    if(!invoke(0x2ffba0,actor,v.slot,0,0,&count))return false;
    v.quantity=(int32_t)count>0?count:0;
    /* Native3015E0 ->19B7FC ->2FEFE4 already selects the next bottle
     * and refreshes the HUD state. With no replacement it retains2B78,
     * just as JP retains B01. JP285456C then maps the empty loaded item's
     * identity to FF, the uncoated contact default. Do not fire/pay using
     * that stale native enum; use the adapter's uncoated source0 domain. */
    if(!v.item || !v.quantity){v.source=0;v.loaded=false;}
    *out=v;return true;
}
static inline bool water_bow_inventory_unload(uint32_t actor) {
    uint32_t local=0;
    if(!invoke(0x27bcd0,actor,0,0,0,&local))return false;
    /* Source2894684 is independent of selection and current land owner.
     * GU2FFCE0..E4 writes the native unloaded enum to this same field. */
    if(local)put32(actor+0x2b78,0x4a);
    return true;
}
static inline bool water_bow_inventory_toggle(uint32_t actor) {
    uint32_t r=0,row=0;
    if(!invoke(0x287fec,actor,u8(actor+0x2b80),0,0,&row))return false;
    if(!row)return water_bow_inventory_unload(actor);
    return invoke(0x2ffca0,actor,0,0,0,&r);
}
static inline bool water_bow_inventory_pay(uint32_t actor) {
    WaterBowInventory v;uint32_t local=0,r=0;
    if(!water_bow_inventory_read(actor,&v) || !invoke(0x27bcd0,actor,0,0,0,&local))return false;
    if(!local || !v.loaded)return true;
    if(!v.quantity)return false;
    uint32_t fn=read32(read32(actor)+0x360),args[]={actor,v.item,~0u,1,0};
    return fn && call(fn,args,5,NULL,0,&r);
}
#endif
